// SPDX-License-Identifier: MIT
#include <box1/hal.hpp>
#include <box1/ipc.hpp>
#include <box1/runtime.hpp>
#include <ctime>
#include <memory>
#include <sqlite3.h>
#include <sys/stat.h>
#include <sys/sysmacros.h>
using namespace box1;

namespace {
std::unique_ptr<sqlite3, decltype(&sqlite3_close)> db(nullptr, sqlite3_close);
long long limit, queue_size;
std::string error;

struct Statement {
    sqlite3_stmt *sql = nullptr;
    explicit Statement(const char *s) {
        if (sqlite3_prepare_v2(db.get(), s, -1, &sql, nullptr) != SQLITE_OK)
            throw std::runtime_error("prepare");
    }
    ~Statement() { sqlite3_finalize(sql); }
    void bind(int pos, const std::string &text) {
        if (sqlite3_bind_text(sql, pos, text.data(), text.size(), SQLITE_TRANSIENT) != SQLITE_OK)
            throw std::runtime_error("bind");
    }
    bool row() {
        int rc = sqlite3_step(sql);
        if (rc != SQLITE_ROW && rc != SQLITE_DONE)
            throw std::runtime_error("step");
        return rc == SQLITE_ROW;
    }
    std::string text(int col) {
        return reinterpret_cast<const char *>(sqlite3_column_text(sql, col));
    }
};
void exec(const char *sql) {
    if (sqlite3_exec(db.get(), sql, nullptr, nullptr, nullptr) != SQLITE_OK)
        throw std::runtime_error("sqlite");
}
long long number(const char *sql) {
    Statement stmt(sql);
    if (!stmt.row())
        throw std::runtime_error("count");
    return sqlite3_column_int64(stmt.sql, 0);
}

// Never create a directory or silently fall back to the boot filesystem.
fs::path data_dir(const Context &ctx) {
#ifdef BOX1_HOST_TEST
    if (ctx.root != "/" && ctx.settings.value("test_directory", false))
        return ctx.root / "data";
#endif
    auto uuid = ctx.settings.at("uuid").get<std::string>();
    if (uuid.empty() || uuid.find_first_not_of("abcdefABCDEF0123456789-") != std::string::npos)
        throw std::runtime_error("UUID");
    const fs::path dir = "/mnt/box1-data";
    struct stat disk{}, mnt{}, parent{};
    if (stat(("/dev/disk/by-uuid/" + uuid).c_str(), &disk) || !S_ISBLK(disk.st_mode) ||
        stat(dir.c_str(), &mnt) || stat("/mnt", &parent) || mnt.st_dev == parent.st_dev ||
        mnt.st_dev != disk.st_rdev || fs::is_symlink(dir))
        throw std::runtime_error("mount");
    auto block = fs::canonical("/sys/dev/block/" + std::to_string(major(mnt.st_dev)) + ":" +
                               std::to_string(minor(mnt.st_dev)));
    if (present(block / "partition"))
        block = block.parent_path();
    auto disks = cards(ctx);
    if (std::find(disks.begin(), disks.end(), Json(block.filename().string())) == disks.end())
        throw std::runtime_error("not SPI");
    return dir;
}
void open_db(const Context &ctx) {
    const auto dir = data_dir(ctx);
    if (!fs::is_directory(dir))
        throw std::runtime_error("directory");
    if (db) {
        int moved = 0;
        if (sqlite3_file_control(db.get(), "main", SQLITE_FCNTL_HAS_MOVED, &moved) != SQLITE_OK ||
            moved)
            db.reset();
        else
            return;
    }
    limit = ctx.settings.at("max_events").get<long long>();
    auto mb = ctx.settings.at("max_mib").get<int>();
    if (limit < 1 || limit > 50000000 || mb < 4 || mb > 65536)
        throw std::runtime_error("capacity");
    sqlite3 *raw = nullptr;
    int rc =
        sqlite3_open_v2((dir / "events.db").c_str(), &raw,
                        SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE | SQLITE_OPEN_NOFOLLOW, nullptr);
    db.reset(raw);
    if (rc != SQLITE_OK)
        throw std::runtime_error("open");
    sqlite3_busy_timeout(db.get(), 50);
    exec("PRAGMA journal_mode=DELETE; PRAGMA synchronous=FULL; PRAGMA cache_size=-512; PRAGMA "
         "temp_store=MEMORY;");
    auto pages = mb * 1048576LL / number("PRAGMA page_size");
    exec(("PRAGMA max_page_count=" + std::to_string(pages)).c_str());
    exec("CREATE TABLE IF NOT EXISTS pending(id TEXT NOT NULL UNIQUE,body TEXT NOT NULL);"
         "CREATE TABLE IF NOT EXISTS cursor(stream TEXT PRIMARY KEY,seq INTEGER NOT NULL);"
         "CREATE TABLE IF NOT EXISTS audit(id TEXT NOT NULL UNIQUE,body TEXT NOT NULL)");
    queue_size = number("SELECT count(*) FROM pending");
}
Json perform(const std::string &caller, const Json &q) {
    const std::string op = q.at("op");
    if (op == "push" && caller_is(caller, "collector")) {
        const auto &e = q.at("event");
        std::string stream =
            e.at("uid").get<std::string>() + ":" + e.at("session").get<std::string>();
        auto seq = e.at("seq").get<long long>();
        auto id = stream + ":" + std::to_string(seq);
        if (seq < 0 || e.at("id") != id || e.dump().size() > 16384)
            return {{"ok", false}};
        Statement last("SELECT seq FROM cursor WHERE stream=?");
        last.bind(1, stream);
        if (last.row() && sqlite3_column_int64(last.sql, 0) >= seq)
            return {{"ok", true}, {"duplicate", true}};
        if (queue_size >= limit)
            return {{"ok", false}, {"error", "full"}};
        Statement put("INSERT INTO pending VALUES(?,?)");
        put.bind(1, id);
        put.bind(2, e.dump());
        put.row();
        Statement update("INSERT OR REPLACE INTO cursor VALUES(?,?)");
        update.bind(1, stream);
        update.bind(2, std::to_string(seq));
        update.row();
        return {{"ok", true}};
    }
    if (op == "peek" && caller_is(caller, "mqtt")) {
        Statement s("SELECT body FROM pending ORDER BY rowid LIMIT 1");
        return {{"ok", true}, {"event", s.row() ? Json::parse(s.text(0)) : Json(nullptr)}};
    }
    if (op == "ack" && caller_is(caller, "mqtt")) {
        Statement s("DELETE FROM pending WHERE id=? AND rowid=(SELECT min(rowid) FROM pending)");
        s.bind(1, q.at("id"));
        s.row();
        return {{"ok", sqlite3_changes(db.get()) == 1}};
    }
    if (op == "audit" && caller_is(caller, "auth")) {
        Statement s("INSERT OR IGNORE INTO audit VALUES(?,?)");
        s.bind(1, q.at("id"));
        s.bind(2, q.at("record").dump());
        s.row();
        bool fresh = sqlite3_changes(db.get()) == 1;
        exec("DELETE FROM audit WHERE rowid <= (SELECT rowid FROM audit ORDER BY rowid DESC LIMIT "
             "1 OFFSET 10000)");
        return {{"ok", fresh}};
    }
    return {{"ok", false}};
}
} // namespace
static Json handle(const Context &ctx, const std::string &caller, const Json &q) {
    try {
        open_db(ctx);
        if (q.at("op") == "peek")
            return perform(caller, q);
        exec("BEGIN IMMEDIATE");
        auto result = perform(caller, q);
        exec("COMMIT");
        if (result.at("ok") == true && sqlite3_changes(db.get()) > 0) {
            if (q.at("op") == "push" && !result.value("duplicate", false))
                ++queue_size;
            if (q.at("op") == "ack")
                --queue_size;
        }
        error.clear();
        return result;
    } catch (...) {
        if (db)
            sqlite3_exec(db.get(), "ROLLBACK", nullptr, nullptr, nullptr);
        db.reset();
        error = "storage_unavailable";
        return {{"ok", false}, {"error", error}};
    }
}
static Json snapshot(const Context &ctx) {
    Json data = {{"spi_mmc", cards(ctx)},
                 {"writing", false},
                 {"durable_queue", false},
                 {"mount_point", ctx.hardware.at("external_sd").at("mount_point")}};
    if (ctx.active) {
        try {
            open_db(ctx);
            data["pending"] = queue_size;
            data["full"] = data["pending"] >= limit;
            data["durable_queue"] = true;
            data["writing"] = true;
            data["mount_point"] = data_dir(ctx).string();
            data["available_bytes"] = fs::space(data_dir(ctx)).available;
        } catch (...) {
            db.reset();
            error = "storage_unavailable";
        }
        data["last_error"] = error;
    }
    return data;
}
int main(int argc, char **argv) {
    return run("storage", argc, argv, snapshot, handle);
}

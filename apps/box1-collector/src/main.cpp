// SPDX-License-Identifier: MIT
#include "command.hpp"
#include <array>
#include <box1/config.hpp>
#include <box1/hal.hpp>
#include <box1/ipc.hpp>
#include <box1/runtime.hpp>
#include <chrono>
#include <deque>
#include <poll.h>
#include <unistd.h>
using namespace box1;
namespace {
struct Receiver {
    Device tty;
    Command command;
    std::string path, uid, session, partial;
    long long last = -1, seen = 0;
    unsigned long long invalid = 0, duplicates = 0, missing = 0, dropped = 0, stored = 0;
    std::deque<Json> pending;
    bool overflow = false, identified = false;
    void disconnect() {
        command.finish("disconnected");
        tty.reset();
        partial.clear();
        overflow = false;
        // Require a fresh hello, retaining the cursor if the same boot reconnects.
        identified = false;
        seen = 0;
    }
    void frame(const std::string &role) {
        auto j = Json::parse(partial);
        auto identity = j.at("uid").get<std::string>();
        for (auto &c : identity)
            c = std::toupper(static_cast<unsigned char>(c));
        if (j.at("v") != 1 || identity != uid)
            throw std::runtime_error("identity");
        auto sid = j.at("session").get<std::string>();
        if (sid.empty() || sid.size() > 48 ||
            sid.find_first_not_of(
                "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-") !=
                std::string::npos)
            throw std::runtime_error("session");
        if (j.at("type") == "hello") {
            if (session != sid) {
                command.finish("session_changed");
                last = -1;
            }
            session = sid;
            identified = true;
            seen = monotonic_ms();
            return;
        }
        if (!identified || sid != session)
            throw std::runtime_error("wrong session");
        if (j.at("type") == "ack") {
            command.acknowledge(j);
            return;
        }
        if (j.at("type") != "sample" || !j.at("seq").is_number_unsigned() ||
            !j.at("timestamp_ms").is_number_unsigned())
            throw std::runtime_error("sample");
        auto seq = j.at("seq").get<long long>();
        auto payload = j.at("payload").get<std::string>();
        if (seq < 0 || payload.size() > 4096 || j.at("length") != payload.size())
            throw std::runtime_error("size");
        seen = monotonic_ms();
        if (seq <= last) {
            ++duplicates;
            return;
        }
        if (last >= 0)
            missing += seq - last - 1;
        last = seq;
        if (pending.size() >= 32) {
            ++dropped;
            return;
        }
        auto now = std::chrono::system_clock::now().time_since_epoch();
        pending.push_back(
            {{"id", uid + ":" + session + ":" + std::to_string(seq)},
             {"uid", uid},
             {"box", role},
             {"session", session},
             {"seq", seq},
             {"timestamp_ms", j.at("timestamp_ms")},
             {"received_ms", std::chrono::duration_cast<std::chrono::milliseconds>(now).count()},
             {"payload", payload}});
    }
    void consume(const std::string &role) {
        pollfd p{tty.fd, POLLIN, 0};
        if (poll(&p, 1, 0) <= 0)
            return;
        char bytes[16384];
        auto n = read(tty.fd, bytes, sizeof(bytes));
        if (n <= 0) {
            if (n == 0 || errno != EAGAIN)
                disconnect();
            return;
        }
        for (ssize_t i = 0; i < n; ++i) {
            char c = bytes[i];
            if (c == '\n') {
                if (!overflow)
                    try {
                        frame(role);
                    } catch (const std::exception &) {
                        ++invalid;
                    }
                partial.clear();
                overflow = false;
            } else if (!overflow) {
                if (partial.size() >= 8192) {
                    overflow = true;
                    ++invalid;
                } else
                    partial += c;
            }
        }
    }
    Json tick(const Context &ctx, const std::string &role, const Json &found,
              const Json &expected) {
        if (found.at("state") != "present")
            disconnect();
        else {
            auto port = found.at("port").get<std::string>();
            auto configured = expected.get<std::string>();
            for (auto &c : configured)
                c = std::toupper(static_cast<unsigned char>(c));
            if (port != path || configured != uid)
                disconnect();
            if (configured != uid) {
                session.clear();
                last = -1;
            }
            path = port;
            uid = configured;
            try {
                if (tty.fd < 0) {
                    tty.cdc(ctx.path("/dev/" + port),
                            ctx.settings.value("commands_enabled", false));
                    seen = monotonic_ms();
                }
                consume(role);
                if (tty.fd >= 0 && monotonic_ms() - seen > ctx.settings.at("timeout_ms").get<int>())
                    disconnect();
                if (identified)
                    command.tick(tty.fd);
            } catch (const std::exception &) {
                disconnect();
            }
        }
        // Independent bounded queues. Retry the same event ID after any ambiguous commit.
        if (!pending.empty())
            try {
                auto reply = call(ctx, "storage", {{"op", "push"}, {"event", pending.front()}}, 20);
                if (reply.at("ok") == true) {
                    pending.pop_front();
                    ++stored;
                }
            } catch (const std::exception &) {
            }
        return {{"open", tty.fd >= 0},
                {"identified", identified},
                {"pending", pending.size()},
                {"last_seq", last},
                {"invalid", invalid},
                {"duplicates", duplicates},
                {"missing", missing},
                {"dropped", dropped},
                {"stored", stored},
                {"command_busy", command.busy()},
                {"ignored_acks", command.ignored}};
    }
};
std::array<Receiver, 4> receivers;

Json handle(const Context &ctx, const std::string &caller, const Json &q) {
    if (!caller_is(caller, "controller"))
        return rejected("forbidden");
    if (!ctx.settings.value("commands_enabled", false))
        return rejected("disabled");
    auto id = q.at("id").get<std::string>();
    if (id.size() != 36 || id.find_first_not_of("0123456789abcdef-") != std::string::npos)
        return rejected("invalid_id");
    const bool lookup = q.at("op") == "result";
    if (!lookup && q.at("op") != "command")
        return rejected("invalid_operation");
    for (const auto &receiver : receivers) {
        const auto &command = receiver.command;
        if (command.busy() && command.current.at("id") == id)
            return lookup ? command.current : rejected("duplicate_id");
    }
    for (const auto &entry : Command::history)
        if (entry.at("id") == id)
            return lookup ? entry : rejected("duplicate_id");
    if (lookup)
        return rejected("unknown_id");
    auto role = q.at("box").get<std::string>();
    if (role.size() != 4 || role.compare(0, 3, "box") || role[3] < '2' || role[3] > '5')
        return rejected("invalid_box");
    auto &receiver = receivers[role[3] - '2'];
    if (!receiver.identified ||
        monotonic_ms() - receiver.seen > ctx.settings.at("timeout_ms").get<int>())
        return rejected("offline");
    return receiver.command.start(ctx.settings, q, receiver.uid, receiver.session);
}
} // namespace
static Json snapshot(const Context &ctx) {
    const auto ids = load(ctx.config / "boxes.json");
    auto usb = inventory(ctx, ids);
    Json data = {{"usb", usb},
                 {"sample_period_ms", ctx.hardware.at("usb_boxes").at("sample_period_ms")},
                 {"collecting", false},
                 {"protocol", nullptr}};
    if (!ctx.active)
        return data;
    if (ctx.settings.at("protocol") != "ndjson-v1")
        throw std::runtime_error("select ndjson-v1");
    data["commands_enabled"] = ctx.settings.value("commands_enabled", false);
    data["protocol"] = "ndjson-v1";
    for (int i = 0; i < 4; ++i) {
        auto name = "box" + std::to_string(i + 2);
        auto &receiver = receivers[i];
        data["ports"][name] = receiver.tick(ctx, name, usb.at("boxes").at(name), ids.at(name));
        if (receiver.identified)
            data["collecting"] = true;
    }
    return data;
}
int main(int argc, char **argv) {
    return run("collector", argc, argv, snapshot, handle);
}

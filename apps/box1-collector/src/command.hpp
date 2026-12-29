// SPDX-License-Identifier: MIT
#pragma once
#include <algorithm>
#include <box1/core.hpp>
#include <cerrno>
#include <deque>
#include <iostream>
#include <string_view>
#include <unistd.h>

namespace box1 {
inline Json rejected(const std::string &error) {
    return {{"ok", false}, {"error", error}};
}

// All access is serialized by the collector's event loop. Only keep bounded
// status records, never the original command arguments, after completion.
struct Command {
    inline static std::deque<Json> history;
    Json current = nullptr;
    std::string line;
    size_t offset = 0;
    int timeout = 0, retries = 0, attempts = 0;
    long long deadline = 0;
    bool resync = false;
    unsigned long long ignored = 0;

    bool busy() const { return !current.is_null(); }

    void finish(const char *state) {
        if (!busy())
            return;
        current["state"] = state;
        current["done"] = true;
        current["ok"] = std::string_view(state) == "acked";
        std::clog << "command actor=root box=" << current.at("box") << " id=" << current.at("id")
                  << " name=" << current.at("name") << " state=" << state
                  << " attempts=" << attempts << '\n';
        history.push_back(std::move(current));
        if (history.size() > 64)
            history.pop_front();
        current = nullptr;
        // A short write followed by cancellation must not corrupt the next line.
        if (offset)
            resync = offset < line.size();
        line.clear();
        offset = 0;
    }

    Json start(const Json &cfg, const Json &q, const std::string &uid, const std::string &session) {
        if (busy())
            return rejected("busy");
        auto name = q.at("name").get<std::string>();
        const auto &allowed = cfg.at("command_allowlist");
        if (name.empty() || name.size() > 32 ||
            name.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_") != std::string::npos ||
            !allowed.is_array() || std::find(allowed.begin(), allowed.end(), name) == allowed.end())
            return rejected("not_allowed");
        const auto args = q.value("args", Json::object());
        const bool read_only = name == "ping" || name == "get_status";
        if (!args.is_object() || args.dump().size() > 1024 || (read_only && !args.empty()))
            return rejected("invalid_args");
        const auto &ms = cfg.at("ack_timeout_ms"), &count = cfg.at("max_retries");
        if (!ms.is_number_integer() || ms < 100 || ms > 5000 || ms <= cfg.at("interval_ms") ||
            !count.is_number_integer() || count < 0 || count > 3)
            return rejected("invalid_timing");
        timeout = ms.get<int>();
        retries = read_only ? count.get<int>() : 0;
        Json command = {
            {"v", 1},           {"type", "command"}, {"uid", uid},  {"session", session},
            {"id", q.at("id")}, {"name", name},      {"args", args}};
        // Invalidate a torn frame even if only the final LF was missing.
        line = (resync ? "!\n" : "") + command.dump() + "\n";
        offset = 0;
        attempts = 0;
        deadline = monotonic_ms() + timeout;
        current = {{"ok", true},         {"box", q.at("box")}, {"id", q.at("id")}, {"name", name},
                   {"state", "sending"}, {"done", false},      {"attempts", 0}};
        std::clog << "command actor=root box=" << current.at("box") << " id=" << current.at("id")
                  << " name=" << name << " state=sending\n";
        return current;
    }

    void tick(int fd) {
        if (!busy())
            return;
        const auto now = monotonic_ms();
        if (now >= deadline) {
            if (offset != line.size()) {
                finish("write_timeout");
                return;
            }
            if (attempts > retries) {
                finish("timeout");
                return;
            }
            offset = 0;
            deadline = now + timeout;
            current["state"] = "sending";
        }
        if (offset == line.size())
            return;
        auto n = write(fd, line.data() + offset, line.size() - offset);
        if (n < 0 && (errno == EAGAIN || errno == EINTR))
            return;
        if (n <= 0) {
            finish("write_error");
            return;
        }
        offset += static_cast<size_t>(n);
        if (offset == line.size()) {
            current["attempts"] = ++attempts;
            current["state"] = "waiting_ack";
            deadline = monotonic_ms() + timeout;
        }
    }

    // Receiver already checked protocol, physical port, UID and boot session.
    void acknowledge(const Json &j) {
        if (!busy() || !attempts || j.at("id") != current.at("id")) {
            ++ignored;
            return;
        }
        if (!j.at("ok").is_boolean() ||
            (j.contains("result") && (!j.at("result").is_string() ||
                                      j.at("result").get_ref<const std::string &>().size() > 512)))
            throw std::runtime_error("bad ACK");
        if (monotonic_ms() >= deadline && attempts > retries) {
            finish("timeout");
            ++ignored;
            return;
        }
        current["result"] = j.value("result", "");
        finish(j.at("ok").get<bool>() ? "acked" : "nacked");
    }
};
} // namespace box1

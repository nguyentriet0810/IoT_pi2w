// SPDX-License-Identifier: MIT
#include <box1/config.hpp>
#include <box1/ipc.hpp>
#include <box1/runtime.hpp>
#include <ctime>
#include <openssl/sha.h>
using namespace box1;
namespace {
Json last = nullptr;
std::string digest(const std::string &source, const std::string &token) {
    auto data = source + ":" + token;
    unsigned char bytes[SHA256_DIGEST_LENGTH];
    SHA256(reinterpret_cast<const unsigned char *>(data.data()), data.size(), bytes);
    std::string text;
    for (auto b : bytes) {
        const char *digits = "0123456789abcdef";
        text += digits[b >> 4];
        text += digits[b & 15];
    }
    return text;
}
Json policy(const Context &ctx) {
    auto path = ctx.config / ctx.settings.at("policy").get<std::string>();
    auto rules = load(path);
    if (!rules.is_array() || rules.size() > 10000)
        throw std::runtime_error("bad policy");
    return rules;
}
} // namespace
static Json handle(const Context &ctx, const std::string &caller, const Json &q) {
    std::string source = q.at("source"), token = q.at("token"), id = q.at("id");
    if ((source != "qr" && source != "rfid") || !caller_is(caller, source) || token.empty() ||
        token.size() > 128 || id.size() != 36)
        return {{"granted", false}};
    auto now = std::time(nullptr);
    bool allowed = false;
    long long valid_until = 0;
    std::string user = "unknown";
    try {
        auto hash = digest(source, token);
        for (const auto &entry : policy(ctx)) {
            if (entry.at("sha256") != hash)
                continue;
            user = entry.at("user");
            valid_until = entry.at("until").get<long long>();
            allowed = now >= ctx.settings.at("min_unix").get<long long>() &&
                      now >= entry.at("from").get<long long>() && now < valid_until &&
                      entry.at("action") == "view_status";
            break;
        }
    } catch (...) {
        allowed = false;
    }
    Json record = {{"action", "view_status"},
                   {"user", user},
                   {"source", source},
                   {"at", now},
                   {"granted", allowed}};
    bool logged = false;
    try {
        logged = call(ctx, "storage", {{"op", "audit"}, {"id", id}, {"record", record}}, 150)
                     .value("ok", false);
    } catch (...) {
    }
    last = {{"id", id},
            {"granted", allowed && logged},
            {"at_ms", monotonic_ms()},
            {"valid_until", valid_until},
            {"audited", logged}};
    return {{"granted", allowed && logged}, {"audited", logged}};
}
static Json snapshot(const Context &ctx) {
    bool loaded = false;
    if (ctx.active)
        try {
            loaded = !policy(ctx).empty();
        } catch (...) {
        }
    return {{"policy_loaded", loaded},
            {"default_decision", "deny"},
            {"commands_enabled", false},
            {"last", last}};
}
int main(int argc, char **argv) {
    return run("auth", argc, argv, snapshot, handle);
}

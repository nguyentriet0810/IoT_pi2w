// SPDX-License-Identifier: MIT
#include <algorithm>
#include <box1/ipc.hpp>
#include <box1/runtime.hpp>
#include <chrono>
#include <ctime>
#include <iostream>
#include <thread>
#include <vector>
using namespace box1;

static Json snapshot(const Context &ctx) {
    Json services = Json::object();
    int responding = 0;
    for (const char *peer : {"status", "network", "modem", "collector", "rfid", "qr", "display",
                             "input", "storage", "mqtt", "auth"}) {
        try {
            auto message = query(ctx.runtime, peer);
            auto &item = services[peer];
            item = {{"reachable", true}, {"time_unix", message.at("time_unix").get<long long>()}};
            const size_t limit = std::string(peer) == "collector" ? 4096 : 2048;
            if (message.at("data").dump().size() <= limit)
                item["data"] = message.at("data");
            else
                item["details_omitted"] = true;
            ++responding;
        } catch (const std::exception &) {
            services[peer] = {{"reachable", false}};
        }
    }
    Json result = {{"responding", responding}, {"commands_enabled", false}};
    if (ctx.active) {
        auto peer = [&](const char *key) { return services.at(key).value("data", Json::object()); };
        auto network = peer("network"), storage = peer("storage"), mqtt = peer("mqtt"),
             usb = peer("collector");
        auto auth = peer("auth"), input = peer("input");
        result["commands_enabled"] = usb.value("commands_enabled", false);
        auto last = auth.value("last", Json(nullptr));
        long long age = last.is_object() ? monotonic_ms() - last.at("at_ms").get<long long>() : -1;
        bool recent = age >= 0 && age < ctx.settings.at("message_ms").get<int>();
        bool allowed = recent && std::time(nullptr) < last.value("valid_until", 0LL) &&
                       last.value("audited", false) && last.value("granted", false);
        static int presses = -1;
        static bool alternate = false;
        int count = input.value("press_count", -1);
        if (!allowed)
            alternate = false;
        else if (presses >= 0 && count > presses)
            alternate = !alternate;
        presses = count;

        std::vector<std::string> rows;
        char date[24] = "";
        auto now = std::time(nullptr);
        std::tm utc{};
        if (gmtime_r(&now, &utc))
            std::strftime(date, sizeof(date), "%H:%M:%S UTC", &utc);
        rows.emplace_back(date);
        rows.push_back("MODE " + network.value("requested", "-"));
        auto iface = network.value("selected", "");
        rows.push_back("LINK " + (iface.empty() ? "OFFLINE" : iface));
        rows.emplace_back(mqtt.value("connected", false) ? "MQTT ON" : "MQTT OFF");
        int connected = 0;
        const auto ports = usb.value("ports", Json::object());
        for (const auto &p : ports)
            if (p.value("identified", false))
                ++connected;
        rows.push_back("STM " + std::to_string(connected) + "/4");
        rows.push_back(!storage.value("durable_queue", false) ? "SD OFFLINE"
                       : storage.value("full", false)         ? "SD FULL"
                                                              : "SD READY");
        rows.push_back("SERVICES " + std::to_string(responding) + "/11");
        rows.emplace_back(recent ? (allowed ? "ACCESS OK" : "ACCESS DENIED") : "SCAN CARD OR QR");
        if (allowed) {
            if (alternate) {
                for (int i = 0; i < 4; ++i) {
                    auto role = "box" + std::to_string(i + 2);
                    auto port = ports.value(role, Json::object());
                    rows[i + 1] = role + " LOST " + std::to_string(port.value("missing", 0LL));
                }
            } else {
                rows[5] = "QUEUE " + std::to_string(storage.value("pending", -1LL));
                rows[6] = "ACK " + std::to_string(mqtt.value("acknowledged", 0LL));
            }
        }
        result["screen"] = rows;
        result["detail_allowed"] = allowed;
        result["screen_at_ms"] = monotonic_ms();
    }
    result["services"] = std::move(services);
    return result;
}

// This maintenance interface does not confer control rights on a QR/RFID login.
static Json handle(const Context &ctx, const std::string &caller, const Json &request) {
    if (caller != "root" && caller != "@self")
        return {{"ok", false}, {"error", "forbidden"}};
    if (request.at("op") != "command" && request.at("op") != "result")
        return {{"ok", false}, {"error", "invalid_operation"}};
    try {
        return call(ctx, "collector", request, 350);
    } catch (const std::exception &) {
        return {{"ok", false}, {"error", "collector_unavailable"}};
    }
}

static int command_cli(int argc, char **argv) {
    Context ctx;
    std::string id;
    try {
        if (argc >= 4 && std::string(argv[argc - 2]) == "--run-dir") {
            ctx.runtime = argv[argc - 1];
            argc -= 2;
        }
        const bool submit = std::string(argv[1]) == "--command";
        if ((submit && argc != 4 && argc != 5) || (!submit && argc != 3))
            throw std::runtime_error(
                "usage: box1-controller --command BOX NAME [JSON] | --result ID");
        id = submit ? event_id() : argv[2];
        const Json lookup = {{"op", "result"}, {"id", id}};
        Json request = lookup;
        if (submit) {
            request = {{"op", "command"},
                       {"id", id},
                       {"box", argv[2]},
                       {"name", argv[3]},
                       {"args", argc == 5 ? Json::parse(argv[4]) : Json::object()}};
            std::cerr << "command_id=" << id << '\n';
        }
        // Never resubmit after an ambiguous IPC error. Only poll the same ID.
        auto reply = call(ctx, "controller", request, 1500);
        const auto deadline = monotonic_ms() + 45000;
        while (submit && reply.value("ok", false) && !reply.at("done").get<bool>()) {
            if (monotonic_ms() >= deadline)
                throw std::runtime_error("result pending");
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            reply = call(ctx, "controller", lookup, 1500);
        }
        reply["id"] = id;
        std::cout << reply.dump() << '\n';
        if (reply.value("done", false))
            return reply.at("state") == "acked" ? 0 : 2;
        return reply.value("ok", false) ? 3 : 1;
    } catch (const std::exception &e) {
        std::cout << Json({{"ok", false}, {"id", id}, {"error", e.what()}}).dump() << '\n';
        return 1;
    }
}

int main(int argc, char **argv) {
    if (argc >= 2 && (std::string(argv[1]) == "--command" || std::string(argv[1]) == "--result"))
        return command_cli(argc, argv);
    return run("controller", argc, argv, snapshot, handle);
}

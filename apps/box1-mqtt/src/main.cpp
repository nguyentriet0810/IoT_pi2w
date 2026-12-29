// SPDX-License-Identifier: MIT
#include <atomic>
#include <box1/ipc.hpp>
#include <box1/runtime.hpp>
#include <mosquitto.h>
using namespace box1;
namespace {
struct Publisher {
    mosquitto *client = nullptr;
    std::atomic<bool> online{false}, disconnected{false};
    std::atomic<int> ack{0};
    std::string address, event;
    int mid = 0, backoff = 1;
    long long retry = 0, sent = 0, started = 0, network_seen = 0;
    unsigned long long completed = 0;
    Publisher() { mosquitto_lib_init(); }
    ~Publisher() {
        stop();
        mosquitto_lib_cleanup();
    }
    void stop() {
        if (client) {
            mosquitto_disconnect(client);
            mosquitto_loop_stop(client, true);
            mosquitto_destroy(client);
        }
        client = nullptr;
        online = false;
        disconnected = false;
        ack = 0;
        mid = 0;
        event.clear();
        address.clear();
    }
    void defer() {
        stop();
        retry = monotonic_ms() + 1000 * backoff;
        backoff = std::min(60, backoff * 2);
    }
    void connect(const Json &cfg, const std::string &ip) {
        auto host = cfg.at("host").get<std::string>(), ca = cfg.at("ca").get<std::string>();
        auto id = cfg.at("client_id").get<std::string>(),
             cert = cfg.at("certificate").get<std::string>(),
             key = cfg.at("key").get<std::string>();
        auto topic = cfg.at("topic").get<std::string>();
        int port = cfg.at("port").get<int>();
        if (host.empty() || ca.empty() || id.empty() || topic.empty() ||
            mosquitto_pub_topic_check(topic.c_str()) || cert.empty() != key.empty() || port < 1 ||
            port > 65535)
            throw std::runtime_error("invalid MQTT settings");
        address = ip;
        started = monotonic_ms();
        client = mosquitto_new(id.c_str(), true, this);
        if (!client) {
            defer();
            return;
        }
        mosquitto_connect_callback_set(client, [](mosquitto *, void *p, int code) {
            auto &self = *static_cast<Publisher *>(p);
            self.online = (code == 0);
            if (code)
                self.disconnected = true;
        });
        mosquitto_disconnect_callback_set(client, [](mosquitto *, void *p, int) {
            auto &self = *static_cast<Publisher *>(p);
            self.online = false;
            self.disconnected = true;
        });
        mosquitto_publish_callback_set(client, [](mosquitto *, void *p, int message_id) {
            static_cast<Publisher *>(p)->ack = message_id;
        });
        if (mosquitto_tls_set(client, ca.c_str(), nullptr, cert.empty() ? nullptr : cert.c_str(),
                              key.empty() ? nullptr : key.c_str(), nullptr) ||
            mosquitto_tls_insecure_set(client, false) ||
            mosquitto_reconnect_delay_set(client, 1, 60, true) ||
            mosquitto_connect_bind_async(client, host.c_str(), port, 30, ip.c_str()) ||
            mosquitto_loop_start(client))
            defer();
    }
    void tick(const Context &ctx) {
        std::string ip;
        try {
            auto network = query(ctx.runtime, "network").at("data");
            auto age = monotonic_ms() - network.at("checked_ms").get<long long>();
            if (age >= 0 && age < 15000 && network.at("server_reachable") == true) {
                ip = network.at("bind_address");
                network_seen = monotonic_ms();
            }
        } catch (...) {
            if (monotonic_ms() - network_seen < 1500)
                return;
        }
        if (ip != address)
            stop();
        if (ip.empty())
            return;
        if (!client && monotonic_ms() >= retry)
            connect(ctx.settings, ip);
        if (!client)
            return;
        // The durable queue owns retry state. A dropped transport may never
        // call on_publish, so discard its MID and fetch the same event on reconnect.
        if (disconnected || (!online && monotonic_ms() - started > 15000)) {
            defer();
            return;
        }
        if (online)
            backoff = 1;
        if (mid) {
            if (ack.load() == mid) {
                auto reply = call(ctx, "storage", {{"op", "ack"}, {"id", event}});
                if (reply.at("ok") == true)
                    ++completed;
                else if (reply.value("error", "") == "storage_unavailable")
                    return;
                mid = 0;
                event.clear();
                ack = 0;
            } else {
                if (monotonic_ms() - sent > 30000)
                    defer();
                return;
            }
        }
        if (!online)
            return;
        auto reply = call(ctx, "storage", {{"op", "peek"}});
        if (!reply.value("ok", false) || reply.at("event").is_null())
            return;
        const auto &next = reply.at("event");
        auto payload = next.dump();
        auto topic = ctx.settings.at("topic").get<std::string>();
        event = next.at("id");
        sent = monotonic_ms();
        if (mosquitto_publish(client, &mid, topic.c_str(), payload.size(), payload.data(), 1,
                              false))
            defer();
    }
};
} // namespace
static Json snapshot(const Context &ctx) {
    auto bundle = ctx.settings.value("ca", "/etc/ssl/certs/ca-certificates.crt");
    Json result = {{"configured", false},
                   {"connected", false},
                   {"publishing", false},
                   {"ca_bundle_present", present(bundle)}};
    if (!ctx.active)
        return result;
    static Publisher publisher;
    try {
        publisher.tick(ctx);
    } catch (const std::exception &) {
        result["error"] = "configuration_or_storage";
    }
    result["configured"] = !ctx.settings.value("host", "").empty();
    result["connected"] = publisher.online.load();
    result["publishing"] = publisher.mid != 0;
    result["source_ip"] = publisher.address;
    result["acknowledged"] = publisher.completed;
    return result;
}
int main(int argc, char **argv) {
    return run("mqtt", argc, argv, snapshot);
}

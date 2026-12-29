// SPDX-License-Identifier: MIT
#include <arpa/inet.h>
#include <box1/hal.hpp>
#include <box1/runtime.hpp>
#include <future>
#include <net/if.h>
#include <poll.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
using namespace box1;

// Probe the configured server through a specific device, even when another
// interface owns the default route. Return the IPv4 address used for MQTT.
static std::string probe(const Context &ctx, const std::string &name) {
    if (name.empty() || name.size() >= IFNAMSIZ)
        return {};
    Device sock;
    sock.reset(socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC | SOCK_NONBLOCK, 0));
    if (sock.fd < 0)
        return {};
    ifreq req{};
    std::snprintf(req.ifr_name, sizeof(req.ifr_name), "%s", name.c_str());
    if (ioctl(sock.fd, SIOCGIFADDR, &req) < 0)
        return {};
    if (setsockopt(sock.fd, SOL_SOCKET, SO_BINDTODEVICE, name.c_str(), name.size() + 1))
        return {};
    sockaddr_in peer{};
    peer.sin_family = AF_INET;
    auto port = ctx.settings.at("probe_port").get<int>();
    if (port < 1 || port > 65535)
        return {};
    peer.sin_port = htons(port);
    auto host = ctx.settings.at("probe_ipv4").get<std::string>();
    if (inet_pton(AF_INET, host.c_str(), &peer.sin_addr) != 1)
        return {};
    if (connect(sock.fd, reinterpret_cast<sockaddr *>(&peer), sizeof(peer)) != 0) {
        if (errno != EINPROGRESS)
            return {};
        pollfd p{sock.fd, POLLOUT, 0};
        if (poll(&p, 1, 350) != 1)
            return {};
        int err = 0;
        socklen_t len = sizeof(err);
        if (getsockopt(sock.fd, SOL_SOCKET, SO_ERROR, &err, &len) || err)
            return {};
    }
    char ip[INET_ADDRSTRLEN]{};
    auto *local = reinterpret_cast<sockaddr_in *>(&req.ifr_addr);
    if (!inet_ntop(AF_INET, &local->sin_addr, ip, sizeof(ip)))
        return {};
    return ip;
}
static Json check_path(const Context &ctx) {
    Json result = {{"links", links(ctx)},
                   {"route_control", false},
                   {"network_selector", nullptr},
                   {"internet", nullptr}};
    if (!ctx.active) {
        if (!ctx.gpiochip.empty())
            result["network_selector"] = selector(ctx);
        return result;
    }
    static std::string selected;
    static long long wifi_since = 0;
    const auto &cfg = ctx.settings;
    auto mode = cfg.at("selector").get<std::string>();
    if (mode == "gpio") {
        Context local = ctx;
        local.gpiochip = cfg.at("gpiochip");
        try {
            result["network_selector"] = selector(local);
            mode = result["network_selector"]["requested"];
        } catch (const std::exception &error) {
            result["selector_error"] = error.what();
            mode = "unavailable";
        }
    }
    const auto wifi = cfg.at("wifi").get<std::string>(),
               cell = cfg.at("cellular").get<std::string>();
    if (wifi.empty() || cell.empty() || wifi == cell)
        throw std::runtime_error("duplicate network devices");
    std::string w, c;
    if (mode == "auto" || mode == "wifi" || (mode != "4g" && selected == wifi))
        w = probe(ctx, wifi);
    if (mode == "4g" || (mode == "auto" && (w.empty() || selected == cell)) ||
        (mode != "wifi" && selected == cell && mode != "auto"))
        c = probe(ctx, cell);
    auto now = monotonic_ms();
    if (w.empty())
        wifi_since = 0;
    else if (!wifi_since)
        wifi_since = now;
    if (mode == "wifi")
        selected = w.empty() ? "" : wifi;
    else if (mode == "4g")
        selected = c.empty() ? "" : cell;
    else if (mode == "auto") {
        bool hold = selected == cell && !c.empty() &&
                    now - wifi_since < cfg.at("wifi_return_ms").get<int>();
        selected = (!w.empty() && !hold) ? wifi : (!c.empty() ? cell : "");
    } else if ((selected == wifi && w.empty()) || (selected == cell && c.empty()))
        selected.clear();
    result["requested"] = mode;
    result["selected"] = selected;
    result["bind_address"] = selected == wifi ? w : selected == cell ? c : "";
    result["server_reachable"] = !selected.empty();
    result["checked_ms"] = monotonic_ms();
    return result;
}
// GPIO debounce and TCP timeouts can exceed the IPC query deadline. Keep
// serving the previous timestamped sample while the next check is in flight.
static Json snapshot(const Context &ctx) {
    if (!ctx.active)
        return check_path(ctx);
    static std::future<Json> worker;
    static Json cached = {
        {"selected", ""}, {"server_reachable", false}, {"checked_ms", 0}, {"bind_address", ""}};
    if (worker.valid()) {
        if (worker.wait_for(std::chrono::milliseconds(0)) != std::future_status::ready)
            return cached;
        cached = worker.get();
    }
    worker = std::async(std::launch::async, check_path, ctx);
    return cached;
}
int main(int argc, char **argv) {
    return run("network", argc, argv, snapshot);
}

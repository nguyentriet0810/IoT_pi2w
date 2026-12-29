// SPDX-License-Identifier: MIT
#include <box1/hal.hpp>
#include <box1/runtime.hpp>
#include <fcntl.h>
#include <sys/file.h>

#include <cstdio>
#include <poll.h>
#include <unistd.h>

using namespace box1;
namespace {
struct Modem {
    Device port;
    bool handed_off = false;
    std::string buffer;
    long long next = 0, deadline = 0;
    int stage = 0, signal = -1, failures = 0;
    bool ready = false;

    void retry() {
        port.reset();
        ready = false;
        signal = -1;
        stage = 0;
        deadline = 0;
        buffer.clear();
        next = monotonic_ms() + 1000LL * (1 << std::min(6, failures));
        if (failures < 7)
            ++failures;
    }
    void start_ppp(const fs::path &marker) {
        // The privileged unit has a fixed command and ignores marker contents.
        // Its ExecStopPost clears the marker only after pppd releases the UART.
        if (!present("/etc/ppp/peers/box1"))
            throw std::runtime_error("PPP peer missing");
        port.reset();
        int file = open(marker.c_str(), O_CREAT | O_EXCL | O_WRONLY | O_CLOEXEC, 0600);
        if (file < 0)
            throw std::runtime_error("PPP handoff");
        close(file);
        handed_off = true;
    }
    void tick(const Context &ctx) {
        const auto &hw = ctx.hardware.at("modem");
        const auto &cfg = ctx.settings;
        const auto now = monotonic_ms();
        auto baud = cfg.at("baudrate").get<unsigned>();
        auto path = hw.at("device").get<std::string>();
        const std::string peer = cfg.at("ppp_peer");
        if (!hw.at("baudrate_verified").get<bool>() || !baud || cfg.at("check_ms") < 1000)
            throw std::runtime_error("verify modem baudrate and check interval first");
        if (!peer.empty() &&
            (peer != "box1" || !hw.at("ppp_verified").get<bool>() || ctx.root != "/"))
            throw std::runtime_error("unverified PPP peer");
        const auto marker = ctx.runtime / "box1-modem/ppp.request";
        if (present(marker)) {
            handed_off = true;
            return;
        }
        if (handed_off) {
            handed_off = false;
            retry();
            return;
        }
        if (now < next)
            return;
        try {
            if (port.fd < 0) {
                port.serial(ctx.path(path), baud);
                if (flock(port.fd, LOCK_EX | LOCK_NB))
                    throw std::runtime_error("UART busy");
            }
            if (!deadline) {
                const std::string command = stage == 0 ? "AT\r" : "AT+CSQ\r";
                buffer.clear();
                port.write_all(command.data(), command.size());
                deadline = now + 2000;
                return;
            }
            char chunk[256];
            auto n = read(port.fd, chunk, sizeof(chunk));
            if (n > 0)
                buffer.append(chunk, n);
            if (n == 0 || (n < 0 && errno != EAGAIN && errno != EINTR) || now >= deadline ||
                buffer.size() > 1024 || buffer.find("ERROR") != std::string::npos) {
                retry();
                return;
            }
            if (buffer.find("\r\nOK\r\n") == std::string::npos)
                return;
            deadline = 0;
            if (stage == 0) {
                stage = 1;
                return;
            }
            const auto pos = buffer.find("+CSQ:");
            int rssi;
            if (pos == std::string::npos ||
                std::sscanf(buffer.c_str() + pos, "+CSQ: %d,", &rssi) != 1) {
                retry();
                return;
            }
            signal = (rssi >= 0 && rssi <= 31) ? rssi : -1;
            ready = true;
            stage = 0;
            if (!peer.empty())
                start_ppp(marker);
            else
                failures = 0;
            next = now + cfg.at("check_ms").get<int>();
        } catch (const std::exception &) {
            retry();
        }
    }
};
} // namespace
static Json snapshot(const Context &ctx) {
    static Modem modem;
    const auto &hw = ctx.hardware.at("modem");
    auto alias = hw.at("device").get<std::string>();
    if (ctx.active)
        modem.tick(ctx);
    return {{"model", hw.at("model")},
            {"device", alias},
            {"alias_present", present(ctx.path(alias))},
            {"pl011_present", present(ctx.path("/dev/ttyAMA0"))},
            {"uart_open", modem.port.fd >= 0},
            {"at_ready", modem.ready},
            {"csq", modem.signal},
            {"failures", modem.failures},
            {"ppp_verified", hw.at("ppp_verified")},
            {"ppp_handoff", modem.handed_off},
            {"pwrkey_control", false}};
}
int main(int argc, char **argv) {
    return run("modem", argc, argv, snapshot);
}

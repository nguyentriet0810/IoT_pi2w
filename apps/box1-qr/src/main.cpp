// SPDX-License-Identifier: MIT
#include <box1/hal.hpp>
#include <box1/ipc.hpp>
#include <box1/runtime.hpp>
#include <poll.h>
#include <unistd.h>
using namespace box1;
static Json snapshot(const Context &ctx) {
    Json candidates = Json::array();
    std::error_code ec;
    for (fs::directory_iterator it(ctx.path("/sys/class/input"), ec), end; !ec && it != end;
         it.increment(ec)) {
        auto id = it->path().filename().string();
        if (id.rfind("event", 0) == 0 && line(it->path() / "device/id/bustype") == "0003")
            candidates.push_back(id);
    }
    Json result = {{"usb_input_candidates", candidates}, {"selected", nullptr}, {"reading", false}};
    if (!ctx.active)
        return result;
    // Only consume a provisioned USB serial barcode receiver, never generic keyboard input.
    auto device = ctx.settings.at("device").get<std::string>();
    if (fs::path(device).parent_path() != "/dev/serial/by-id" || device.size() <= 18)
        throw std::runtime_error("select scanner by USB serial");
    auto limit = ctx.settings.at("max_length").get<int>();
    if (limit < 1 || limit > 128)
        throw std::runtime_error("QR length");
    static Device scanner;
    static std::string partial;
    static bool bad = false;
    static int scans = 0, rejected = 0;
    static long long start = 0;
    try {
        if (scanner.fd < 0) {
            scanner.cdc(ctx.path(device));
            partial.clear();
            bad = false;
        }
        pollfd event{scanner.fd, POLLIN, 0};
        if (poll(&event, 1, 0) > 0) {
            char buf[256];
            auto size = read(scanner.fd, buf, sizeof(buf));
            if (size <= 0)
                throw std::runtime_error("USB disconnect");
            for (int i = 0; i < size; i++) {
                unsigned char c = buf[i];
                if (c == '\n' || c == '\r') {
                    if (!partial.empty() || bad) {
                        if (bad || monotonic_ms() - start > 2000 ||
                            !identify(ctx, "qr", partial).value("granted", false))
                            ++rejected;
                        ++scans;
                    }
                    partial.clear();
                    bad = false;
                } else {
                    if (partial.empty())
                        start = monotonic_ms();
                    if (c < 32 || c > 126 || partial.size() >= size_t(limit) ||
                        monotonic_ms() - start > 2000)
                        bad = true;
                    if (!bad)
                        partial += char(c);
                }
            }
        }
        result["reading"] = true;
    } catch (...) {
        scanner.reset();
    }
    result["selected"] = device;
    result["scans"] = scans;
    result["rejected"] = rejected;
    return result;
}
int main(int argc, char **argv) {
    return run("qr", argc, argv, snapshot);
}

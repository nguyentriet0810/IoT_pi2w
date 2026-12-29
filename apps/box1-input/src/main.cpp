// SPDX-License-Identifier: MIT
#include <box1/hal.hpp>
#include <box1/runtime.hpp>
#include <unistd.h>
using namespace box1;
static Json snapshot(const Context &ctx) {
    const auto &bus = ctx.hardware.at("i2c");
    auto path = "/dev/i2c-" + std::to_string(bus.at("bus").get<int>());
    Json result = {{"device", "PCF8574"},
                   {"address", bus.at("pcf8574_address")},
                   {"bus", path},
                   {"bus_present", present(ctx.path(path))},
                   {"probed", false}};
    if (!ctx.active)
        return result;
    auto addr = bus.at("pcf8574_address").get<std::string>();
    int mask = ctx.settings.at("mask").get<int>(),
        needed = ctx.settings.at("stable_samples").get<int>();
    if (addr.size() != 4 || addr.substr(0, 3) != "0x2" || addr[3] < '0' || addr[3] > '7' ||
        mask < 1 || mask > 255 || needed < 2 || needed > 20)
        throw std::runtime_error("invalid PCF8574 settings");
    static int previous = -1, stable = -1, count = 0;
    static unsigned presses = 0;
    static int pressed = 0;
    try {
        Device dev;
        dev.i2c(ctx, std::stoi(addr, nullptr, 16));
        unsigned char value;
        if (read(dev.fd, &value, 1) != 1)
            throw std::runtime_error("I2C input");
        int buttons = (~value) & mask;
        count = previous == buttons ? std::min(count + 1, needed) : 1;
        previous = buttons;
        if (count == needed && buttons != stable) {
            if (stable >= 0 && (buttons & ~stable)) {
                pressed = buttons & ~stable;
                ++presses;
            }
            stable = buttons;
        }
        result["probed"] = true;
    } catch (...) {
        count = 0;
        stable = -1;
    }
    result["buttons"] = stable;
    result["press_count"] = presses;
    result["last_pressed"] = pressed;
    return result;
}
int main(int argc, char **argv) {
    return run("input", argc, argv, snapshot);
}

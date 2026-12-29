// SPDX-License-Identifier: MIT
#include "fd.hpp"
#include <arpa/inet.h>
#include <box1/hal.hpp>
#include <cstdio>
#include <fcntl.h>
#include <fstream>
#include <linux/gpio.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <sys/sysmacros.h>
#include <thread>

namespace box1 {
namespace {
// A BCM pinctrl group for a single input must contain exactly one big-endian cell.
uint32_t cell(const fs::path &path) {
    std::ifstream file(path, std::ios::binary);
    uint32_t value{};
    if (!file.read(reinterpret_cast<char *>(&value), sizeof(value)) || file.peek() != EOF)
        throw std::runtime_error("missing or malformed Device Tree cell: " + path.string());
    return ntohl(value);
}
} // namespace

std::array<unsigned, 2> selector_pins(const fs::path &controller, unsigned lines) {
    auto input = [&](const char *name) {
        const auto group = controller / name;
        const auto pin = cell(group / "brcm,pins");
        if (pin >= lines || cell(group / "brcm,function") != 0 || cell(group / "brcm,pull") != 1)
            throw std::runtime_error("invalid Device Tree input: " + group.string());
        return pin;
    };
    const auto a = input("box1-mode-a");
    const auto b = input("box1-mode-b");
    const auto power = input("box1-pwrkey");
    if (a == b || a == power || b == power)
        throw std::runtime_error("conflicting Box 1 GPIO assignments");
    return {a, b};
}

Json debounce(const Json &codes, const std::function<unsigned()> &sample) {
    unsigned previous = 4, count = 0;
    for (int i = 0; i < 50; ++i) {
        const unsigned value = sample();
        if (value > 3)
            throw std::runtime_error("invalid GPIO sample");
        count = value == previous ? count + 1 : 1;
        previous = value;
        if (count == 6) {
            constexpr const char *bits[] = {"00", "01", "10", "11"};
            auto key = bits[value];
            return {{"ab", key}, {"requested", codes.at(key)}};
        }
    }
    return {{"ab", nullptr}, {"requested", "unstable"}};
}

Json selector(const Context &ctx) {
    const auto &config = ctx.hardware.at("network_selector");
    Fd chip(check(open(ctx.gpiochip.c_str(), O_RDONLY | O_CLOEXEC), "open gpiochip"));
    gpiochip_info info{};
    check(ioctl(chip.value, GPIO_GET_CHIPINFO_IOCTL, &info), "inspect gpiochip");
    struct stat st{};
    check(fstat(chip.value, &st), "identify gpiochip");
    // Match the open file descriptor to its own controller, independent of chip numbering.
    const auto sys = ctx.path("/sys/dev/char") /
                     (std::to_string(major(st.st_rdev)) + ":" + std::to_string(minor(st.st_rdev)));
    const auto node = present(sys / "of_node") ? sys / "of_node" : sys / "device/of_node";
    const auto pins = selector_pins(node, info.lines);
    gpio_v2_line_request req{};
    req.offsets[0] = pins[0];
    req.offsets[1] = pins[1];
    req.num_lines = 2;
    req.config.flags = GPIO_V2_LINE_FLAG_INPUT;
    std::snprintf(req.consumer, sizeof(req.consumer), "box1-mode");
    check(ioctl(chip.value, GPIO_V2_GET_LINE_IOCTL, &req), "request network selector");
    Fd lines(req.fd);
    return debounce(config.at("codes"), [&] {
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
        gpio_v2_line_values pair{};
        pair.mask = 3;
        check(ioctl(lines.value, GPIO_V2_LINE_GET_VALUES_IOCTL, &pair), "read network selector");
        return unsigned(((pair.bits & 1) << 1) | ((pair.bits >> 1) & 1));
    });
}
} // namespace box1

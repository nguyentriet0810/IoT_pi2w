// SPDX-License-Identifier: MIT
#pragma once
#include <array>
#include <box1/core.hpp>
#include <functional>

namespace box1 {
Json inventory(const Context &ctx);
Json inventory(const Context &ctx, const Json &config);
Json links(const Context &ctx);
Json cards(const Context &ctx);
std::array<unsigned, 2> selector_pins(const fs::path &controller, unsigned lines);
Json selector(const Context &ctx);
Json debounce(const Json &codes, const std::function<unsigned()> &sample);
struct Device {
    int fd = -1;
    Device() = default;
    Device(const Device &) = delete;
    Device &operator=(const Device &) = delete;
    ~Device();
    void reset(int file = -1);
    void serial(const fs::path &, unsigned baud);
    void cdc(const fs::path &);
    void cdc(const fs::path &, bool writable);
    void i2c(const Context &, int address);
    void write_all(const void *, size_t) const;
};
} // namespace box1

// SPDX-License-Identifier: MIT
#pragma once
#include <array>
#include <filesystem>
#include <functional>
#include <nlohmann/json.hpp>
#include <optional>
#include <string>

namespace box1 {
namespace fs = std::filesystem;
using Json = nlohmann::json;

struct Context {
    fs::path root{"/"}, config{"/etc/box1"}, runtime{"/run"};
    std::string gpiochip;
    Json hardware, settings;
    bool active = false;
    fs::path path(const fs::path &absolute) const { return root / absolute.relative_path(); }
};

Json load(const fs::path &path);
std::optional<std::string> line(const fs::path &path);
bool present(const fs::path &path);
Json inventory(const Context &ctx);
Json inventory(const Context &ctx, const Json &config);
Json links(const Context &ctx);
Json cards(const Context &ctx);
std::array<unsigned, 2> selector_pins(const fs::path &controller, unsigned lines);
Json selector(const Context &ctx);
Json debounce(const Json &codes, const std::function<unsigned()> &sample);
Json query(const fs::path &runtime, const std::string &service);
using Probe = Json (*)(const Context &);
using Handler = Json (*)(const Context &, const std::string &caller, const Json &request);
int run(const std::string &service, int argc, char **argv, Probe probe, Handler handler = nullptr);
Json call(const Context &, const std::string &service, const Json &request, int timeout_ms = 100);
inline bool caller_is(const std::string &caller, const std::string &role) {
    return caller == "box1-" + role || caller == "@self";
}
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
long long monotonic_ms();
std::string event_id();
Json identify(const Context &, const std::string &source, const std::string &token);
} // namespace box1

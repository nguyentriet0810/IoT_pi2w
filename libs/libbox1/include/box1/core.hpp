// SPDX-License-Identifier: MIT
#pragma once
#include <filesystem>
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

std::optional<std::string> line(const fs::path &path);
bool present(const fs::path &path);
long long monotonic_ms();
std::string event_id();
} // namespace box1

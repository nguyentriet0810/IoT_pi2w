// SPDX-License-Identifier: MIT
#include <algorithm>
#include <box1/config.hpp>
#include <fstream>

namespace box1 {
Json load(const fs::path &path) {
    std::ifstream file(path);
    if (!file)
        throw std::runtime_error("cannot read " + path.string());
    return Json::parse(file);
}

int configure(Context &ctx, const std::string &service, bool serving) {
    auto hardware = load(ctx.config / "hardware.json");
    auto settings = load(ctx.config / (service + ".json"));
    const auto &mode = settings.at("mode");
    const bool active = mode == "active";
    if (active && (!serving || service == "status"))
        throw std::runtime_error("active operation requires --serve on a worker");
    if (!active && mode != "observe")
        throw std::runtime_error("invalid service mode");
    const auto &ms = settings.at("interval_ms");
    if (!ms.is_number_integer() || ms < 20 || ms > 10000)
        throw std::runtime_error("interval_ms must be 20..10000");
    const int interval = ms.get<int>();
    ctx.hardware = std::move(hardware);
    ctx.settings = std::move(settings);
    ctx.active = active;
    return active ? interval : std::max(150, interval);
}
} // namespace box1

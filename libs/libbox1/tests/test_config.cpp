// SPDX-License-Identifier: MIT
#include <box1/config.hpp>
#include <cstdlib>
#include <fstream>
#include <iostream>

int main() {
    char scratch[] = "/tmp/box1-config-XXXXXX";
    if (!mkdtemp(scratch))
        return 1;
    box1::Context ctx;
    ctx.config = scratch;
    std::ofstream(ctx.config / "hardware.json") << "{}";
    auto check = [&](const std::string &role, const std::string &mode, box1::Json ms, bool serving,
                     int expected) {
        box1::Json settings = {{"mode", mode}, {"interval_ms", ms}};
        std::ofstream(ctx.config / (role + ".json")) << settings;
        const auto previous = ctx.settings;
        const bool was_active = ctx.active;
        try {
            const int interval = box1::configure(ctx, role, serving);
            return interval == expected && ctx.active == (mode == "active") &&
                   ctx.settings == settings;
        } catch (const std::runtime_error &) {
            return expected == -1 && ctx.settings == previous && ctx.active == was_active;
        }
    };
    const bool ok =
        check("network", "active", 20, true, 20) && check("network", "active", 19, true, -1) &&
        check("network", "active", 20, false, -1) && check("status", "active", 100, true, -1) &&
        check("network", "observe", 20, false, 150) &&
        check("network", "observe", 10000, true, 10000) &&
        check("network", "observe", 10001, true, -1) &&
        check("network", "observe", 20.5, true, -1) && check("network", "unknown", 150, true, -1);
    box1::fs::remove_all(ctx.config);
    if (!ok)
        std::cerr << "service configuration contract failed\n";
    return ok ? 0 : 1;
}

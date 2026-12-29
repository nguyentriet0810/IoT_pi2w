// SPDX-License-Identifier: MIT
#include <box1/hal.hpp>
#include <box1/runtime.hpp>
#include <ctime>
#include <sstream>

using namespace box1;

static Json snapshot(const Context &ctx) {
    const auto &hw = ctx.hardware;
    const std::string bus = "/dev/i2c-" + std::to_string(hw.at("i2c").at("bus").get<int>());
    Json nodes = {{"uart_alias", present(ctx.path(hw.at("modem").at("device").get<std::string>()))},
                  {"pl011", present(ctx.path("/dev/ttyAMA0"))},
                  {"i2c", present(ctx.path(bus))},
                  {"rfid_spi", present(ctx.path(hw.at("rfid").at("device").get<std::string>()))},
                  {"watchdog", present(ctx.path("/dev/watchdog0"))}};
    Json consoles = nullptr;
    if (auto cmd = line(ctx.path("/proc/cmdline"))) {
        consoles = Json::array();
        std::istringstream words(*cmd);
        for (std::string word; words >> word;)
            if (word.rfind("console=", 0) == 0)
                consoles.push_back(word.substr(8));
    }
    Json rtc = Json::object();
    std::error_code ec;
    for (fs::directory_iterator it(ctx.path("/sys/class/rtc"), ec), end; !ec && it != end;
         it.increment(ec)) {
        auto id = it->path().filename().string();
        if (id.rfind("rtc", 0) == 0) {
            auto name = line(it->path() / "name");
            rtc[id] = name ? Json(*name) : Json(nullptr);
        }
    }
    Json data = {{"time_unix", std::time(nullptr)},
                 {"nodes", nodes},
                 {"consoles", consoles},
                 {"rtc", rtc},
                 {"spi_mmc", cards(ctx)},
                 {"links", links(ctx)},
                 {"usb", inventory(ctx)}};
    if (!ctx.gpiochip.empty())
        data["network_selector"] = selector(ctx);
    return data;
}

int main(int argc, char **argv) {
    return run("status", argc, argv, snapshot);
}

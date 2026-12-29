// SPDX-License-Identifier: MIT
#include "box1.hpp"
#include "fd.hpp"
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <map>
#include <vector>
#include <fcntl.h>
#include <fstream>
#include <linux/gpio.h>
#include <sys/ioctl.h>
#include <thread>

namespace box1 {
Json load(const fs::path& path) {
    std::ifstream file(path);
    if (!file) throw std::runtime_error("cannot read " + path.string());
    return Json::parse(file);
}

std::optional<std::string> line(const fs::path& path) {
    std::ifstream file(path);
    std::string value;
    if (!std::getline(file, value)) return {};
    return value;
}

bool present(const fs::path& path) {
    std::error_code ec;
    return fs::exists(path, ec);
}

// A device may disappear at any point during sysfs enumeration.
static std::vector<fs::path> entries(const fs::path& directory) {
    std::vector<fs::path> result;
    std::error_code ec;
    for (fs::directory_iterator it(directory, ec), end; !ec && it != end; it.increment(ec))
        result.push_back(it->path());
    std::sort(result.begin(), result.end());
    return result;
}

static bool numbered(const std::string& name, const std::string& prefix) {
    return name.size() > prefix.size() && name.compare(0, prefix.size(), prefix) == 0 &&
           name.find_first_not_of("0123456789", prefix.size()) == std::string::npos;
}

static std::string normalize(std::string uid) {
    if (uid.size() != 24) return {};
    for (char& c : uid) {
        if (!std::isxdigit(static_cast<unsigned char>(c))) return {};
        c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    }
    return uid;
}

static std::string serial(const fs::path& port) {
    std::error_code ec;
    auto dev = fs::canonical(port / "device", ec);
    for (; !ec && dev != dev.root_path(); dev = dev.parent_path()) {
        // A missing serial must never fall through to the USB hub.
        if (present(dev / "idVendor")) return normalize(line(dev / "serial").value_or(""));
    }
    return {};
}

Json inventory(const Context& ctx) {
    return inventory(ctx, load(ctx.config / "boxes.json"));
}

Json inventory(const Context& ctx, const Json& config) {
    if (!config.is_object() || config.size() != 4)
        throw std::runtime_error("boxes.json must define box2 through box5");
    Json boxes = Json::object();
    std::map<std::string, std::string> roles;
    for (const auto* role : {"box2", "box3", "box4", "box5"}) {
        const auto& id = config.at(role);
        if (id.is_null()) {
            boxes[role] = {{"state", "unassigned"}};
            continue;
        }
        auto uid = normalize(id.get<std::string>());
        if (uid.empty() || !roles.emplace(uid, role).second)
            throw std::runtime_error("invalid or duplicate UID for " + std::string(role));
        boxes[role] = {{"state", "missing"}};
    }
    std::map<std::string, std::vector<std::string>> ports;
    std::vector<std::string> invalid, unknown, duplicates;
    for (const auto& path : entries(ctx.path("/sys/class/tty"))) {
        auto name = path.filename().string();
        if (!numbered(name, "ttyACM")) continue;
        auto uid = serial(path);
        if (uid.empty()) invalid.push_back(name);
        else ports[uid].push_back(name);
    }
    for (const auto& [uid, names] : ports) {
        if (names.size() > 1) duplicates.insert(duplicates.end(), names.begin(), names.end());
        auto role = roles.find(uid);
        if (role == roles.end()) unknown.insert(unknown.end(), names.begin(), names.end());
        else if (names.size() > 1) boxes[role->second] = {{"state", "duplicate"}};
        else boxes[role->second] = {{"state", "present"}, {"port", names.front()}};
    }
    std::sort(unknown.begin(), unknown.end());
    std::sort(duplicates.begin(), duplicates.end());
    return {{"boxes", boxes}, {"invalid_serial", invalid}, {"unassigned_ports", unknown},
            {"duplicate_ports", duplicates}};
}

Json cards(const Context& ctx) {
    Json disks = Json::array();
    for (const auto& block : entries(ctx.path("/sys/class/block"))) {
        if (!numbered(block.filename().string(), "mmcblk")) continue;
        std::error_code ec;
        auto dev = fs::canonical(block / "device", ec);
        for (; !ec && dev != dev.root_path(); dev = dev.parent_path()) {
            std::error_code error;
            if (fs::read_symlink(dev / "driver", error).filename() == "mmc_spi") {
                disks.push_back(block.filename().string());
                break;
            }
        }
    }
    return disks;
}

Json links(const Context& ctx) {
    Json result = Json::object();
    for (const auto& path : entries(ctx.path("/sys/class/net"))) {
        if (path.filename() == "lo") continue;
        auto state = line(path / "operstate");
        result[path.filename().string()] = state ? Json(*state) : Json(nullptr);
    }
    return result;
}

Json debounce(const Json& codes, const std::function<unsigned()>& sample) {
    unsigned previous = 4, count = 0;
    for (int i = 0; i < 50; ++i) {
        const unsigned value = sample();
        if (value > 3) throw std::runtime_error("invalid GPIO sample");
        count = value == previous ? count + 1 : 1;
        previous = value;
        if (count == 6) {
            constexpr const char* bits[] = {"00", "01", "10", "11"};
            auto key = bits[value];
            return {{"ab", key}, {"requested", codes.at(key)}};
        }
    }
    return {{"ab", nullptr}, {"requested", "unstable"}};
}

Json selector(const Context& ctx) {
    const auto& config = ctx.hardware.at("network_selector");
    if (config.at("a").at("bcm") != 5 || config.at("b").at("bcm") != 6)
        throw std::runtime_error("unexpected selector pins");
    Fd chip(check(open(ctx.gpiochip.c_str(), O_RDONLY | O_CLOEXEC), "open gpiochip"));
    gpio_v2_line_request req{};
    req.offsets[0] = 5;
    req.offsets[1] = 6;
    req.num_lines = 2;
    req.config.flags = GPIO_V2_LINE_FLAG_INPUT;
    std::snprintf(req.consumer, sizeof(req.consumer), "box1-mode");
    check(ioctl(chip.value, GPIO_V2_GET_LINE_IOCTL, &req), "request BCM5/6");
    Fd lines(req.fd);
    return debounce(config.at("codes"), [&] {
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
        gpio_v2_line_values pair{};
        pair.mask = 3;
        check(ioctl(lines.value, GPIO_V2_LINE_GET_VALUES_IOCTL, &pair), "read BCM5/6");
        return unsigned(((pair.bits & 1) << 1) | ((pair.bits >> 1) & 1));
    });
}
} // namespace box1

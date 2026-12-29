// SPDX-License-Identifier: MIT
#include <box1/core.hpp>
#include <chrono>
#include <fstream>

namespace box1 {
std::optional<std::string> line(const fs::path &path) {
    std::ifstream file(path);
    std::string value;
    if (!std::getline(file, value))
        return {};
    return value;
}

bool present(const fs::path &path) {
    std::error_code ec;
    return fs::exists(path, ec);
}

long long monotonic_ms() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}
std::string event_id() {
    auto id = line("/proc/sys/kernel/random/uuid");
    if (!id || id->size() != 36)
        throw std::runtime_error("cannot generate event id");
    return *id;
}
} // namespace box1

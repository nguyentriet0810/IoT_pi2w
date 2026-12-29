// SPDX-License-Identifier: MIT
#pragma once
#include <box1/core.hpp>

namespace box1 {
Json query(const fs::path &runtime, const std::string &service);
using Handler = Json (*)(const Context &, const std::string &caller, const Json &request);
Json call(const Context &, const std::string &service, const Json &request, int timeout_ms = 100);
inline bool caller_is(const std::string &caller, const std::string &role) {
    return caller == "box1-" + role || caller == "@self";
}
Json identify(const Context &, const std::string &source, const std::string &token);
} // namespace box1

// SPDX-License-Identifier: MIT
#include <box1/logging.hpp>
#include <iostream>

namespace box1 {
void log_error(const std::string &service, const std::string &message) {
    std::cerr << "box1-" << service << ": " << message << '\n';
}
} // namespace box1

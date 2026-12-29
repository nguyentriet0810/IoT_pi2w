// SPDX-License-Identifier: MIT
#pragma once
#include <box1/ipc.hpp>

namespace box1 {
using Probe = Json (*)(const Context &);
int run(const std::string &service, int argc, char **argv, Probe probe, Handler handler = nullptr);
} // namespace box1

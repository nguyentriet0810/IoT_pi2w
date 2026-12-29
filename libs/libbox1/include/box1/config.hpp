// SPDX-License-Identifier: MIT
#pragma once
#include <box1/core.hpp>

namespace box1 {
Json load(const fs::path &path);
int configure(Context &ctx, const std::string &service, bool serving);
} // namespace box1

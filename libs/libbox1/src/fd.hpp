// SPDX-License-Identifier: MIT
#pragma once
#include <cerrno>
#include <system_error>
#include <unistd.h>

namespace box1 {
inline int check(int value, const char *what) {
    if (value < 0)
        throw std::system_error(errno, std::generic_category(), what);
    return value;
}
struct Fd {
    int value;
    explicit Fd(int fd) : value(fd) {}
    Fd(const Fd &) = delete;
    Fd &operator=(const Fd &) = delete;
    ~Fd() {
        if (value >= 0)
            close(value);
    }
};
} // namespace box1

// SPDX-License-Identifier: MIT
#pragma once
#include <box1/ipc.hpp>
#include <sys/socket.h>
#include <sys/un.h>

namespace box1 {
namespace ipc __attribute__((visibility("hidden"))) {
    constexpr size_t max_frame = 32768;
    constexpr int socket_type = SOCK_SEQPACKET | SOCK_CLOEXEC | SOCK_NONBLOCK;

    fs::path directory(const fs::path &runtime, const std::string &service);
    sockaddr_un address(const fs::path &path);
    void handle(int fd, const Context &ctx, Handler handler);
} // namespace ipc
} // namespace box1

// SPDX-License-Identifier: MIT
#include "fd.hpp"
#include "ipc_internal.hpp"
#include <array>
#include <cstring>
#include <poll.h>
#include <pwd.h>

namespace box1 {
namespace ipc {
fs::path directory(const fs::path &runtime, const std::string &service) {
    return runtime / (service == "status" ? "box1" : "box1-" + service);
}

sockaddr_un address(const fs::path &path) {
    sockaddr_un addr{};
    addr.sun_family = AF_UNIX;
    if (path.string().size() >= sizeof(addr.sun_path))
        throw std::runtime_error("IPC path too long");
    std::strcpy(addr.sun_path, path.c_str());
    return addr;
}

static Json receive(int fd, int timeout) {
    pollfd p{fd, POLLIN, 0};
    if (poll(&p, 1, timeout) != 1)
        throw std::runtime_error("IPC timeout");
    std::array<char, max_frame> buf;
    int n = check(recv(fd, buf.data(), buf.size(), MSG_TRUNC), "receive");
    if (!n || size_t(n) > buf.size())
        throw std::runtime_error("invalid packet");
    return Json::parse(buf.begin(), buf.begin() + n);
}

void handle(int fd, const Context &ctx, Handler handler) {
    std::string reply;
    try {
        ucred peer{};
        socklen_t len = sizeof(peer);
        check(getsockopt(fd, SOL_SOCKET, SO_PEERCRED, &peer, &len), "credentials");
        std::string caller;
        if (auto *user = getpwuid(peer.uid))
            caller = user->pw_name;
#ifdef BOX1_HOST_TEST
        // Host integration tests run every role with one uid in a temporary tree.
        if (ctx.root != "/" && peer.uid == geteuid())
            caller = "@self";
#endif
        auto request = receive(fd, 10);
        reply = handler(ctx, caller, request).dump();
        if (reply.size() > max_frame)
            throw std::runtime_error("reply too large");
    } catch (const std::exception &) {
        reply = R"({"ok":false,"error":"request_failed"})";
    }
    send(fd, reply.data(), reply.size(), MSG_NOSIGNAL | MSG_DONTWAIT);
}

} // namespace ipc

Json query(const fs::path &runtime, const std::string &service) {
    auto addr = ipc::address(ipc::directory(runtime, service) / "ipc.sock");
    Fd client(check(socket(AF_UNIX, ipc::socket_type, 0), "socket"));
    check(connect(client.value, reinterpret_cast<sockaddr *>(&addr), sizeof(addr)), "connect");
    auto msg = ipc::receive(client.value, 50);
    if (msg.at("version") != 1 || msg.at("service") != service || !msg.at("data").is_object())
        throw std::runtime_error("unexpected IPC schema");
    return msg;
}

Json call(const Context &ctx, const std::string &service, const Json &request, int timeout) {
    auto addr = ipc::address(ipc::directory(ctx.runtime, service) / "api.sock");
    auto bytes = request.dump();
    if (bytes.size() > ipc::max_frame)
        throw std::runtime_error("request too large");
    Fd fd(check(socket(AF_UNIX, ipc::socket_type, 0), "socket"));
    check(connect(fd.value, reinterpret_cast<sockaddr *>(&addr), sizeof(addr)), "connect");
    check(send(fd.value, bytes.data(), bytes.size(), MSG_NOSIGNAL), "send");
    return ipc::receive(fd.value, timeout);
}

Json identify(const Context &ctx, const std::string &source, const std::string &token) {
    if (token.empty() || token.size() > 128)
        return {{"granted", false}};
    try {
        return call(ctx, "auth", {{"source", source}, {"token", token}, {"id", event_id()}}, 300);
    } catch (const std::exception &) {
        return {{"granted", false}, {"error", "auth_unavailable"}};
    }
}
} // namespace box1

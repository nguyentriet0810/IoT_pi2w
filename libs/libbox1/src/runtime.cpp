// SPDX-License-Identifier: MIT
#include "box1.hpp"
#include "fd.hpp"
#include <array>
#include <csignal>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <fcntl.h>
#include <fstream>
#include <iostream>
#include <poll.h>
#include <pwd.h>
#include <sys/epoll.h>
#include <sys/file.h>
#include <sys/signalfd.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/timerfd.h>
#include <sys/un.h>

namespace box1 {
namespace {
constexpr size_t max_frame = 32768;
constexpr int socket_type = SOCK_SEQPACKET | SOCK_CLOEXEC | SOCK_NONBLOCK;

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

void watch(int loop, int fd) {
    epoll_event event{};
    event.events = EPOLLIN;
    event.data.fd = fd;
    check(epoll_ctl(loop, EPOLL_CTL_ADD, fd, &event), "epoll_ctl");
}

void publish(const fs::path &dir, const Json &data) {
    const auto tmp = dir / "status.tmp";
    std::ofstream file;
    file.exceptions(std::ios::badbit | std::ios::failbit);
    file.open(tmp);
    file << data.dump() << '\n';
    file.close();
    fs::rename(tmp, dir / "status.json");
}

// Notify systemd only after producing a fresh snapshot. Accept filesystem
// and abstract notify sockets, including those used by the host tests.
void notify(const char *state) {
    const char *target = std::getenv("NOTIFY_SOCKET");
    if (!target || !target[0])
        return;
    auto addr = address(target);
    auto length = offsetof(sockaddr_un, sun_path) + std::strlen(target);
    if (target[0] == '@')
        addr.sun_path[0] = '\0';
    else
        ++length;
    Fd fd(check(socket(AF_UNIX, SOCK_DGRAM | SOCK_CLOEXEC | SOCK_NONBLOCK, 0), "notify socket"));
    check(sendto(fd.value, state, std::strlen(state), MSG_NOSIGNAL,
                 reinterpret_cast<sockaddr *>(&addr), length),
          "systemd notify");
}

Json receive(int fd, int timeout) {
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

void serve(const std::string &name, const Context &ctx, Probe probe, int interval,
           Handler handler) {
    const auto dir = directory(ctx.runtime, name);
    fs::create_directories(dir);
    Fd lock(check(open(dir.c_str(), O_DIRECTORY | O_RDONLY | O_CLOEXEC), "runtime directory"));
    check(flock(lock.value, LOCK_EX | LOCK_NB), "service already running");
    const auto path = dir / "ipc.sock";
    auto addr = address(path);
    if (fs::is_socket(fs::symlink_status(path)))
        fs::remove(path);

    sigset_t mask;
    sigemptyset(&mask);
    sigaddset(&mask, SIGTERM);
    sigaddset(&mask, SIGINT);
    check(sigprocmask(SIG_BLOCK, &mask, nullptr), "signal mask");
    Fd signals(check(signalfd(-1, &mask, SFD_CLOEXEC | SFD_NONBLOCK), "signalfd"));
    Fd server(check(socket(AF_UNIX, socket_type, 0), "socket"));
    check(bind(server.value, reinterpret_cast<sockaddr *>(&addr), sizeof(addr)), "bind");
    check(chmod(path.c_str(), 0660), "chmod socket");
    check(listen(server.value, 16), "listen");

    const auto api_path = dir / "api.sock";
    if (fs::is_socket(fs::symlink_status(api_path)))
        fs::remove(api_path);
    Fd api(ctx.active && handler ? check(socket(AF_UNIX, socket_type, 0), "API socket") : -1);
    if (api.value >= 0) {
        auto local = address(api_path);
        check(bind(api.value, reinterpret_cast<sockaddr *>(&local), sizeof(local)), "API bind");
        check(chmod(api_path.c_str(), 0660), "API chmod");
        check(listen(api.value, 16), "API listen");
    }
    Fd timer(check(timerfd_create(CLOCK_MONOTONIC, TFD_CLOEXEC | TFD_NONBLOCK), "timerfd"));
    itimerspec period{};
    period.it_interval = {interval / 1000, (interval % 1000) * 1000000L};
    period.it_value = period.it_interval;
    check(timerfd_settime(timer.value, 0, &period, nullptr), "timerfd_settime");
    Fd loop(check(epoll_create1(EPOLL_CLOEXEC), "epoll"));
    for (int fd : {signals.value, timer.value, server.value})
        watch(loop.value, fd);

    if (api.value >= 0)
        watch(loop.value, api.value);
    std::string frame;
    auto refresh = [&] {
        auto data = probe(ctx);
        Json message = {
            {"version", 1}, {"service", name}, {"time_unix", std::time(nullptr)}, {"data", data}};
        frame = message.dump();
        if (frame.size() > max_frame)
            throw std::runtime_error("IPC snapshot too large");
        if (name == "status")
            publish(dir, data);
    };
    refresh();
    notify("READY=1");
    for (;;) {
        epoll_event events[3]{};
        int count = epoll_wait(loop.value, events, 3, -1);
        if (count < 0 && errno == EINTR)
            continue;
        check(count, "epoll_wait");
        for (int i = 0; i < count; ++i) {
            const int fd = events[i].data.fd;
            if (fd == signals.value) {
                fs::remove(path);
                if (api.value >= 0)
                    fs::remove(api_path);
                return;
            }
            if (fd == timer.value) {
                uint64_t ticks;
                check(read(fd, &ticks, sizeof(ticks)), "read timer");
                refresh();
                notify("WATCHDOG=1");
            } else if (fd == api.value) {
                Fd peer(accept4(fd, nullptr, nullptr, SOCK_NONBLOCK | SOCK_CLOEXEC));
                if (peer.value >= 0)
                    handle(peer.value, ctx, handler);
            } else if (fd == server.value) {
                // One immutable packet per connection. Never wait for a reader.
                Fd peer(accept4(fd, nullptr, nullptr, SOCK_NONBLOCK | SOCK_CLOEXEC));
                if (peer.value < 0 && (errno == EAGAIN || errno == EINTR))
                    continue;
                check(peer.value, "accept");
                send(peer.value, frame.data(), frame.size(), MSG_NOSIGNAL | MSG_DONTWAIT);
            }
        }
    }
}
} // namespace

Json query(const fs::path &runtime, const std::string &service) {
    auto addr = address(directory(runtime, service) / "ipc.sock");
    Fd client(check(socket(AF_UNIX, socket_type, 0), "socket"));
    check(connect(client.value, reinterpret_cast<sockaddr *>(&addr), sizeof(addr)), "connect");
    pollfd poller{client.value, POLLIN, 0};
    if (!check(poll(&poller, 1, 50), "poll"))
        throw std::runtime_error("IPC timeout");
    std::array<char, max_frame> buf;
    int n = check(recv(client.value, buf.data(), buf.size(), MSG_TRUNC), "recv");
    if (!n || size_t(n) > buf.size())
        throw std::runtime_error("bad IPC frame size");
    auto msg = Json::parse(buf.begin(), buf.begin() + n);
    if (msg.at("version") != 1 || msg.at("service") != service || !msg.at("data").is_object())
        throw std::runtime_error("unexpected IPC schema");
    return msg;
}

Json call(const Context &ctx, const std::string &service, const Json &request, int timeout) {
    auto addr = address(directory(ctx.runtime, service) / "api.sock");
    auto bytes = request.dump();
    if (bytes.size() > max_frame)
        throw std::runtime_error("request too large");
    Fd fd(check(socket(AF_UNIX, socket_type, 0), "socket"));
    check(connect(fd.value, reinterpret_cast<sockaddr *>(&addr), sizeof(addr)), "connect");
    check(send(fd.value, bytes.data(), bytes.size(), MSG_NOSIGNAL), "send");
    return receive(fd.value, timeout);
}

int run(const std::string &service, int argc, char **argv, Probe probe, Handler handler) {
    try {
        Context ctx;
        std::string mode;
        for (int i = 1; i < argc; ++i) {
            std::string arg = argv[i];
            if (arg == "--config-dir" && i + 1 < argc)
                ctx.config = argv[++i];
            else if (arg == "--run-dir" && i + 1 < argc)
                ctx.runtime = argv[++i];
            else if (arg == "--root" && i + 1 < argc)
                ctx.root = argv[++i];
            else if (arg == "--gpiochip" && i + 1 < argc &&
                     (service == "status" || service == "network"))
                ctx.gpiochip = argv[++i];
            else if ((arg == "--serve" || arg == "--watch" || arg == "--query" ||
                      arg == "--once") &&
                     mode.empty())
                mode = arg;
            else
                throw std::runtime_error("invalid argument: " + arg);
        }
        if (!ctx.gpiochip.empty() && !mode.empty() && mode != "--once")
            throw std::runtime_error("GPIO sampling is only available in one-shot mode");
        if (mode == "--query") {
            std::cout << query(ctx.runtime, service).dump(2) << '\n';
            return 0;
        }
        ctx.hardware = load(ctx.config / "hardware.json");
        ctx.settings = load(ctx.config / (service + ".json"));
        if (ctx.settings.at("mode") == "active") {
            if (mode != "--serve" || service == "status")
                throw std::runtime_error("active operation requires --serve on a worker");
            ctx.active = true;
        } else if (ctx.settings.at("mode") != "observe")
            throw std::runtime_error("invalid service mode");
        const auto &ms = ctx.settings.at("interval_ms");
        if (!ms.is_number_integer() || ms < 20 || ms > 10000)
            throw std::runtime_error("interval_ms must be 20..10000");
        if (mode == "--serve" || mode == "--watch")
            serve(service, ctx, probe, ctx.active ? ms.get<int>() : std::max(150, ms.get<int>()),
                  handler);
        else
            std::cout << probe(ctx).dump(2) << '\n';
        return 0;
    } catch (const std::exception &e) {
        std::cerr << "box1-" << service << ": " << e.what() << '\n';
        return 1;
    }
}
} // namespace box1

// SPDX-License-Identifier: MIT
#include "box1.hpp"
#include "fd.hpp"
#include <chrono>
#include <fcntl.h>
#include <linux/i2c-dev.h>
#include <sys/ioctl.h>
#include <termios.h>

namespace box1 {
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
Device::~Device() {
    reset();
}
void Device::reset(int file) {
    if (fd >= 0)
        close(fd);
    fd = file;
}
// Native USB OTG Device CDC ACM exposes a TTY without a physical UART.
// Retain the existing line coding and disable the Linux line discipline.
void Device::cdc(const fs::path &path) {
    cdc(path, false);
}
void Device::cdc(const fs::path &path, bool writable) {
    const int access = writable ? O_RDWR : O_RDONLY;
    Fd handle(check(open(path.c_str(), access | O_NOCTTY | O_NONBLOCK | O_CLOEXEC), "CDC ACM"));
    termios term{};
    check(tcgetattr(handle.value, &term), "CDC settings");
    cfmakeraw(&term);
    term.c_cflag |= CLOCAL | CREAD;
    check(tcsetattr(handle.value, TCSANOW, &term), "CDC raw mode");
    reset(handle.value);
    handle.value = -1;
}
void Device::serial(const fs::path &path, unsigned baud) {
    speed_t speed;
    switch (baud) {
    case 9600:
        speed = B9600;
        break;
    case 115200:
        speed = B115200;
        break;
    case 230400:
        speed = B230400;
        break;
    case 460800:
        speed = B460800;
        break;
    case 921600:
        speed = B921600;
        break;
    default:
        throw std::runtime_error("unsupported baudrate");
    }
    Fd handle(check(open(path.c_str(), O_RDWR | O_NOCTTY | O_NONBLOCK | O_CLOEXEC), "serial"));
    termios term{};
    check(tcgetattr(handle.value, &term), "get serial settings");
    cfmakeraw(&term);
    term.c_cflag |= CLOCAL | CREAD;
    term.c_cflag &= ~(CRTSCTS | CSTOPB);
    check(cfsetspeed(&term, speed), "baudrate");
    check(tcsetattr(handle.value, TCSANOW, &term), "set serial settings");
    reset(handle.value);
    handle.value = -1;
}
void Device::i2c(const Context &ctx, int address) {
    const auto bus = ctx.hardware.at("i2c").at("bus").get<int>();
#ifdef BOX1_HOST_TEST
    if (ctx.root != "/" && ctx.settings.value("test_i2c", false)) {
        reset(
            check(open((ctx.root / ("i2c-" + std::to_string(address))).c_str(), O_RDWR | O_CLOEXEC),
                  "test bus"));
        return;
    }
#endif
    reset(check(open(ctx.path("/dev/i2c-" + std::to_string(bus)).c_str(), O_RDWR | O_CLOEXEC),
                "I2C bus"));
    check(ioctl(fd, I2C_SLAVE, address), "I2C address");
}
void Device::write_all(const void *data, size_t len) const {
    if (write(fd, data, len) != static_cast<ssize_t>(len))
        throw std::runtime_error("short device write");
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

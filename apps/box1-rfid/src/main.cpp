// SPDX-License-Identifier: MIT
#include "iso14443a.hpp"
#include <box1/hal.hpp>
#include <box1/ipc.hpp>
#include <box1/runtime.hpp>
#include <fcntl.h>
#include <linux/spi/spidev.h>
#include <sys/ioctl.h>
#include <thread>
#include <vector>
using namespace box1;
namespace {
using iso14443a::Bytes;
// Optional SPI0 adapter. Reject collisions, bad BCC/SAK and partial UIDs.
struct Reader {
    Device dev;
    uint32_t speed = 0;
    uint8_t transfer(uint8_t address, uint8_t value) {
        uint8_t tx[2] = {address, value}, rx[2]{};
        spi_ioc_transfer tr{};
        tr.tx_buf = reinterpret_cast<uintptr_t>(tx);
        tr.rx_buf = reinterpret_cast<uintptr_t>(rx);
        tr.len = 2;
        tr.speed_hz = speed;
        tr.bits_per_word = 8;
        if (ioctl(dev.fd, SPI_IOC_MESSAGE(1), &tr) != 2)
            throw std::runtime_error("SPI");
        return rx[1];
    }
    void put(uint8_t reg, uint8_t value) { transfer(reg << 1, value); }
    uint8_t get(uint8_t reg) { return transfer(0x80 | (reg << 1), 0); }
    void init(const fs::path &path, uint32_t hz) {
        speed = hz;
        dev.reset(open(path.c_str(), O_RDWR | O_CLOEXEC));
        uint8_t mode = SPI_MODE_0;
        if (dev.fd < 0 || ioctl(dev.fd, SPI_IOC_WR_MODE, &mode) < 0)
            throw std::runtime_error("SPI mode");
        auto version = get(0x37);
        if (version != 0x91 && version != 0x92)
            throw std::runtime_error("unknown chip");
        put(0x01, 0x0f);
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        put(0x12, 0);
        put(0x13, 0);
        put(0x15, 0x40);
        put(0x14, get(0x14) | 3);
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    Bytes exchange(const Bytes &tx, int expected, uint8_t lastbits = 0) {
        put(0x01, 0);
        put(0x04, 0x7f);
        put(0x0a, 0x80);
        for (auto b : tx)
            put(9, b);
        put(0x0d, lastbits);
        put(1, 0x0c);
        put(0x0d, 0x80 | lastbits);
        const auto until = monotonic_ms() + 15;
        while (!(get(4) & 0x20)) {
            if (monotonic_ms() >= until) {
                put(1, 0);
                return {};
            }
            std::this_thread::sleep_for(std::chrono::microseconds(250));
        }
        if ((get(6) & 0xdf) || (get(0x0c) & 7) || get(0x0a) != expected)
            return {};
        Bytes response;
        for (int i = 0; i < expected; ++i)
            response.push_back(get(9));
        return response;
    }

    std::string scan() {
        return iso14443a::scan([this](const Bytes &data, int expected, uint8_t bits = 0) {
            return exchange(data, expected, bits);
        });
    }
};
} // namespace
static Json snapshot(const Context &ctx) {
    const auto &reader = ctx.hardware.at("rfid");
    auto path = reader.at("device").get<std::string>();
    Json result = {{"device", path},
                   {"spi_present", present(ctx.path(path))},
                   {"model", reader.at("model")},
                   {"reset_control", false},
                   {"reading", false}};
    if (!ctx.active)
        return result;
    auto hz = ctx.settings.at("speed_hz").get<unsigned>();
    if (reader.at("model") != "MFRC522" || ctx.settings.at("driver") != "mfrc522" ||
        path != "/dev/spidev0.0" || hz < 100000 || hz > 10000000)
        throw std::runtime_error("confirm SPI0 MFRC522 profile");
    static Reader spi;
    static std::string previous;
    static int absent = 0;
    static unsigned scans = 0;
    try {
        if (spi.dev.fd < 0)
            spi.init(ctx.path(path), hz);
        auto uid = spi.scan();
        result["reading"] = true;
        if (uid.empty()) {
            if (absent < 3)
                ++absent;
            if (absent >= 3)
                previous.clear();
        } else {
            absent = 0;
            if (uid != previous) {
                previous = uid;
                ++scans;
                identify(ctx, "rfid", uid);
            }
        }
    } catch (...) {
        spi.dev.reset();
        result["error"] = "spi";
    }
    result["scans"] = scans;
    return result;
}
int main(int argc, char **argv) {
    return run("rfid", argc, argv, snapshot);
}

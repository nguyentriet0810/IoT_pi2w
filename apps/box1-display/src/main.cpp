// SPDX-License-Identifier: MIT
#include <array>
#include <box1/hal.hpp>
#include <box1/ipc.hpp>
#include <box1/runtime.hpp>
#include <cctype>
#include <vector>
using namespace box1;
namespace {
using Glyph = std::array<unsigned char, 5>;
using Page = std::array<unsigned char, 128>;
Glyph glyph(char symbol) {
    static const char keys[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ:-/ ";
    static const Glyph font[] = {
        {62, 81, 73, 69, 62},   {0, 66, 127, 64, 0},   {98, 81, 73, 73, 70},  {34, 65, 73, 73, 54},
        {24, 20, 18, 127, 16},  {39, 69, 69, 69, 57},  {60, 74, 73, 73, 48},  {1, 113, 9, 5, 3},
        {54, 73, 73, 73, 54},   {6, 73, 73, 41, 30},   {126, 9, 9, 9, 126},   {127, 73, 73, 73, 54},
        {62, 65, 65, 65, 34},   {127, 65, 65, 34, 28}, {127, 73, 73, 73, 65}, {127, 9, 9, 9, 1},
        {62, 65, 73, 73, 122},  {127, 8, 8, 8, 127},   {0, 65, 127, 65, 0},   {32, 64, 65, 63, 1},
        {127, 8, 20, 34, 65},   {127, 64, 64, 64, 64}, {127, 2, 12, 2, 127},  {127, 4, 8, 16, 127},
        {62, 65, 65, 65, 62},   {127, 9, 9, 9, 6},     {62, 65, 81, 33, 94},  {127, 9, 25, 41, 70},
        {38, 73, 73, 73, 50},   {1, 1, 127, 1, 1},     {63, 64, 64, 64, 63},  {31, 32, 64, 32, 31},
        {127, 32, 24, 32, 127}, {99, 20, 8, 20, 99},   {7, 8, 112, 8, 7},     {97, 81, 73, 69, 67},
        {0, 0, 36, 0, 0},       {8, 8, 8, 8, 8},       {32, 16, 8, 4, 2},     {}};
    static_assert(std::size(font) == sizeof(keys) - 1);
    auto index =
        std::string_view(keys).find(char(std::toupper(static_cast<unsigned char>(symbol))));
    return index == std::string_view::npos ? Glyph{} : font[index];
}
struct Screen {
    Device dev;
    std::array<Page, 8> cache{};
    bool initialized = false;
    void draw(const Context &ctx, int addr, int offset, const std::vector<std::string> &rows) {
        if (!initialized) {
            dev.i2c(ctx, addr);
            // SH1106, 128x64 panel with internal DC-DC converter.
            const unsigned char init[] = {0,    0xae, 0xd5, 0x80, 0xa8, 63,   0xd3,
                                          0,    0x40, 0xad, 0x8b, 0xa1, 0xc8, 0xda,
                                          0x12, 0x81, 0x60, 0xa4, 0xa6};
            dev.write_all(init, sizeof(init));
        }
        for (size_t page = 0; page < 8; ++page) {
            Page pixels{};
            if (page < rows.size()) {
                size_t column = 0;
                for (char c : rows[page]) {
                    if (column + 5 > pixels.size())
                        break;
                    for (auto b : glyph(c))
                        pixels[column++] = b;
                    ++column;
                }
            }
            if (initialized && pixels == cache[page])
                continue;
            const unsigned char command[] = {0, static_cast<unsigned char>(0xb0 + page),
                                             static_cast<unsigned char>(offset), 0x10};
            dev.write_all(command, sizeof(command));
            for (size_t col = 0; col < pixels.size(); col += 16) {
                unsigned char packet[17] = {0x40};
                std::copy_n(pixels.begin() + col, 16, packet + 1);
                dev.write_all(packet, sizeof(packet));
            }
            cache[page] = pixels;
        }
        if (!initialized) {
            const unsigned char on[] = {0, 0xaf};
            dev.write_all(on, sizeof(on));
            initialized = true;
        }
    }
};
} // namespace
static Json snapshot(const Context &ctx) {
    const auto &bus = ctx.hardware.at("i2c");
    auto path = "/dev/i2c-" + std::to_string(bus.at("bus").get<int>());
    Json result = {{"device", "SH1106"},
                   {"address", bus.at("sh1106_address")},
                   {"bus", path},
                   {"bus_present", present(ctx.path(path))},
                   {"probed", false}};
    if (!ctx.active)
        return result;
    auto address = bus.at("sh1106_address").get<std::string>();
    int offset = ctx.settings.at("column_offset");
    if ((address != "0x3c" && address != "0x3C" && address != "0x3d" && address != "0x3D") ||
        offset < 0 || offset > 4)
        throw std::runtime_error("invalid SH1106 address or offset");
    std::vector<std::string> rows = {"BOX 1", "CONTROLLER OFFLINE"};
    try {
        const auto data = query(ctx.runtime, "controller").at("data");
        auto age = monotonic_ms() - data.at("screen_at_ms").get<long long>();
        if (age >= 0 && age < 3000)
            rows = data.at("screen").get<std::vector<std::string>>();
    } catch (...) {
    }
    static Screen screen;
    try {
        screen.draw(ctx, std::stoi(address, nullptr, 16), offset, rows);
        result["probed"] = true;
    } catch (...) {
        screen.dev.reset();
        screen.initialized = false;
        result["error"] = "i2c";
    }
    return result;
}
int main(int argc, char **argv) {
    return run("display", argc, argv, snapshot);
}

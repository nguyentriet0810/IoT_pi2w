// SPDX-License-Identifier: MIT
#include <box1.hpp>
#include <iostream>

int main(int argc, char **argv) {
    if (argc == 3 && std::string(argv[1]) == "--read-dt") {
        try {
            const auto pins = box1::selector_pins(argv[2], 54);
            std::cout << pins[0] << " " << pins[1] << '\n';
            return 0;
        } catch (const std::exception &e) {
            std::cerr << e.what() << '\n';
            return 5;
        }
    }
    if (argc != 2)
        return 1;
    auto config = box1::load(argv[1]);
    auto codes = config.at("network_selector").at("codes");
    const char *expected[] = {"auto", "wifi", "4g", "error"};
    for (unsigned value = 0; value < 4; ++value) {
        int samples = 0;
        auto data = box1::debounce(codes, [&] {
            ++samples;
            return value;
        });
        if (samples != 6 || data.at("requested") != expected[value])
            return 2;
    }
    int samples = 0;
    auto bounced = box1::debounce(codes, [&] { return ++samples < 6 ? 3 : 1; });
    if (samples != 11 || bounced.at("requested") != "wifi")
        return 3;
    samples = 0;
    auto unstable = box1::debounce(codes, [&] { return ++samples % 2; });
    if (samples != 50 || unstable.at("requested") != "unstable" || !unstable.at("ab").is_null())
        return 4;
    std::cout << "Selector and debounce passed\n";
}

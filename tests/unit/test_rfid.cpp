// SPDX-License-Identifier: MIT
#include "iso14443a.hpp"
#include <stdexcept>

using namespace iso14443a;

int main() {
    // CRC_A example for the ISO14443-A HLTA command.
    if (crc_a({0x50, 0}) != 0xcd57)
        return 1;
    for (int levels : {1, 2, 3}) {
        for (int fault : {0, 1, 2, 3}) {
            auto uid = scan([&](const Bytes &frame, int expected, uint8_t bits = 0) -> Bytes {
                if (frame[0] == 0x52) {
                    if (bits != 7 || expected != 2)
                        throw std::runtime_error("invalid WUPA");
                    return fault == 3 ? Bytes{} : Bytes{4, 0};
                }
                if (frame[0] == 0x50)
                    return {};
                int level = (frame[0] - 0x93) / 2 + 1;
                if (level > levels)
                    throw std::runtime_error("unexpected cascade");
                if (frame[1] == 0x20) {
                    Bytes part = {uint8_t(level < levels ? 0x88 : 0xAA), 1, 2, 3, 0};
                    part[4] = part[0] ^ (fault == 1 ? 1 : 0);
                    return part;
                }
                if (frame[1] != 0x70 || crc_a(frame) != 0 || expected != 3)
                    throw std::runtime_error("invalid SELECT");
                Bytes sak = {uint8_t(level < levels ? 4 : 0)};
                auto crc = crc_a(sak);
                sak.push_back((crc & 255) ^ (fault == 2 ? 1 : 0));
                sak.push_back(crc >> 8);
                return sak;
            });
            if (fault && !uid.empty())
                return 2;
            if (!fault && uid != std::string(levels > 1 ? "010203" : "") +
                                     (levels > 2 ? "010203" : "") + "AA010203")
                return 3;
        }
    }
}

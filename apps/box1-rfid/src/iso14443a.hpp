// SPDX-License-Identifier: MIT
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace iso14443a {
using Bytes = std::vector<uint8_t>;
inline uint16_t crc_a(const Bytes &bytes) {
    uint16_t value = 0x6363;
    for (uint8_t b : bytes) {
        value ^= b;
        for (int i = 0; i < 8; ++i)
            value = (value >> 1) ^ ((value & 1) ? 0x8408 : 0);
    }
    return value;
}
template <class Exchange> std::string scan(Exchange exchange) {
    if (exchange({0x52}, 2, 7).size() != 2)
        return {};
    std::string uid;
    for (uint8_t cascade : {0x93, 0x95, 0x97}) {
        auto part = exchange({cascade, 0x20}, 5);
        if (part.size() != 5 || (part[0] ^ part[1] ^ part[2] ^ part[3]) != part[4])
            return {};
        Bytes select = {cascade, 0x70};
        select.insert(select.end(), part.begin(), part.end());
        auto crc = crc_a(select);
        select.push_back(crc & 255);
        select.push_back(crc >> 8);
        auto sak = exchange(select, 3);
        if (sak.size() != 3 || crc_a(sak) != 0)
            return {};
        bool more = sak[0] & 4;
        if (more && part[0] != 0x88)
            return {};
        for (int i = more ? 1 : 0; i < 4; ++i) {
            const char *hex = "0123456789ABCDEF";
            uid += hex[part[i] >> 4];
            uid += hex[part[i] & 15];
        }
        if (!more) {
            // HALT uses CRC_A. A card in HALT is expected to remain silent.
            Bytes halt = {0x50, 0};
            auto check = crc_a(halt);
            halt.push_back(check & 255);
            halt.push_back(check >> 8);
            exchange(halt, 1);
            return uid;
        }
    }
    return {};
}
} // namespace iso14443a

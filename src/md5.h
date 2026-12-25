#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>

namespace swf {

// 轻量无依赖 RFC 1321 MD5 实现，用于验证/重算 VolumeInfo.config 头部 md5[16]。
inline void Md5Digest(const uint8_t* data, size_t len, uint8_t out[16]) {
    static constexpr uint32_t kShifts[64] = {
        7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22,
        5,  9, 14, 20, 5,  9, 14, 20, 5,  9, 14, 20, 5,  9, 14, 20,
        4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23,
        6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21
    };

    static constexpr uint32_t kConsts[64] = {
        0xd76aa478u, 0xe8c7b756u, 0x242070dbu, 0xc1bdceeeu,
        0xf57c0fafu, 0x4787c62au, 0xa8304613u, 0xfd469501u,
        0x698098d8u, 0x8b44f7afu, 0xffff5bb1u, 0x895cd7beu,
        0x6b901122u, 0xfd987193u, 0xa679438eu, 0x49b40821u,
        0xf61e2562u, 0xc040b340u, 0x265e5a51u, 0xe9b6c7aau,
        0xd62f105du, 0x02441453u, 0xd8a1e681u, 0xe7d3fbc8u,
        0x21e1cde6u, 0xc33707d6u, 0xf4d50d87u, 0x455a14edu,
        0xa9e3e905u, 0xfcefa3f8u, 0x676f02d9u, 0x8d2a4c8au,
        0xfffa3942u, 0x8771f681u, 0x6d9d6122u, 0xfde5380cu,
        0xa4beea44u, 0x4bdecfa9u, 0xf6bb4b60u, 0xbebfbc70u,
        0x289b7ec6u, 0xeaa127fau, 0xd4ef3085u, 0x04881d05u,
        0xd9d4d039u, 0xe6db99e5u, 0x1fa27cf8u, 0xc4ac5665u,
        0xf4292244u, 0x432aff97u, 0xab9423a7u, 0xfc93a039u,
        0x655b59c3u, 0x8f0ccc92u, 0xffeff47du, 0x85845dd1u,
        0x6fa87e4fu, 0xfe2ce6e0u, 0xa3014314u, 0x4e0811a1u,
        0xf7537e82u, 0xbd3af235u, 0x2ad7d2bbu, 0xeb86d391u
    };

    auto rotl = [](uint32_t x, uint32_t n) -> uint32_t {
        return (x << n) | (x >> (32u - n));
    };

    uint32_t state[4] = {0x67452301u, 0xefcdab89u, 0x98badcfeu, 0x10325476u};
    uint8_t  block[64]{};
    size_t   bufLen = 0;
    uint64_t bitLen = static_cast<uint64_t>(len) * 8ull;

    auto transform = [&](const uint8_t chunk[64]) {
        uint32_t m[16];
        for (size_t i = 0; i < 16; ++i) {
            m[i] = static_cast<uint32_t>(chunk[i * 4]) |
                   (static_cast<uint32_t>(chunk[i * 4 + 1]) << 8) |
                   (static_cast<uint32_t>(chunk[i * 4 + 2]) << 16) |
                   (static_cast<uint32_t>(chunk[i * 4 + 3]) << 24);
        }
        uint32_t a = state[0], b = state[1], c = state[2], d = state[3];
        for (uint32_t i = 0; i < 64; ++i) {
            uint32_t f = 0, g = 0;
            if (i < 16) {
                f = (b & c) | ((~b) & d);
                g = i;
            } else if (i < 32) {
                f = (d & b) | ((~d) & c);
                g = (5u * i + 1u) & 15u;
            } else if (i < 48) {
                f = b ^ c ^ d;
                g = (3u * i + 5u) & 15u;
            } else {
                f = c ^ (b | (~d));
                g = (7u * i) & 15u;
            }
            const uint32_t tmp = d;
            d = c;
            c = b;
            b = b + rotl(a + f + kConsts[i] + m[g], kShifts[i]);
            a = tmp;
        }
        state[0] += a;
        state[1] += b;
        state[2] += c;
        state[3] += d;
    };

    size_t offset = 0;
    while (offset + 64 <= len) {
        transform(data + offset);
        offset += 64;
    }
    bufLen = len - offset;
    if (bufLen > 0) {
        std::memcpy(block, data + offset, bufLen);
    }

    block[bufLen++] = 0x80u;
    if (bufLen > 56) {
        std::memset(block + bufLen, 0, 64 - bufLen);
        transform(block);
        bufLen = 0;
    }
    std::memset(block + bufLen, 0, 56 - bufLen);
    for (size_t i = 0; i < 8; ++i) {
        block[56 + i] = static_cast<uint8_t>((bitLen >> (i * 8)) & 0xFFu);
    }
    transform(block);

    for (size_t i = 0; i < 4; ++i) {
        out[i * 4]     = static_cast<uint8_t>(state[i] & 0xFFu);
        out[i * 4 + 1] = static_cast<uint8_t>((state[i] >> 8) & 0xFFu);
        out[i * 4 + 2] = static_cast<uint8_t>((state[i] >> 16) & 0xFFu);
        out[i * 4 + 3] = static_cast<uint8_t>((state[i] >> 24) & 0xFFu);
    }
}

inline std::string BytesToHex(const uint8_t* data, size_t len) {
    static constexpr char kHex[] = "0123456789abcdef";
    std::string out;
    out.reserve(len * 2);
    for (size_t i = 0; i < len; ++i) {
        out.push_back(kHex[(data[i] >> 4) & 0x0Fu]);
        out.push_back(kHex[data[i] & 0x0Fu]);
    }
    return out;
}

}  // namespace swf

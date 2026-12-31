// qrvmone: Fast Quantum Resistant Virtual Machine implementation
// SPDX-License-Identifier: MIT
//
// Adapted from tiny_sha3 (https://github.com/mjosaarinen/tiny_sha3) for fixed-size
// SHA3-512 with explicit little-endian lane access and no streaming state.
// Copyright (c) 2011 Markku-Juhani O. Saarinen <mjos@iki.fi>
//
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files (the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:
//
// The above copyright notice and this permission notice shall be included in
// all copies or substantial portions of the Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
// SOFTWARE.
#pragma once

#include <intx/intx.hpp>
#include <qrvmc/qrvmc.hpp>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace qrvmone
{
namespace detail
{
inline void keccakf1600(uint64_t (&state)[25]) noexcept
{
    static constexpr uint64_t round_constants[] = {
        0x0000000000000001, 0x0000000000008082, 0x800000000000808a, 0x8000000080008000,
        0x000000000000808b, 0x0000000080000001, 0x8000000080008081, 0x8000000000008009,
        0x000000000000008a, 0x0000000000000088, 0x0000000080008009, 0x000000008000000a,
        0x000000008000808b, 0x800000000000008b, 0x8000000000008089, 0x8000000000008003,
        0x8000000000008002, 0x8000000000000080, 0x000000000000800a, 0x800000008000000a,
        0x8000000080008081, 0x8000000000008080, 0x0000000080000001, 0x8000000080008008};
    static constexpr int rotations[24] = {
        1, 3, 6, 10, 15, 21, 28, 36, 45, 55, 2, 14, 27, 41, 56, 8, 25, 43, 62, 18, 39, 61, 20, 44};
    static constexpr size_t lanes[24] = {
        10, 7, 11, 17, 18, 3, 5, 16, 8, 21, 24, 4, 15, 23, 19, 13, 12, 2, 20, 14, 22, 9, 6, 1};

    for (const auto rc : round_constants)
    {
        // Theta.
        uint64_t column[5];
        for (size_t x = 0; x < 5; ++x)
            column[x] = state[x] ^ state[x + 5] ^ state[x + 10] ^ state[x + 15] ^ state[x + 20];
        for (size_t x = 0; x < 5; ++x)
        {
            const auto delta = column[(x + 4) % 5] ^ std::rotl(column[(x + 1) % 5], 1);
            for (size_t i = x; i < 25; i += 5)
                state[i] ^= delta;
        }

        // Rho and Pi move the 24 non-origin lanes in a single cycle.
        auto lane = state[1];
        for (size_t i = 0; i < 24; ++i)
        {
            const auto next = state[lanes[i]];
            state[lanes[i]] = std::rotl(lane, rotations[i]);
            lane = next;
        }

        // Chi, followed by Iota.
        for (size_t i = 0; i < 25; i += 5)
        {
            uint64_t row[5];
            std::memcpy(row, &state[i], sizeof(row));
            for (size_t x = 0; x < 5; ++x)
                state[i + x] ^= ~row[(x + 1) % 5] & row[(x + 2) % 5];
        }
        state[0] ^= rc;
    }
}
}  // namespace detail

/// FIPS 202 SHA3-512. Each 72-byte block contains nine little-endian lanes.
/// The legacy KECCAK512 opcode uses a different suffix and stays on ethash.
inline qrvmc::bytes64 sha3_512(const uint8_t* data, size_t size) noexcept
{
    constexpr size_t rate = 72;
    uint64_t state[25]{};
    const auto absorb = [&state](const uint8_t* block) noexcept {
        for (size_t i = 0; i < rate / 8; ++i)
            state[i] ^= intx::le::unsafe::load<uint64_t>(block + i * 8);
        detail::keccakf1600(state);
    };
    while (size >= rate)
    {
        absorb(data);
        data += rate;
        size -= rate;
    }

    // Always append a padded block, including when the input ends at the rate boundary.
    uint8_t last[rate]{};
    if (size != 0)
        std::memcpy(last, data, size);
    last[size] = 0x06;
    last[rate - 1] |= 0x80;
    absorb(last);

    qrvmc::bytes64 result;
    for (size_t i = 0; i < sizeof(result.bytes) / 8; ++i)
        intx::le::unsafe::store(result.bytes + i * 8, state[i]);
    return result;
}
}  // namespace qrvmone

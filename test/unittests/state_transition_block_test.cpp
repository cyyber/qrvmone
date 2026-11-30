// qrvmone: Fast Quantum Resistant Virtual Machine implementation
// Copyright 2023 The evmone Authors.
// SPDX-License-Identifier: Apache-2.0

#include "../utils/bytecode.hpp"
#include "state_transition.hpp"

using namespace qrvmc::literals;
using namespace qrvmone::test;

TEST_F(state_transition, block_apply_withdrawal)
{
    static constexpr auto withdrawal_address = "Q8888"_address;

    block.withdrawals = {{withdrawal_address, 3}};
    tx.to = To;
    expect.post[withdrawal_address].balance = intx::uint256{3} * 1'000'000'000;
}

TEST_F(state_transition, blockhash_known)
{
    // BLOCKHASH pushes the hash the environment has of the block: a Keccak-512 hash as in
    // go-qrl, so all of its 64 bytes.
    static constexpr auto hash =
        0x1337000000000000000000000000000000000000000000000000000000000000c305d826e3784046a7e9d31128ef98d3e96133fe454c16ef630574d967dfdb1a_bytes64;

    block.number = 2;
    block.known_block_hashes = {{1, hash}};
    tx.to = To;
    pre.insert(*tx.to, {.code = sstore(0, push(1) + OP_BLOCKHASH)});
    expect.post[*tx.to].storage[0x00_bytes64] = hash;
}

TEST_F(state_transition, blockhash_unknown)
{
    // A block the environment has no hash of has the one go-qrl's state tests make up
    // (vmTestBlockHash): the Keccak-512 hash of the block number in decimal, here of "1".
    // The hash the environment has is of another block.
    block.number = 2;
    block.known_block_hashes = {{0, 0x01_bytes64}};
    tx.to = To;
    pre.insert(*tx.to, {.code = sstore(0, push(1) + OP_BLOCKHASH)});
    expect.post[*tx.to].storage[0x00_bytes64] =
        0x00197a4f5f1ff8c356a78f6921b5a6bfbf71df8dbd313fbc5095a55de756bfa1ea7240695005149294f2a2e419ae251fe2f7dbb67c3bb647c2ac1be05eec7ef9_bytes64;
}

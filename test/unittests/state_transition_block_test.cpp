// qrvmone: Fast Quantum Resistant Virtual Machine implementation
// Copyright 2023 The evmone Authors.
// SPDX-License-Identifier: Apache-2.0

#include "../utils/bytecode.hpp"
#include "state_transition.hpp"
#include <test/state/errors.hpp>

using namespace qrvmc::literals;
using namespace qrvmone::test;

TEST_F(state_transition, block_apply_withdrawal)
{
    static constexpr auto withdrawal_address = "Q8888"_address;

    block.withdrawals = {{withdrawal_address, 3}};
    tx.to = To;
    expect.post[withdrawal_address].balance = intx::uint256{3} * 1'000'000'000;
}

TEST_F(state_transition, block_apply_empty_withdrawal)
{
    // A withdrawal of nothing touches its recipient and no more: an address without an
    // account has none after the block, as in go-qrl. The second withdrawal is to an
    // account that exists.
    static constexpr auto no_account = "Q8888"_address;
    static constexpr auto account = "Q9999"_address;

    pre.insert(account, {.balance = 5});
    block.withdrawals = {{no_account, 0}, {account, 0}};
    tx.to = To;
    expect.post[no_account].exists = false;
    expect.post[account].balance = 5;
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
    // The hash the environment has is of another block. The receipt tells which block there
    // was no hash of: qrvmone-t8n fails on it, as go-qrl's t8n does.
    block.number = 2;
    block.known_block_hashes = {{0, 0x01_bytes64}};
    tx.to = To;
    pre.insert(*tx.to, {.code = sstore(0, push(1) + OP_BLOCKHASH)});
    expect.missing_block_hash = 1;
    expect.post[*tx.to].storage[0x00_bytes64] =
        0x00197a4f5f1ff8c356a78f6921b5a6bfbf71df8dbd313fbc5095a55de756bfa1ea7240695005149294f2a2e419ae251fe2f7dbb67c3bb647c2ac1be05eec7ef9_bytes64;
}

TEST_F(state_transition, blockhash_unknown_first_of_two)
{
    // The first block without a hash is the one reported, also when the call that asked
    // for it is reverted. A block outside of the 256 before the current one has no hash
    // to give and is not asked for.
    block.number = 300;
    block.known_block_hashes = {{298, 0x01_bytes64}};
    tx.to = To;
    pre.insert(*tx.to,
        {.code = push(299) + OP_BLOCKHASH + push(297) + OP_BLOCKHASH + push(298) + OP_BLOCKHASH +
                 push(43) + OP_BLOCKHASH + push(300) + OP_BLOCKHASH + revert(0, 0)});
    expect.status = QRVMC_REVERT;
    expect.post[*tx.to].exists = true;
    expect.missing_block_hash = 299;
}

TEST_F(state_transition, chainid_default)
{
    // A transaction without a chain id is on the chain 1 of go-qrl's tests.
    tx.to = To;
    pre.insert(*tx.to, {.code = sstore(0, OP_CHAINID)});
    expect.post[*tx.to].storage[0x00_bytes64] = 0x01_bytes64;
}

TEST_F(state_transition, chainid_of_transaction)
{
    // CHAINID pushes the chain id of the transaction: the --state.chainid of qrvmone-t8n.
    tx.to = To;
    tx.chain_id = 32382;
    pre.insert(*tx.to, {.code = sstore(0, OP_CHAINID)});
    expect.post[*tx.to].storage[0x00_bytes64] = 0x7e7e_bytes64;
}

namespace
{
/// Executes a transaction of a block on the state and returns its receipt.
TransactionReceipt apply(State& state, const BlockInfo& block, const Transaction& tx)
{
    static qrvmc::VM vm{qrvmc_create_qrvmone()};
    auto res = qrvmone::state::transition(state, block, tx, QRVMC_ZOND, vm);
    if (holds_alternative<std::error_code>(res))
        throw std::runtime_error{get<std::error_code>(res).message()};
    return get<TransactionReceipt>(std::move(res));
}

constexpr auto block_sender_a = "Qa1"_address;
constexpr auto block_sender_b = "Qb1"_address;
constexpr auto block_contract = "Qc001"_address;
}  // namespace

TEST(state_block, storage_is_cold_and_original_in_each_transaction)
{
    // Three transactions of one block write the same storage slot. The second and the third
    // find it cold again, and with the value the transaction before left as its original
    // value. The gas each uses is what go-qrl's t8n reports for this block
    // (cyyber/go-qrl 1f5248f): the price of SSTORE depends on both.
    State state;
    state.insert(block_sender_a, {.balance = 1'000'000'000'000});
    state.insert(block_sender_b, {.balance = 1'000'000'000'000});
    // sstore(calldataload(0), calldataload(64))
    state.insert(block_contract, {.nonce = 1, .code = "6040355f355500"_hex});
    const BlockInfo block{.gas_limit = 0x1000000, .coinbase = "Qc0ffee"_address, .base_fee = 0x500};

    bytes64 key;  // The slot 2**256 + 5.
    key.bytes[31] = 0x01;
    key.bytes[63] = 0x05;
    const auto store = [&key](const address& sender, uint64_t nonce, const bytes64& value) {
        return Transaction{
            .data = bytes{bytes_view{key}} + bytes{bytes_view{value}},
            .gas_limit = 0x30000,
            .max_gas_price = 0x600,
            .max_priority_gas_price = 0,
            .sender = sender,
            .to = block_contract,
            .nonce = nonce,
        };
    };
    const auto slot = [&] { return state.get(block_contract).storage.at(key); };

    // 0 -> 0x11 on a cold slot: 2100 + 20000.
    EXPECT_EQ(apply(state, block, store(block_sender_a, 0, 0x11_bytes64)).gas_used, 43659);
    EXPECT_EQ(slot().current, 0x11_bytes64);
    EXPECT_EQ(slot().original, 0x11_bytes64);
    EXPECT_EQ(slot().access_status, QRVMC_ACCESS_COLD);
    EXPECT_EQ(state.get(block_contract).access_status, QRVMC_ACCESS_COLD);
    EXPECT_EQ(state.get(block_sender_a).access_status, QRVMC_ACCESS_COLD);

    // 0x11 -> 0x22 on a cold slot whose original value is 0x11: 2100 + 2900. A slot left
    // warm would cost 2100 less, and one with the original value 0 would cost 100.
    EXPECT_EQ(apply(state, block, store(block_sender_a, 1, 0x22_bytes64)).gas_used, 26559);
    EXPECT_EQ(slot().current, 0x22_bytes64);
    EXPECT_EQ(slot().original, 0x22_bytes64);
    EXPECT_EQ(slot().access_status, QRVMC_ACCESS_COLD);

    // 0x22 -> 0 on a cold slot whose original value is 0x22: 2100 + 2900, and 4800 back.
    EXPECT_EQ(apply(state, block, store(block_sender_b, 0, 0x00_bytes64)).gas_used, 21747);
    EXPECT_EQ(slot().current, 0x00_bytes64);
    EXPECT_EQ(slot().original, 0x00_bytes64);
}

TEST(state_block, account_is_cold_in_each_transaction)
{
    // Two transactions of one block read the balance of the same account. The access is
    // cold in both, 2600 gas, and the gas each uses is what go-qrl's t8n reports.
    State state;
    state.insert(block_sender_a, {.balance = 1'000'000'000'000});
    state.insert(block_contract, {.code = "61beef315000"_hex});  // pop(balance(0xbeef))
    BlockInfo block{.gas_limit = 0x1000000, .coinbase = "Qc0ffee"_address, .base_fee = 0x500};

    const auto read = [](uint64_t nonce) {
        return Transaction{
            .gas_limit = 0x10000,
            .max_gas_price = 0x600,
            .max_priority_gas_price = 0,
            .sender = block_sender_a,
            .to = block_contract,
            .nonce = nonce,
        };
    };
    EXPECT_EQ(apply(state, block, read(0)).gas_used, 23605);
    for (const auto& [addr, acc] : state.get_accounts())
        EXPECT_EQ(acc.access_status, QRVMC_ACCESS_COLD) << addr;
    EXPECT_EQ(apply(state, block, read(1)).gas_used, 23605);

    // The account whose balance was read was touched and is empty: the block leaves none.
    EXPECT_NE(state.find("Qbeef"_address), nullptr);
    qrvmone::state::finalize(state, QRVMC_ZOND, block.withdrawals);
    EXPECT_EQ(state.find("Qbeef"_address), nullptr);
    EXPECT_EQ(state.get(block_sender_a).nonce, 2);
}

TEST(state_block, sender_without_account)
{
    // A transaction from an address without an account is rejected for the balance, as in
    // go-qrl, and leaves the state as it was.
    State state;
    state.insert(block_contract, {.code = "00"_hex});
    const BlockInfo block{.gas_limit = 0x1000000, .coinbase = "Qc0ffee"_address, .base_fee = 0x500};
    Transaction tx{
        .gas_limit = 0x10000,
        .max_gas_price = 0x600,
        .max_priority_gas_price = 0,
        .sender = block_sender_a,
        .to = block_contract,
    };
    static qrvmc::VM vm{qrvmc_create_qrvmone()};

    const auto res = qrvmone::state::transition(state, block, tx, QRVMC_ZOND, vm);
    ASSERT_TRUE(holds_alternative<std::error_code>(res));
    EXPECT_EQ(get<std::error_code>(res), make_error_code(INSUFFICIENT_FUNDS));
    EXPECT_EQ(state.get_accounts().size(), 1);
    EXPECT_EQ(state.find(block_sender_a), nullptr);

    // A transaction that costs nothing is not: the sender has an account after it, for
    // its nonce.
    const BlockInfo free_block{.gas_limit = 0x1000000, .coinbase = "Qc0ffee"_address};
    tx.max_gas_price = 0;
    EXPECT_EQ(apply(state, free_block, tx).status, QRVMC_SUCCESS);
    ASSERT_NE(state.find(block_sender_a), nullptr);
    EXPECT_EQ(state.get(block_sender_a).nonce, 1);
    EXPECT_EQ(state.get(block_sender_a).balance, 0);
}

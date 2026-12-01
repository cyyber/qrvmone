// qrvmone: Fast Quantum Resistant Virtual Machine implementation
// Copyright 2022 The evmone Authors.
// SPDX-License-Identifier: Apache-2.0

#pragma once

#include "account.hpp"
#include "bloom_filter.hpp"
#include "hash_utils.hpp"
#include <array>
#include <cassert>
#include <optional>
#include <unordered_map>
#include <variant>
#include <vector>

namespace qrvmone::state
{
class State
{
    std::unordered_map<address, Account> m_accounts;

public:
    /// Inserts the new account at the address.
    /// There must not exist any account under this address before.
    Account& insert(const address& addr, Account account = {})
    {
        const auto r = m_accounts.insert({addr, std::move(account)});
        assert(r.second);
        return r.first->second;
    }

    /// Returns the pointer to the account at the address if the account exists. Null otherwise.
    Account* find(const address& addr) noexcept
    {
        const auto it = m_accounts.find(addr);
        if (it != m_accounts.end())
            return &it->second;
        return nullptr;
    }

    /// Gets the account at the address (the account must exist).
    Account& get(const address& addr) noexcept
    {
        auto acc = find(addr);
        assert(acc != nullptr);
        return *acc;
    }

    /// Gets an existing account or inserts new account.
    Account& get_or_insert(const address& addr, Account account = {})
    {
        if (const auto acc = find(addr); acc != nullptr)
            return *acc;
        return insert(addr, std::move(account));
    }

    /// Touches (as in EIP-161) an existing account or inserts new erasable account.
    Account& touch(const address& addr)
    {
        auto& acc = get_or_insert(addr);
        acc.erasable = true;
        return acc;
    }

    [[nodiscard]] auto& get_accounts() noexcept { return m_accounts; }

    [[nodiscard]] const auto& get_accounts() const noexcept { return m_accounts; }
};

struct Withdrawal
{
    address recipient;
    uint64_t amount_in_gplanck = 0;  ///< The amount is denominated in gplanck.
    uint64_t index = 0;              ///< The identifier the consensus layer issued.
    uint64_t validator_index = 0;    ///< The validator the withdrawal is of.

    /// Returns withdrawal amount in planck.
    [[nodiscard]] intx::uint256 get_amount() const noexcept
    {
        return intx::uint256{amount_in_gplanck} * 1'000'000'000;
    }
};

struct BlockInfo
{
    int64_t number = 0;
    int64_t timestamp = 0;
    int64_t gas_limit = 0;
    address coinbase;
    bytes64 prev_randao;
    uint64_t base_fee = 0;
    std::vector<Withdrawal> withdrawals;

    /// The hashes of earlier blocks, by block number, which BLOCKHASH pushes: the
    /// "blockHashes" of a t8n environment. A block hash is the Keccak-512 hash of a block
    /// header, as in go-qrl, and fills the 64 bytes.
    std::unordered_map<int64_t, bytes64> known_block_hashes;
};

using AccessList = std::vector<std::pair<address, std::vector<bytes64>>>;

struct Transaction
{
    enum class Kind : uint8_t
    {
        eip1559 = 2  ///< EIP1559 transaction https://eips.ethereum.org/EIPS/eip-1559
    };

    Kind kind = Kind::eip1559;
    bytes data;
    int64_t gas_limit;
    intx::uint256 max_gas_price;
    intx::uint256 max_priority_gas_price;
    address sender;
    std::optional<address> to;
    intx::uint256 value;
    AccessList access_list;
    /// The chain the transaction is for. It is in the hash of the transaction, and CHAINID
    /// pushes it. Zero stands for no chain id, for which CHAINID pushes 1.
    uint64_t chain_id = 0;
    uint64_t nonce = 0;
    /// Signature scheme descriptor, always 3 bytes (go-qrl DynamicFeeTx.Descriptor).
    std::array<uint8_t, 3> descriptor{};
    /// Scheme parameters (go-qrl DynamicFeeTx.ExtraParams).
    bytes extra_params;
    bytes public_key;
    bytes signature;
};

struct Log
{
    address addr;
    bytes data;
    std::vector<hash256> topics;
};

struct TransactionReceipt
{
    Transaction::Kind kind = Transaction::Kind::eip1559;
    qrvmc_status_code status = QRVMC_INTERNAL_ERROR;
    int64_t gas_used = 0;
    std::vector<Log> logs;
    BloomFilter logs_bloom_filter;

    /// The gas used in the block up to and including this transaction. A receipt commits
    /// to it and not to gas_used, so the receipts root needs it. transition() executes one
    /// transaction and leaves it zero: the caller that runs a block sets it.
    int64_t cumulative_gas_used = 0;

    /// The number of the first block the transaction asked the hash of, with BLOCKHASH,
    /// that BlockInfo::known_block_hashes has no hash of. The transaction got the made-up
    /// hash of go-qrl's state tests for it. It is not part of the receipt: go-qrl's t8n
    /// fails on such a transaction, and the caller that runs a block may do the same.
    std::optional<int64_t> missing_block_hash;
};

/// Finalize state after applying a "block" of transactions.
///
/// Applies withdrawals and then deletes empty touched accounts.
void finalize(State& state, qrvmc_revision rev, std::span<Withdrawal> withdrawals);

[[nodiscard]] std::variant<TransactionReceipt, std::error_code> transition(
    State& state, const BlockInfo& block, const Transaction& tx, qrvmc_revision rev, qrvmc::VM& vm);

/// Defines how to RLP-encode a Transaction.
[[nodiscard]] bytes rlp_encode(const Transaction& tx);

/// Defines how to RLP-encode a TransactionReceipt.
[[nodiscard]] bytes rlp_encode(const TransactionReceipt& receipt);

/// Defines how to RLP-encode a Log.
[[nodiscard]] bytes rlp_encode(const Log& log);

/// Defines how to RLP-encode a Withdrawal.
[[nodiscard]] bytes rlp_encode(const Withdrawal& withdrawal);

}  // namespace qrvmone::state

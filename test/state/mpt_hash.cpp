// qrvmone: Fast Quantum Resistant Virtual Machine implementation
// Copyright 2022 The evmone Authors.
// SPDX-License-Identifier: Apache-2.0

#include "mpt_hash.hpp"
#include "account.hpp"
#include "mpt.hpp"
#include "rlp.hpp"
#include "state.hpp"

namespace qrvmone::state
{
namespace
{
/// Computes the storage trie root of one account.
bytes64 mpt_hash(const std::unordered_map<bytes64, StorageValue>& storage)
{
    // go-qrl keys the storage trie by the Keccak-512 hash of the whole 64-byte storage key
    // (core/state/state_object.go passes key[:] of a common.Hash512 to
    // StateTrie.UpdateStorage, whose hashKey gives a 64-byte path). The value is the RLP
    // of the value without its leading zero bytes.
    MPT trie;
    for (const auto& [key, value] : storage)
    {
        if (!is_zero(value.current))  // Skip "deleted" values.
            trie.insert(keccak512(key), rlp::encode(rlp::trim(value.current)));
    }
    return trie.hash();
}
}  // namespace

/// Computes the state trie root of the given accounts.
bytes64 mpt_hash(const std::unordered_map<address, Account>& accounts)
{
    MPT trie;
    for (const auto& [addr, acc] : accounts)
    {
        // go-qrl keys the account trie by the Keccak-512 hash of the 64-byte address
        // (trie/secure_trie.go hashKey). The account is go-qrl's types.StateAccount:
        // nonce, balance, the 64-byte storage root and the 64-byte Keccak-512 code hash.
        const auto storage_root = mpt_hash(acc.storage);
        const auto code_hash = keccak512(acc.code);
        trie.insert(keccak512(addr),
            rlp::encode_tuple(acc.nonce, acc.balance, storage_root, code_hash));
    }
    return trie.hash();
}

/// Computes the transactions trie root: keys are the RLP of the index, values the
/// typed transaction RLP.
bytes64 mpt_hash(std::span<const Transaction> transactions)
{
    MPT trie;
    for (size_t i = 0; i < transactions.size(); ++i)
        trie.insert(rlp::encode(i), rlp::encode(transactions[i]));
    return trie.hash();
}

/// Computes the receipts trie root: keys are the RLP of the index, values the typed
/// receipt RLP.
bytes64 mpt_hash(std::span<const TransactionReceipt> receipts)
{
    MPT trie;
    for (size_t i = 0; i < receipts.size(); ++i)
        trie.insert(rlp::encode(i), rlp::encode(receipts[i]));

    return trie.hash();
}

/// Computes the withdrawals trie root: keys are the RLP of the position in the list,
/// values the withdrawal RLP.
bytes64 mpt_hash(std::span<const Withdrawal> withdrawals)
{
    MPT trie;
    for (size_t i = 0; i < withdrawals.size(); ++i)
        trie.insert(rlp::encode(i), rlp::encode(withdrawals[i]));

    return trie.hash();
}

}  // namespace qrvmone::state

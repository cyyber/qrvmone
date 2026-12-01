// qrvmone: Fast Quantum Resistant Virtual Machine implementation
// Copyright 2022 The evmone Authors.
// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "hash_utils.hpp"
#include <span>
#include <unordered_map>

namespace qrvmone::state
{
struct Account;
struct Transaction;
struct TransactionReceipt;
struct Withdrawal;

// The roots are those of go-qrl: Keccak-512 hashes of tries with Keccak-512 node hashes.

/// Computes Merkle Patricia Trie root hash for the given collection of state accounts.
bytes64 mpt_hash(const std::unordered_map<address, Account>& accounts);

/// Computes Merkle Patricia Trie root hash for the given collection of transactions.
bytes64 mpt_hash(std::span<const Transaction> transactions);

/// Computes Merkle Patricia Trie root hash for the given collection of transactions receipts.
/// It takes the cumulative gas used of each receipt, which the caller sets.
bytes64 mpt_hash(std::span<const TransactionReceipt> receipts);

/// Computes Merkle Patricia Trie root hash for the given collection of withdrawals.
bytes64 mpt_hash(std::span<const Withdrawal> withdrawals);

}  // namespace qrvmone::state

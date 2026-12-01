// qrvmone: Fast Quantum Resistant Virtual Machine implementation
// Copyright 2022 The evmone Authors.
// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "hash_utils.hpp"
#include <memory>

namespace qrvmone::state
{
/// The root hash of an empty trie: the Keccak-512 hash of the RLP of an empty string,
/// go-qrl's types.EmptyRootHash.
constexpr auto emptyMPTHash =
    0xa088c353acbb4ba1d73c451acd04ce0c09dc20b5991305555c66d143aa763dc629084179101f69d2fef68731dd99c81a8357595303d53eace341a141df4cb52e_bytes64;

/// Insert-only Merkle Patricia Trie implementation for getting the root hash
/// out of (key, value) pairs.
///
/// It is the trie of go-qrl's 512-bit state format: a node is referred to by the
/// Keccak-512 hash of its RLP encoding, and a node whose encoding is shorter than those
/// 64 bytes is embedded in its parent instead.
class MPT
{
    std::unique_ptr<class MPTNode> m_root;

public:
    MPT() noexcept;
    ~MPT() noexcept;

    void insert(bytes_view key, bytes&& value);

    /// The Keccak-512 root hash of the trie.
    [[nodiscard]] bytes64 hash() const;
};

}  // namespace qrvmone::state

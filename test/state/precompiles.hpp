// qrvmone: Fast Quantum Resistant Virtual Machine implementation
// Copyright 2022 The evmone Authors.
// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "../utils/stdx/utility.hpp"
#include <qrvmc/qrvmc.hpp>
#include <optional>

namespace qrvmone::state
{
/// The total number of known precompiles ids, including 0.
inline constexpr std::size_t NumPrecompiles = 9;

/// The precompiles of go-qrl (vm.PrecompiledContractsZond), by the last byte of their address.
enum class PrecompileId : uint8_t
{
    depositroot = 0x01,
    sha256 = 0x02,
    mldsa87_verify = 0x03,
    identity = 0x04,
    expmod = 0x05,
    shake256 = 0x06,
    xmss_verify = 0x07,
    sha512 = 0x08,
};

struct ExecutionResult
{
    qrvmc_status_code status_code;
    size_t output_size;
};

std::optional<qrvmc::Result> call_precompile(qrvmc_revision rev, const qrvmc_message& msg) noexcept;
}  // namespace qrvmone::state

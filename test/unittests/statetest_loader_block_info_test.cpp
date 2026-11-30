// qrvmone: Fast Quantum Resistant Virtual Machine implementation
// Copyright 2023 The evmone Authors.
// SPDX-License-Identifier: Apache-2.0

#include <gtest/gtest.h>
#include <test/statetest/statetest.hpp>

using namespace qrvmone;

TEST(statetest_loader, block_info)
{
    constexpr std::string_view input = R"({
            "currentCoinbase": "Q00000000000000000000000000000000000000000000000000000000000000000000000000000000000000001111111111111111111111111111111111111111",
            "currentGasLimit": "0x0",
            "currentNumber": "0",
            "currentTimestamp": "0",
            "currentBaseFee": "7",
            "currentRandom": "0x00",
            "withdrawals": []
        })";

    const auto bi = test::from_json<state::BlockInfo>(json::json::parse(input));
    EXPECT_EQ(bi.coinbase, "Q000000000000000000000000000000000000000000000000000000001111111111111111111111111111111111111111"_address);
    EXPECT_EQ(bi.prev_randao, 0x00_bytes64);
    EXPECT_EQ(bi.gas_limit, 0x0);
    EXPECT_EQ(bi.base_fee, 7);
    EXPECT_EQ(bi.timestamp, 0);
    EXPECT_EQ(bi.number, 0);
    EXPECT_EQ(bi.withdrawals.size(), 0);
    EXPECT_TRUE(bi.known_block_hashes.empty());
}

TEST(statetest_loader, block_info_hex)
{
    constexpr std::string_view input = R"({
        "currentCoinbase": "Q00000000000000000000000000000000000000000000000000000000000000000000000000000000000000002adc25665018aa1fe0e6bc666dac8fc2697ff9ba",
        "currentGasLimit": "0x16345785D8A0000",
        "currentNumber": "1",
        "currentTimestamp": "0x3E8",
        "currentRandom": "0x00",
        "parentBaseFee": "7",
        "parentGasUsed": "0",
        "parentGasLimit": "0x16345785D8A0000",
        "parentTimstamp": "0",
        "blockHashes": {
            "0": "0x1337000000000000000000000000000000000000000000000000000000000000c305d826e3784046a7e9d31128ef98d3e96133fe454c16ef630574d967dfdb1a",
            "0x10": "0X0000000000000000000000000000000000000000000000000000000000000000dac58aa524e50956d0c0bae7f3f8bb9d35381365d07804dd5b48a5a297c06af4"
        },
        "withdrawals": []
    })";

    const auto bi = test::from_json<state::BlockInfo>(json::json::parse(input));
    EXPECT_EQ(bi.coinbase, "Q000000000000000000000000000000000000000000000000000000002adc25665018aa1fe0e6bc666dac8fc2697ff9ba"_address);
    EXPECT_EQ(bi.prev_randao, 0x00_bytes64);
    EXPECT_EQ(bi.gas_limit, 100000000000000000);
    EXPECT_EQ(bi.base_fee, 7);
    EXPECT_EQ(bi.timestamp, 1000);
    EXPECT_EQ(bi.number, 1);
    // A block hash is 64 bytes, all of them kept; the block number is decimal or 0x hex.
    ASSERT_EQ(bi.known_block_hashes.size(), 2);
    EXPECT_EQ(bi.known_block_hashes.at(0),
        0x1337000000000000000000000000000000000000000000000000000000000000c305d826e3784046a7e9d31128ef98d3e96133fe454c16ef630574d967dfdb1a_bytes64);
    EXPECT_EQ(bi.known_block_hashes.at(16),
        0xdac58aa524e50956d0c0bae7f3f8bb9d35381365d07804dd5b48a5a297c06af4_bytes64);
}

TEST(statetest_loader, block_info_dec)
{
    constexpr std::string_view input = R"({
        "currentCoinbase": "Q00000000000000000000000000000000000000000000000000000000000000000000000000000000000000002adc25665018aa1fe0e6bc666dac8fc2697ff9ba",
        "currentGasLimit": "100000000000000000",
        "currentNumber": "1",
        "currentTimestamp": "1000",
        "currentRandom": "0x00",
        "parentBaseFee": "7",
        "parentGasUsed": "0",
        "parentGasLimit": "100000000000000000",
        "parentTimstamp": "0",
        "blockHashes": {
            "0": "0x1337000000000000000000000000000000000000000000000000000000000000c305d826e3784046a7e9d31128ef98d3e96133fe454c16ef630574d967dfdb1a"
        },
        "withdrawals": []
    })";

    const auto bi = test::from_json<state::BlockInfo>(json::json::parse(input));
    EXPECT_EQ(bi.coinbase, "Q000000000000000000000000000000000000000000000000000000002adc25665018aa1fe0e6bc666dac8fc2697ff9ba"_address);
    EXPECT_EQ(bi.prev_randao, 0x00_bytes64);
    EXPECT_EQ(bi.gas_limit, 100000000000000000);
    EXPECT_EQ(bi.base_fee, 7);
    EXPECT_EQ(bi.timestamp, 1000);
    EXPECT_EQ(bi.number, 1);
    ASSERT_EQ(bi.known_block_hashes.size(), 1);
    EXPECT_EQ(bi.known_block_hashes.at(0),
        0x1337000000000000000000000000000000000000000000000000000000000000c305d826e3784046a7e9d31128ef98d3e96133fe454c16ef630574d967dfdb1a_bytes64);
}

TEST(statetest_loader, block_info_block_hash_width)
{
    // go-qrl reads a block hash as a common.Hash512: 0x and exactly 128 hex characters. The
    // 32-byte hash of before its Keccak-512 block hashes is an error, not a hash to left-pad.
    const auto from_env = [](const std::string& hash) {
        auto j = json::json::parse(R"({
            "currentCoinbase": "Q00000000000000000000000000000000000000000000000000000000000000000000000000000000000000001111111111111111111111111111111111111111",
            "currentGasLimit": "0x0",
            "currentNumber": "2",
            "currentTimestamp": "0",
            "currentBaseFee": "7"
        })");
        j["blockHashes"]["1"] = hash;
        return test::from_json<state::BlockInfo>(j);
    };

    const std::string hash32 = "c305d826e3784046a7e9d31128ef98d3e96133fe454c16ef630574d967dfdb1a";
    EXPECT_EQ(from_env("0x" + hash32 + hash32).known_block_hashes.at(1),
        0xc305d826e3784046a7e9d31128ef98d3e96133fe454c16ef630574d967dfdb1ac305d826e3784046a7e9d31128ef98d3e96133fe454c16ef630574d967dfdb1a_bytes64);

    EXPECT_THROW(from_env("0x" + hash32), std::invalid_argument);
    EXPECT_THROW(from_env(hash32 + hash32), std::invalid_argument);
    EXPECT_THROW(from_env("0x" + hash32 + hash32 + "00"), std::invalid_argument);
    EXPECT_THROW(from_env("0x" + hash32 + hash32.substr(2) + "zz"), std::invalid_argument);
    EXPECT_THROW(from_env("0x0"), std::invalid_argument);
    EXPECT_THROW(from_env(""), std::invalid_argument);
}

TEST(statetest_loader, block_info_0_random)
{
    constexpr std::string_view input = R"({
            "currentCoinbase": "Q00000000000000000000000000000000000000000000000000000000000000000000000000000000000000001111111111111111111111111111111111111111",
            "currentGasLimit": "0x0",
            "currentNumber": "0",
            "currentTimestamp": "0",
            "currentBaseFee": "7",
            "currentRandom": "0",
            "withdrawals": []
        })";

    const auto bi = test::from_json<state::BlockInfo>(json::json::parse(input));
    EXPECT_EQ(bi.coinbase, "Q000000000000000000000000000000000000000000000000000000001111111111111111111111111111111111111111"_address);
    EXPECT_EQ(bi.prev_randao, 0x00_bytes64);
    EXPECT_EQ(bi.gas_limit, 0x0);
    EXPECT_EQ(bi.base_fee, 7);
    EXPECT_EQ(bi.timestamp, 0);
    EXPECT_EQ(bi.number, 0);
}

TEST(statetest_loader, block_info_withdrawals)
{
    constexpr std::string_view input = R"({
            "currentCoinbase": "Q00000000000000000000000000000000000000000000000000000000000000000000000000000000000000001111111111111111111111111111111111111111",
            "currentGasLimit": "0x0",
            "currentNumber": "0",
            "currentTimestamp": "0",
            "currentBaseFee": "7",
            "currentRandom": "0x00",
            "withdrawals": [
                {
                    "index": "0x0",
                    "validatorIndex": "0x0",
                    "address": "Q00000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000100",
                    "amount": "0x800000000"
                },
                {
                    "index": "0x1",
                    "validatorIndex": "0x1",
                    "address": "Q00000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000200",
                    "amount": "0xffffffffffffffff"
                }
            ]
        })";

    const auto bi = test::from_json<state::BlockInfo>(json::json::parse(input));
    EXPECT_EQ(bi.coinbase, "Q000000000000000000000000000000000000000000000000000000001111111111111111111111111111111111111111"_address);
    EXPECT_EQ(bi.prev_randao, 0x00_bytes64);
    EXPECT_EQ(bi.gas_limit, 0x0);
    EXPECT_EQ(bi.base_fee, 7);
    EXPECT_EQ(bi.timestamp, 0);
    EXPECT_EQ(bi.number, 0);
    EXPECT_EQ(bi.withdrawals.size(), 2);
    EXPECT_EQ(bi.withdrawals[0].recipient, "Q000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000100"_address);
    EXPECT_EQ(bi.withdrawals[0].get_amount(), intx::uint256{0x800000000} * 1'000'000'000);
    EXPECT_EQ(bi.withdrawals[1].recipient, "Q000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000200"_address);
    EXPECT_EQ(bi.withdrawals[1].get_amount(), intx::uint256{0xffffffffffffffff} * 1'000'000'000);
}

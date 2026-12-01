// qrvmone: Fast Quantum Resistant Virtual Machine implementation
// Copyright 2023 The evmone Authors.
// SPDX-License-Identifier: Apache-2.0

#include <gtest/gtest.h>
#include <test/statetest/statetest.hpp>
#include <limits>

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
                    "index": "0x42",
                    "validatorIndex": "18446744073709551615",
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
    // The index and the validator index are in the withdrawals root.
    EXPECT_EQ(bi.withdrawals[0].index, 0);
    EXPECT_EQ(bi.withdrawals[0].validator_index, 0);
    EXPECT_EQ(bi.withdrawals[1].index, 0x42);
    EXPECT_EQ(bi.withdrawals[1].validator_index, std::numeric_limits<uint64_t>::max());
}

TEST(statetest_loader, block_info_withdrawal_fields_required)
{
    // As in go-qrl's types.Withdrawal, a withdrawal has all of its four fields.
    for (const auto* const missing : {"index", "validatorIndex", "address", "amount"})
    {
        auto j = json::json::parse(R"({
            "currentCoinbase": "Q00000000000000000000000000000000000000000000000000000000000000000000000000000000000000001111111111111111111111111111111111111111",
            "currentGasLimit": "0x0",
            "currentNumber": "0",
            "currentTimestamp": "0",
            "currentBaseFee": "7",
            "withdrawals": [{
                "index": "0x0",
                "validatorIndex": "0x0",
                "address": "Q00000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000100",
                "amount": "0x1"
            }]
        })");
        EXPECT_EQ(test::from_json<state::BlockInfo>(j).withdrawals.size(), 1);
        j["withdrawals"][0].erase(missing);
        EXPECT_THROW(test::from_json<state::BlockInfo>(j), json::json::out_of_range) << missing;
    }
}

TEST(statetest_loader, block_info_base_fee_from_parent)
{
    // The base fee of the block comes from the parent block when the environment has no
    // "currentBaseFee". As in go-qrl's t8n the gas used and the gas limit of the parent are
    // zero when they are not given. The expected base fees are the ones go-qrl's t8n reports
    // as "currentBaseFee" for the same environments (cyyber/go-qrl 1f5248f).
    const auto base_fee = [](const json::json& parent) {
        auto j = json::json::parse(R"({
            "currentCoinbase": "Q00000000000000000000000000000000000000000000000000000000000000000000000000000000000000001111111111111111111111111111111111111111",
            "currentGasLimit": "0x100000",
            "currentNumber": "7",
            "currentTimestamp": "1000"
        })");
        j.update(parent);
        return test::from_json<state::BlockInfo>(j).base_fee;
    };

    // The parent base fee alone, as in go-qrl's cmd/qrvm/testdata/3: the base fee stays.
    EXPECT_EQ(base_fee({{"parentBaseFee", "0x500"}}), 0x500);
    // No gas used: under the target of a parent with a gas limit, and equal to the target
    // of one without.
    EXPECT_EQ(base_fee({{"parentBaseFee", "7"}, {"parentGasLimit", "20000000"}}), 7);
    EXPECT_EQ(
        base_fee({{"parentBaseFee", "7"}, {"parentGasUsed", "0"}, {"parentGasLimit", "1"}}), 7);
    // At, over and under the target, half of the gas limit.
    EXPECT_EQ(base_fee({{"parentBaseFee", "1000"}, {"parentGasUsed", "10000000"},
                  {"parentGasLimit", "20000000"}}),
        1000);
    EXPECT_EQ(base_fee({{"parentBaseFee", "1000"}, {"parentGasUsed", "15000000"},
                  {"parentGasLimit", "20000000"}}),
        0x426);
    EXPECT_EQ(base_fee({{"parentBaseFee", "1000"}, {"parentGasUsed", "5000000"},
                  {"parentGasLimit", "20000000"}}),
        0x3aa);
    EXPECT_EQ(
        base_fee({{"parentBaseFee", "7"}, {"parentGasUsed", "1"}, {"parentGasLimit", "2"}}), 7);

    // Gas used over a target of zero has no base fee. go-qrl's t8n refuses these
    // environments too, as an error of the configuration.
    EXPECT_THROW(base_fee({{"parentBaseFee", "7"}, {"parentGasUsed", "1"}}), std::invalid_argument);
    EXPECT_THROW(
        base_fee({{"parentBaseFee", "7"}, {"parentGasUsed", "1"}, {"parentGasLimit", "1"}}),
        std::invalid_argument);

    // The base fee of the environment has precedence over the one of the parent.
    EXPECT_EQ(
        base_fee({{"currentBaseFee", "9"}, {"parentBaseFee", "7"}, {"parentGasUsed", "1"}}), 9);
}

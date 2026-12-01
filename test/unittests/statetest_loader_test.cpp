// qrvmone: Fast Quantum Resistant Virtual Machine implementation
// Copyright 2023 The evmone Authors.
// SPDX-License-Identifier: Apache-2.0

#include <gmock/gmock.h>
#include <test/statetest/statetest.hpp>
#include <test/utils/utils.hpp>

using namespace qrvmone;
using namespace qrvmone::test;
using namespace testing;

TEST(json_loader, uint64_t)
{
    using json::basic_json;

    EXPECT_EQ(from_json<uint64_t>(basic_json("0x00000005")), 5);
    EXPECT_EQ(from_json<uint64_t>(basic_json("5")), 5);
    EXPECT_EQ(from_json<uint64_t>(basic_json(7)), 7);

    EXPECT_EQ(from_json<uint64_t>(basic_json("0xffffffffffffffff")),
        std::numeric_limits<uint64_t>::max());
    EXPECT_EQ(from_json<uint64_t>(basic_json("18446744073709551615")),
        std::numeric_limits<uint64_t>::max());
    EXPECT_THROW(from_json<uint64_t>(basic_json("0x10000000000000000")), std::out_of_range);
    EXPECT_THROW(from_json<uint64_t>(basic_json("18446744073709551616")), std::out_of_range);
    EXPECT_EQ(from_json<uint64_t>(basic_json(std::numeric_limits<uint64_t>::max())),
        std::numeric_limits<uint64_t>::max());

    // Octal is also supported.
    EXPECT_EQ(from_json<uint64_t>(basic_json("0777")), 0777);

    EXPECT_THROW(from_json<uint64_t>(basic_json("0x000000000000000k")), std::invalid_argument);
    EXPECT_THROW(from_json<uint64_t>(basic_json("k")), std::invalid_argument);
    EXPECT_THROW(from_json<uint64_t>(basic_json("")), std::invalid_argument);
}

TEST(json_loader, int64_t)
{
    using json::basic_json;

    EXPECT_EQ(from_json<int64_t>(basic_json("0x00000005")), 5);
    EXPECT_EQ(from_json<int64_t>(basic_json("-0x5")), -5);
    EXPECT_EQ(from_json<int64_t>(basic_json("-5")), -5);

    EXPECT_EQ(from_json<int64_t>(basic_json(-7)), -7);
    EXPECT_EQ(from_json<int64_t>(basic_json(0xffffffffffffffff)), -1);

    EXPECT_EQ(
        from_json<int64_t>(basic_json("0x7fffffffffffffff")), std::numeric_limits<int64_t>::max());
    EXPECT_EQ(
        from_json<int64_t>(basic_json("9223372036854775807")), std::numeric_limits<int64_t>::max());
    EXPECT_EQ(from_json<int64_t>(basic_json("-9223372036854775808")),
        std::numeric_limits<int64_t>::min());
    EXPECT_THROW(from_json<int64_t>(basic_json("0xffffffffffffffff")), std::out_of_range);
    EXPECT_THROW(from_json<int64_t>(basic_json("9223372036854775808")), std::out_of_range);
    EXPECT_THROW(from_json<int64_t>(basic_json("-9223372036854775809")), std::out_of_range);

    // Octal is also supported.
    EXPECT_EQ(from_json<int64_t>(basic_json("0777")), 0777);

    EXPECT_THROW(from_json<int64_t>(basic_json("0x000000000000000k")), std::invalid_argument);
    EXPECT_THROW(from_json<int64_t>(basic_json("k")), std::invalid_argument);
    EXPECT_THROW(from_json<int64_t>(basic_json("")), std::invalid_argument);
}

TEST(statetest_loader, load_empty_test)
{
    std::istringstream s{"{}"};
    EXPECT_THROW(load_state_test(s), std::invalid_argument);
}

TEST(statetest_loader, load_minimal_test)
{
    std::istringstream s{R"({
        "test": {
            "_info": {},
            "pre": {},
            "transaction": {
                "sender": "Q00000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000",
                "to": "",
                "data": null,
                "gasLimit": "0",
                "value": null,
                "maxFeePerGas": "",
                "maxPriorityFeePerGas": ""
            },
            "post": {},
            "env": {
                "currentNumber": "0",
                "currentTimestamp": "0",
                "currentGasLimit": "0",
                "currentCoinbase": "Q00000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000",
                "currentRandom": ""
            }
        }
    })"};
    const StateTransitionTest st = load_state_test(s);
    // TODO: should add some comparison operator to State, BlockInfo, AccessList
    EXPECT_EQ(st.pre_state.get_accounts().size(), 0);
    EXPECT_EQ(st.block.number, 0);
    EXPECT_EQ(st.block.timestamp, 0);
    EXPECT_EQ(st.block.gas_limit, 0);
    EXPECT_EQ(st.block.coinbase, address{});
    EXPECT_EQ(st.block.prev_randao, bytes64{});
    EXPECT_EQ(st.block.base_fee, 0);
    EXPECT_EQ(st.multi_tx.kind, test::TestMultiTransaction::Kind::eip1559);
    EXPECT_EQ(st.multi_tx.data, bytes{});
    EXPECT_EQ(st.multi_tx.gas_limit, 0);
    EXPECT_EQ(st.multi_tx.max_gas_price, 0);
    EXPECT_EQ(st.multi_tx.max_priority_gas_price, 0);
    EXPECT_EQ(st.multi_tx.sender, address{});
    EXPECT_EQ(st.multi_tx.to, std::nullopt);
    EXPECT_EQ(st.multi_tx.value, 0);
    EXPECT_EQ(st.multi_tx.access_list.size(), 0);
    EXPECT_EQ(st.multi_tx.chain_id, 0);
    EXPECT_EQ(st.multi_tx.nonce, 0);
    EXPECT_EQ(st.multi_tx.public_key, bytes{});
    EXPECT_EQ(st.multi_tx.signature, bytes{});
    EXPECT_EQ(st.multi_tx.access_lists.size(), 0);
    EXPECT_EQ(st.multi_tx.inputs.size(), 0);
    EXPECT_EQ(st.multi_tx.gas_limits.size(), 1);
    EXPECT_EQ(st.multi_tx.gas_limits[0], 0);
    EXPECT_EQ(st.multi_tx.values.size(), 0);
    EXPECT_EQ(st.cases.size(), 0);
    EXPECT_EQ(st.input_labels.size(), 0);
}


TEST(statetest_loader, state_test_has_no_block_hashes)
{
    // "blockHashes" is of the environment of t8n. go-qrl's state tests do not read it and
    // give every block a made-up hash, so a state test is loaded without them, whatever
    // they are: a hash t8n takes, or one it refuses.
    const auto env = [](std::string_view hash) {
        return std::string{R"({
            "currentNumber": "2",
            "currentTimestamp": "0",
            "currentGasLimit": "0",
            "currentCoinbase": "Q00000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000",
            "currentRandom": "",
            "blockHashes": {"1": ")"} +
               std::string{hash} + R"("}
        })";
    };
    const auto state_test = [](const std::string& j_env) {
        std::istringstream s{std::string{R"({
            "test": {
                "_info": {},
                "pre": {},
                "transaction": {
                    "sender": "Q00000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000",
                    "to": "",
                    "data": null,
                    "gasLimit": "0",
                    "value": null,
                    "maxFeePerGas": "",
                    "maxPriorityFeePerGas": ""
                },
                "post": {},
                "env": )"} + j_env + "}}"};
        return load_state_test(s);
    };

    const auto hash = "0x" + std::string(128, '7');
    EXPECT_EQ(
        test::from_json<state::BlockInfo>(json::json::parse(env(hash))).known_block_hashes.size(),
        1);
    const auto st = state_test(env(hash));
    EXPECT_EQ(st.block.number, 2);
    EXPECT_TRUE(st.block.known_block_hashes.empty());

    const auto short_hash = "0x" + std::string(64, '7');
    EXPECT_THROW(test::from_json<state::BlockInfo>(json::json::parse(env(short_hash))),
        std::invalid_argument);
    EXPECT_TRUE(state_test(env(short_hash)).block.known_block_hashes.empty());
}

TEST(statetest_loader, alloc_round_trip)
{
    using namespace qrvmc::literals;
    using namespace intx;

    // An exported allocation must load back unchanged: addresses as "Q" + 128 hex
    // characters, nonce and balance as 0x hex, code as 0x hex, non-zero storage slots.
    state::State original;
    auto& acc1 = original.insert("Q01"_address,
        {.nonce = 7, .balance = 0x0de0b6b3a7640000_u256, .code = qrvmc::bytes{0x60, 0x01, 0x00}});
    acc1.storage[0x01_bytes64] = {.current = 0xfe_bytes64, .original = 0xfe_bytes64};
    acc1.storage[0x02_bytes64] = {.current = {}, .original = 0xfd_bytes64};  // zero: left out
    // A key with its top bit set and a value using all 64 bytes, with non-zero high bytes,
    // must survive unchanged: a storage key is the whole 64-byte word.
    bytes64 wide_key{};
    wide_key.bytes[0] = 0x80;
    wide_key.bytes[63] = 0x0f;
    bytes64 wide_value{};
    wide_value.bytes[0] = 0x01;
    wide_value.bytes[63] = 0xff;
    acc1.storage[wide_key] = {.current = wide_value, .original = wide_value};
    constexpr auto addr2 =
        "Q00000000000000000000000000000000000000000000000000000000cccccccccccccccccccccccccccccccccccccccc"_address;
    original.insert(addr2, {.nonce = 0, .balance = 0, .code = {}});

    const auto j = test::export_state(original);
    ASSERT_EQ(j.size(), 2);
    EXPECT_EQ(j.at(test::hexq(addr2)).at("code"), "0x");  // empty code exports as "0x"
    // Storage keys and values export as 64-byte hex, the form go-qrl writes.
    const auto& j_storage = j.at(test::hexq("Q01"_address)).at("storage");
    EXPECT_EQ(j_storage.size(), 2);
    const auto wide_key_hex = "0x80" + std::string(124, '0') + "0f";
    ASSERT_TRUE(j_storage.contains(wide_key_hex));
    EXPECT_EQ(j_storage.at(wide_key_hex), "0x01" + std::string(124, '0') + "ff");
    EXPECT_EQ(
        j_storage.at("0x" + std::string(126, '0') + "01"), "0x" + std::string(126, '0') + "fe");
    for (const auto& [key, j_acc] : j.items())
    {
        EXPECT_EQ(key.size(), 129);
        EXPECT_EQ(key[0], 'Q');
        EXPECT_TRUE(j_acc.contains("nonce") && j_acc.contains("balance") && j_acc.contains("code"));
    }

    auto loaded = test::from_json<state::State>(j);
    ASSERT_EQ(loaded.get_accounts().size(), 2);

    const auto* l1 = loaded.find("Q01"_address);
    ASSERT_NE(l1, nullptr);
    EXPECT_EQ(l1->nonce, 7);
    EXPECT_EQ(l1->balance, 0x0de0b6b3a7640000_u256);
    EXPECT_EQ(l1->code, (qrvmc::bytes{0x60, 0x01, 0x00}));
    ASSERT_EQ(l1->storage.size(), 2);
    EXPECT_EQ(l1->storage.at(0x01_bytes64).current, 0xfe_bytes64);
    EXPECT_EQ(l1->storage.at(0x01_bytes64).original, 0xfe_bytes64);
    EXPECT_EQ(l1->storage.at(wide_key).current, wide_value);
    EXPECT_EQ(l1->storage.at(wide_key).original, wide_value);

    const auto* l2 = loaded.find(addr2);
    ASSERT_NE(l2, nullptr);
    EXPECT_EQ(l2->nonce, 0);
    EXPECT_EQ(l2->balance, 0);
    EXPECT_TRUE(l2->code.empty());
    EXPECT_TRUE(l2->storage.empty());
}

TEST(statetest_loader, alloc_storage_key_too_long)
{
    // go-qrl's storageJSON takes at most 128 hex characters for a storage key, the 64 bytes
    // of one; a 129th is an error.
    const std::string input = std::string(R"({
        "Q0000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000ac01": {
            "nonce": "0x0", "balance": "0x0", "code": "0x",
            "storage": {")") + "0x1" + std::string(128, '0') + R"(": "0x01"}
        }
    })";
    EXPECT_THAT([&] { test::from_json<state::State>(json::json::parse(input)); },
        ThrowsMessage<std::invalid_argument>(HasSubstr("too many hex characters in storage key")));

    // Exactly 128 hex characters, with or without the 0x prefix, are the 64 bytes of the key.
    // Fewer are left-padded: 66 of them are a slot above 2**256, which is not the slot of
    // their low 64 characters.
    const std::string ok = std::string(R"({
        "Q0000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000ac01": {
            "nonce": "0x0", "balance": "0x0", "code": "0x",
            "storage": {"0x80)") + std::string(124, '0') + R"(fe": "0x01", ")" + std::string(127, '0') + R"(1": "0x02", "0x01)" + std::string(62, '0') + R"(05": "0x03", "0x05": "0x04"}
        }
    })";
    const auto st = test::from_json<state::State>(json::json::parse(ok));
    const auto& storage = st.get_accounts().begin()->second.storage;
    ASSERT_EQ(storage.size(), 4);
    using namespace qrvmc::literals;
    bytes64 top_bit_key;
    top_bit_key.bytes[0] = 0x80;
    top_bit_key.bytes[63] = 0xfe;
    bytes64 key_2_256_plus_5;
    key_2_256_plus_5.bytes[31] = 0x01;
    key_2_256_plus_5.bytes[63] = 0x05;
    EXPECT_EQ(storage.at(top_bit_key).current, 0x01_bytes64);
    EXPECT_EQ(storage.at(0x01_bytes64).current, 0x02_bytes64);
    EXPECT_EQ(storage.at(key_2_256_plus_5).current, 0x03_bytes64);
    EXPECT_EQ(storage.at(0x05_bytes64).current, 0x04_bytes64);
}

TEST(statetest_loader, alloc_account_fields)
{
    // As in go-qrl's GenesisAccount only the balance of an account is required. go-qrl's
    // cmd/qrvm/testdata/1 has accounts without code and without storage.
    using namespace qrvmc::literals;
    const auto st = test::from_json<state::State>(json::json::parse(R"({
        "Q0000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000ac01": {
            "balance": "0x1000000000000000"
        },
        "Q0000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000ac02": {
            "balance": "0x0", "nonce": "0x5"
        },
        "Q0000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000ac03": {
            "balance": "7", "code": "0x6001", "storage": {"0x01": "0x02"}
        }
    })"));
    ASSERT_EQ(st.get_accounts().size(), 3);

    const auto& acc1 = st.get_accounts().at("Qac01"_address);
    EXPECT_EQ(acc1.balance, 0x1000000000000000);
    EXPECT_EQ(acc1.nonce, 0);
    EXPECT_TRUE(acc1.code.empty());
    EXPECT_TRUE(acc1.storage.empty());

    const auto& acc2 = st.get_accounts().at("Qac02"_address);
    EXPECT_EQ(acc2.balance, 0);
    EXPECT_EQ(acc2.nonce, 5);
    EXPECT_TRUE(acc2.code.empty());

    const auto& acc3 = st.get_accounts().at("Qac03"_address);
    EXPECT_EQ(acc3.balance, 7);
    EXPECT_EQ(acc3.nonce, 0);
    EXPECT_EQ(acc3.code, (bytes{0x60, 0x01}));
    EXPECT_EQ(acc3.storage.at(0x01_bytes64).current, 0x02_bytes64);

    EXPECT_THROW(test::from_json<state::State>(json::json::parse(R"({
        "Q0000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000ac01": {
            "nonce": "0x0", "code": "0x"
        }
    })")),
        json::json::out_of_range);
}

TEST(statetest_loader, alloc_storage_key_prefix_and_hex)
{
    // go-qrl's storageJSON trims one lowercase 0x prefix and then hex-decodes an even number
    // of characters; anything else, a second prefix included, is an invalid key rather than
    // a padded one.
    const auto make = [](std::string_view key) {
        return std::string(R"({
            "Q0000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000ac01": {
                "nonce": "0x0", "balance": "0x0", "code": "0x", "storage": {")") +
               std::string(key) + R"(": "0x01"}
            }
        })";
    };
    for (const auto& bad : {"0X" + std::string(62, '0'), std::string{"0x123"}, std::string{"0xzz"},
             std::string{"0x0xfe"}})
    {
        EXPECT_THAT([&] { test::from_json<state::State>(json::json::parse(make(bad))); },
            ThrowsMessage<std::invalid_argument>(HasSubstr("invalid hex storage key")));
    }

    using namespace qrvmc::literals;
    const auto st = test::from_json<state::State>(json::json::parse(make("0xFE")));
    EXPECT_EQ(st.get_accounts().begin()->second.storage.at(0xfe_bytes64).current, 0x01_bytes64);
}

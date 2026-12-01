// qrvmone: Fast Quantum Resistant Virtual Machine implementation
// Copyright 2023 The evmone Authors.
// SPDX-License-Identifier: Apache-2.0

#include "../state/host.hpp"
#include "../state/mpt_hash.hpp"
#include "../state/rlp.hpp"
#include "../statetest/statetest.hpp"
#include "../utils/stdx/utility.hpp"
#include <nlohmann/json.hpp>
#include <qrvmone/version.h>
#include <qrvmone/qrvmone.h>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <optional>
#include <span>
#include <string_view>

namespace fs = std::filesystem;
namespace json = nlohmann;
using namespace qrvmone;
using namespace qrvmone::test;
using namespace std::literals;

namespace
{
/// The exit code for a transaction that asks, with BLOCKHASH, for the hash of a block the
/// environment has no hash of: the one of go-qrl's t8n (ErrorMissingBlockhash).
constexpr auto exit_code_missing_block_hash = 4;

/// The low half of a 64-byte word, where a 32-byte Keccak-256 hash is.
bytes_view low_half(const bytes64& word) noexcept
{
    return {word.bytes + 32, 32};
}

/// The block hash go-qrl's t8n gives the logs of a receipt. It knows no hash of the block
/// it builds and makes this one up: the bytes 0x13 and 0x37, and zeros.
bytes64 logs_block_hash() noexcept
{
    bytes64 hash;
    hash.bytes[0] = 0x13;
    hash.bytes[1] = 0x37;
    return hash;
}

/// The logs of a receipt as go-qrl's t8n writes them: null where there are none.
/// @param first_log_index  The position of the first of the logs among the logs of the block.
json::json to_json(std::span<const state::Log> logs, const state::BlockInfo& block,
    const std::string& tx_hash, size_t tx_index, size_t first_log_index)
{
    if (logs.empty())
        return nullptr;

    auto j_logs = json::json::array();
    for (size_t i = 0; i < logs.size(); ++i)
    {
        const auto& log = logs[i];
        auto j_topics = json::json::array();
        for (const auto& topic : log.topics)
            j_topics.push_back(hex0x(topic));

        json::json j_log;
        j_log["address"] = hexq(log.addr);
        j_log["topics"] = std::move(j_topics);
        j_log["data"] = hex0x(log.data);
        j_log["blockNumber"] = hex0x(block.number);
        j_log["transactionHash"] = tx_hash;
        j_log["transactionIndex"] = hex0x(tx_index);
        j_log["blockHash"] = hex0x(logs_block_hash());
        j_log["logIndex"] = hex0x(first_log_index + i);
        j_log["removed"] = false;
        j_logs.push_back(std::move(j_log));
    }
    return j_logs;
}
}  // namespace

/// Runs the state transition described by the --input.* files and writes the result,
/// the post-state allocation and optionally the RLP body to --output.basedir.
///
/// The result has the fields of go-qrl's t8n, so that the two can be compared: for the
/// same allocation, environment and signed transactions they are equal, but for the case
/// of the hex digits of an address and for the entry of a rejected transaction, which has
/// its own text for the error and the hash of the transaction as well.
int main(int argc, const char* argv[])
{
    qrvmc_revision rev = {};
    fs::path alloc_file;
    fs::path env_file;
    fs::path txs_file;
    fs::path output_dir;
    fs::path output_result_file;
    fs::path output_alloc_file;
    fs::path output_body_file;
    uint64_t chain_id = 1;  // As go-qrl's t8n: --state.chainid is 1 unless given.

    try
    {
        for (int i = 0; i < argc; ++i)
        {
            const std::string_view arg{argv[i]};

            if (arg == "-v")
            {
                std::cout << "qrvmone-t8n " QRVMONE_VERSION "\n";
                return 0;
            }
            if (arg == "--state.fork" && ++i < argc)
                rev = qrvmone::test::to_rev(argv[i]);
            else if (arg == "--input.alloc" && ++i < argc)
                alloc_file = argv[i];
            else if (arg == "--input.env" && ++i < argc)
                env_file = argv[i];
            else if (arg == "--input.txs" && ++i < argc)
                txs_file = argv[i];
            else if (arg == "--output.basedir" && ++i < argc)
                output_dir = argv[i];
            else if (arg == "--output.result" && ++i < argc)
                output_result_file = argv[i];
            else if (arg == "--output.alloc" && ++i < argc)
                output_alloc_file = argv[i];
            else if (arg == "--state.chainid" && ++i < argc)
                chain_id = intx::from_string<uint64_t>(argv[i]);
            else if (arg == "--output.body" && ++i < argc)
                output_body_file = argv[i];
        }

        state::BlockInfo block;
        state::State state;

        if (!alloc_file.empty())
        {
            const auto j = json::json::parse(std::ifstream{alloc_file}, nullptr, false);
            state = test::from_json<state::State>(j);
        }
        if (!env_file.empty())
        {
            const auto j = json::json::parse(std::ifstream{env_file});
            block = test::from_json<state::BlockInfo>(j);
        }

        json::json j_result;
        j_result["currentBaseFee"] = hex0x(block.base_fee);

        int64_t cumulative_gas_used = 0;
        std::vector<state::Transaction> transactions;
        std::vector<state::TransactionReceipt> receipts;

        // The content of the RLP list --output.body gets: every transaction of the input,
        // rejected or not, as go-qrl's t8n writes them.
        bytes body_content;

        // Parse and execute transactions
        if (!txs_file.empty())
        {
            const auto j_txs = json::json::parse(std::ifstream{txs_file});

            qrvmc::VM vm{qrvmc_create_qrvmone(), {{"O", "0"}}};

            std::vector<state::Log> txs_logs;

            // The transactions are a JSON array of objects, each with its sender, signature
            // and public key. The RLP form that go-qrl's t8n also takes is a JSON string: it
            // is not read here.
            if (!j_txs.is_array())
                throw std::invalid_argument(
                    "--input.txs must hold a JSON array of transactions: " + txs_file.string());

            {
                j_result["receipts"] = json::json::array();
                auto j_rejected = json::json::array();

                for (size_t i = 0; i < j_txs.size(); ++i)
                {
                    auto tx = test::from_json<state::Transaction>(j_txs[i]);
                    tx.chain_id = chain_id;

                    auto res = state::transition(state, block, tx, rev, vm);

                    // The transaction hash is a Keccak-256 hash, also in go-qrl: 32 bytes,
                    // which keccak256() gives in the low half of a 64-byte word.
                    const auto tx_rlp = rlp::encode(tx);
                    const auto computed_tx_hash = keccak256(tx_rlp);
                    const auto computed_tx_hash_hex = hex0x(low_half(computed_tx_hash));

                    // In a list a typed transaction is a byte string: its type and its RLP.
                    body_content += rlp::encode(bytes_view{tx_rlp});

                    if (j_txs[i].contains("hash"))
                    {
                        const auto loaded_tx_hash_opt =
                            qrvmc::from_hex<bytes64>(j_txs[i]["hash"].get<std::string>());

                        if (loaded_tx_hash_opt != computed_tx_hash)
                            throw std::logic_error(
                                "transaction hash mismatched: computed " + computed_tx_hash_hex +
                                ", expected " + j_txs[i]["hash"].get<std::string>());
                    }

                    if (holds_alternative<std::error_code>(res))
                    {
                        const auto ec = std::get<std::error_code>(res);
                        json::json j_rejected_tx;
                        j_rejected_tx["hash"] = computed_tx_hash_hex;
                        j_rejected_tx["index"] = i;
                        j_rejected_tx["error"] = ec.message();
                        j_rejected.push_back(j_rejected_tx);
                    }
                    else
                    {
                        auto& receipt = get<state::TransactionReceipt>(res);

                        // As go-qrl's t8n, fail on a BLOCKHASH of a block that the
                        // "blockHashes" of the environment have no hash of, and write nothing.
                        if (receipt.missing_block_hash.has_value())
                        {
                            std::cerr << "ERROR(" << exit_code_missing_block_hash
                                      << "): transaction " << i << " asked for the hash of block "
                                      << *receipt.missing_block_hash
                                      << ", which the blockHashes of the environment do not have\n";
                            return exit_code_missing_block_hash;
                        }

                        // The place of the transaction among the ones of the block, which the
                        // rejected ones are not.
                        const auto tx_index = receipts.size();

                        // The price paid for the gas: the base fee and the tip that the fee
                        // cap leaves room for. The transaction is valid, so the cap is not
                        // below the base fee.
                        const auto effective_gas_price =
                            block.base_fee +
                            std::min(tx.max_priority_gas_price, tx.max_gas_price - block.base_fee);

                        // The address of the contract a creation is for, as go-qrl derives it:
                        // from the sender and the nonce of the transaction.
                        const auto contract_address =
                            tx.to.has_value() ? address{} :
                                                state::compute_new_account_address(
                                                    tx.sender, tx.nonce, std::nullopt, {});

                        auto& j_receipt = j_result["receipts"][tx_index];

                        j_receipt["type"] = hex0x(stdx::to_underlying(receipt.kind));
                        j_receipt["transactionHash"] = computed_tx_hash_hex;
                        j_receipt["gasUsed"] = hex0x(static_cast<uint64_t>(receipt.gas_used));
                        cumulative_gas_used += receipt.gas_used;
                        // The receipts root is over the cumulative gas used.
                        receipt.cumulative_gas_used = cumulative_gas_used;
                        j_receipt["cumulativeGasUsed"] = hex0x(cumulative_gas_used);
                        j_receipt["effectiveGasPrice"] = hex0x(effective_gas_price);

                        j_receipt["blockHash"] = hex0x(bytes64{});
                        j_receipt["contractAddress"] = hexq(contract_address);
                        j_receipt["logsBloom"] = hex0x(receipt.logs_bloom_filter);
                        j_receipt["logs"] = to_json(
                            receipt.logs, block, computed_tx_hash_hex, tx_index, txs_logs.size());
                        j_receipt["status"] = receipt.status == QRVMC_SUCCESS ? "0x1" : "0x0";
                        j_receipt["transactionIndex"] = hex0x(tx_index);

                        txs_logs.insert(txs_logs.end(), receipt.logs.begin(), receipt.logs.end());
                        transactions.emplace_back(std::move(tx));
                        receipts.emplace_back(std::move(receipt));
                    }
                }

                // As in go-qrl's t8n, the result has no "rejected" when no transaction is.
                if (!j_rejected.empty())
                    j_result["rejected"] = std::move(j_rejected);
            }

            state::finalize(state, rev, block.withdrawals);

            // The logs hash is a Keccak-256 hash, also in go-qrl.
            j_result["logsHash"] = hex0x(low_half(logs_hash(txs_logs)));
            j_result["stateRoot"] = hex0x(state::mpt_hash(state.get_accounts()));
        }

        j_result["logsBloom"] = hex0x(compute_bloom_filter(receipts));
        j_result["receiptsRoot"] = hex0x(state::mpt_hash(receipts));
        j_result["txRoot"] = hex0x(state::mpt_hash(transactions));
        j_result["withdrawalsRoot"] = hex0x(state::mpt_hash(block.withdrawals));
        j_result["gasUsed"] = hex0x(cumulative_gas_used);

        std::ofstream{output_dir / output_result_file} << std::setw(2) << j_result;

        // Print out current state to outAlloc file, in the form --input.alloc reads back.
        std::ofstream{output_dir / output_alloc_file} << std::setw(2) << export_state(state);

        // The body is a JSON string, which is how go-qrl's t8n writes it and reads it back
        // as --input.txs from a file named .rlp.
        if (!output_body_file.empty())
            std::ofstream{output_dir / output_body_file}
                << json::json(hex0x(rlp::internal::wrap_list(body_content)));
    }
    catch (const std::exception& e)
    {
        std::cerr << e.what() << '\n';
        return 1;
    }

    return 0;
}

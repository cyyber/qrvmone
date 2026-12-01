// qrvmone: Fast Quantum Resistant Virtual Machine implementation
// Copyright 2022 The evmone Authors.
// SPDX-License-Identifier: Apache-2.0

#include <gtest/gtest.h>
#include <test/state/hash_utils.hpp>
#include <test/state/mpt.hpp>
#include <test/state/rlp.hpp>
#include <test/utils/utils.hpp>
#include <array>
#include <numeric>

using namespace qrvmone;
using namespace qrvmone::state;
using namespace intx;

// The expected roots in this file are the ones go-qrl's trie package gives for the same keys
// and values (cyyber/go-qrl 1f5248f): the trie of its 512-bit state format, with Keccak-512
// node hashes and with the nodes shorter than a hash embedded in their parent.

namespace
{
/// The RLP of a branch node without a value: 16 children, each a node shorter than 64 bytes
/// as it is or nothing, and the empty value.
bytes branch_node(const std::array<bytes, 16>& children)
{
    bytes content;
    for (const auto& child : children)
        content += child.empty() ? bytes{0x80} : child;
    content += uint8_t{0x80};
    return rlp::internal::wrap_list(content);
}
}  // namespace

TEST(state_mpt, empty_trie)
{
    // The Keccak-512 hash of the RLP of an empty string: go-qrl's types.EmptyRootHash.
    EXPECT_EQ(MPT{}.hash(), emptyMPTHash);
    EXPECT_EQ(emptyMPTHash, keccak512(bytes{0x80}));
}

TEST(state_mpt, single_account_v1)
{
    // The state root of go-qrl with this account alone.
    constexpr auto expected =
        0x25c6a8a8f9c33881bb3162f0679e6bb3ed8d03c6b5c50daf0a5e2294eb404a46156f6d0aba36c415e1e9dc7ee66361c9237db2f4cbd03b7bb7e652b7f910d057_bytes64;

    constexpr auto addr = "Q000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000002"_address;
    constexpr uint64_t nonce = 0;
    constexpr auto balance = 1_u256;
    constexpr auto storage_hash = emptyMPTHash;
    // The Keccak-512 hash of no code.
    constexpr auto code_hash =
        0x0eab42de4c3ceb9235fc91acffe746b29c29a8c366b7c60e4e67c466f36a4304c00fa9caf9d87976ba469bcbe06713b435f091ef2769fb160cdab33d3670680e_bytes64;
    EXPECT_EQ(keccak512({}), code_hash);

    MPT trie;
    const auto xkey = keccak512(addr);
    auto xvalue = rlp::encode_tuple(nonce, balance, storage_hash, code_hash);
    trie.insert(xkey, std::move(xvalue));
    EXPECT_EQ(trie.hash(), expected);
}

TEST(state_mpt, storage_trie_v1)
{
    // The storage root go-qrl has for an account with this slot alone.
    constexpr auto expected =
        0xc910420d21bca76286eef863ebdcc659dd609dd0dab2b7946f718a356329ca3289940114b18f030599d97db801d9ced9b4d7485d362230fcbeb33f144c5ace25_bytes64;

    const auto key = 0x00_bytes64;
    const auto value = 0x01ff_bytes64;
    const auto xkey = keccak512(key);
    auto xvalue = rlp::encode(rlp::trim(value));

    MPT trie;
    trie.insert(xkey, std::move(xvalue));
    EXPECT_EQ(trie.hash(), expected);
}

TEST(state_mpt, leaf_node_example1)
{
    // The leaf node is shorter than 64 bytes, and is hashed all the same: it is the root.
    MPT trie;
    trie.insert("010203"_hex, "hello"_b);
    EXPECT_EQ(hex(trie.hash()),
        "a1713970b4517da3b913ee9f94ca511c2a152c5ec7d6d647dedb3620a76fe6422be00d9d413e9fac2e8e5e6e78113a07047a642132321489143c5044e7103b37");
}

TEST(state_mpt, branch_node_example1)
{
    // A trie of single branch node and two leaf nodes with paths of length 2.
    // The branch node has leaf nodes at positions [4] and [5].
    // {4:1, 5:a}

    auto value1 = "v___________________________1"_b;
    const auto key1 = "41"_hex;
    const uint8_t path1[]{0x4, 0x1};
    const bytes encoded_path1{static_cast<uint8_t>(0x30 | path1[1])};
    const auto leaf_node1 = rlp::encode_tuple(encoded_path1, value1);
    EXPECT_EQ(hex(leaf_node1), "df319d765f5f5f5f5f5f5f5f5f5f5f5f5f5f5f5f5f5f5f5f5f5f5f5f5f5f5f31");

    auto value2 = "v___________________________2"_b;
    const auto key2 = "5a"_hex;
    const uint8_t path2[]{0x5, 0xa};
    const bytes encoded_path2{static_cast<uint8_t>(0x30 | path2[1])};
    const auto leaf_node2 = rlp::encode_tuple(encoded_path2, value2);
    EXPECT_EQ(hex(leaf_node2), "df3a9d765f5f5f5f5f5f5f5f5f5f5f5f5f5f5f5f5f5f5f5f5f5f5f5f5f5f5f32");

    // The leaf nodes are 32 bytes each, shorter than a hash: the branch node holds them as
    // they are and not their hashes.
    std::array<bytes, 16> children;
    children[path1[0]] = leaf_node1;
    children[path2[0]] = leaf_node2;
    constexpr auto expected =
        "f47d28859134b4b320320c81b8b4ba0397be5ba61423e594cb60571adf0c3b1dd31fca324b2f82f99b865abc2fa1bc962f6efe23ddf7bbf4182bb239a34cd222";
    EXPECT_EQ(hex(keccak512(branch_node(children))), expected);

    MPT trie;
    trie.insert(key1, std::move(value1));
    trie.insert(key2, std::move(value2));
    EXPECT_EQ(hex(trie.hash()), expected);
}

TEST(state_mpt, extension_node_example1)
{
    // A trie of an extension node followed by a branch node with
    // two leafs with single nibble paths.
    // 5858:{4:1, 5:a}

    auto value1 = "v___________________________1"_b;
    const auto key1 = "585841"_hex;
    [[maybe_unused]] const uint8_t path1[]{0x5, 0x8, 0x5, 0x8, 0x4, 0x1};

    auto value2 = "v___________________________2"_b;
    const auto key2 = "58585a"_hex;
    [[maybe_unused]] const uint8_t path2[]{0x5, 0x8, 0x5, 0x8, 0x5, 0xa};

    const bytes encoded_common_path{0x00, 0x58, 0x58};

    // The hash of the branch node. See the branch_node_example test. The branch node is
    // longer than a hash, so the extension node holds its 64-byte Keccak-512 hash.
    constexpr auto branch_node_hash =
        0xf47d28859134b4b320320c81b8b4ba0397be5ba61423e594cb60571adf0c3b1dd31fca324b2f82f99b865abc2fa1bc962f6efe23ddf7bbf4182bb239a34cd222_bytes64;

    const auto extension_node = rlp::encode_tuple(encoded_common_path, branch_node_hash);
    constexpr auto expected =
        "90219709737d9b60ac2a8733bfcff45b09e29f48ecb47375a752736c04319d51abe106a5350936dfdcd292fafae5959dec4836249237918e7b82849ca14dcfba";
    EXPECT_EQ(hex(keccak512(extension_node)), expected);

    MPT trie;
    trie.insert(key1, std::move(value1));
    trie.insert(key2, std::move(value2));
    EXPECT_EQ(hex(trie.hash()), expected);
}

TEST(state_mpt, extension_node_example2)
{
    // A trie of an extension node followed by a branch node with
    // two leafs with longer paths.
    // 585:{8:41, 9:5a}

    auto value1 = "v___________________________1"_b;
    const auto key1 = "XXA"_b;
    const uint8_t path1[]{0x5, 0x8, 0x5, 0x8, 0x4, 0x1};

    auto value2 = "v___________________________2"_b;
    const auto key2 = "XYZ"_b;
    const uint8_t path2[]{0x5, 0x8, 0x5, 0x9, 0x5, 0xa};

    const uint8_t common_path[]{0x5, 0x8, 0x5};
    const bytes encoded_path1{0x20, static_cast<uint8_t>((path1[4] << 4) | path1[5])};
    EXPECT_EQ(hex(encoded_path1), "2041");
    const bytes encoded_path2{0x20, static_cast<uint8_t>((path2[4] << 4) | path2[5])};
    EXPECT_EQ(hex(encoded_path2), "205a");

    const auto node1 = rlp::encode_tuple(encoded_path1, value1);
    EXPECT_EQ(hex(node1), "e18220419d765f5f5f5f5f5f5f5f5f5f5f5f5f5f5f5f5f5f5f5f5f5f5f5f5f5f5f31");
    const auto node2 = rlp::encode_tuple(encoded_path2, value2);
    EXPECT_EQ(hex(node2), "e182205a9d765f5f5f5f5f5f5f5f5f5f5f5f5f5f5f5f5f5f5f5f5f5f5f5f5f5f5f32");

    // The branch node holds the two leaf nodes, 34 bytes each, as they are. It is longer
    // than a hash itself, so the extension node holds its Keccak-512 hash.
    std::array<bytes, 16> children;
    children[path1[3]] = node1;
    children[path2[3]] = node2;
    const auto branch_node_hash = keccak512(branch_node(children));

    const bytes encoded_common_path{static_cast<uint8_t>(0x10 | common_path[0]),
        static_cast<uint8_t>((common_path[1] << 4) | common_path[2])};
    const auto extension_node = rlp::encode_tuple(encoded_common_path, branch_node_hash);
    constexpr auto expected =
        "42f1ff0b44cc206a619c1619a366c2e483d576f8c67a5dc1dd321c584c6a48e5adb537eb8bc1ade3967c008bc0a3f72f40699ebd676a9d155e8b3c314b808cef";
    EXPECT_EQ(hex(keccak512(extension_node)), expected);

    MPT trie;
    trie.insert(key1, std::move(value1));
    trie.insert(key2, std::move(value2));
    EXPECT_EQ(hex(trie.hash()), expected);
}

TEST(state_mpt, embedded_and_hashed_nodes)
{
    // A node is embedded in its parent when its RLP is shorter than 64 bytes and replaced
    // with its hash otherwise. The values here make leaf nodes of 62, 63, 64 and 65 bytes
    // under one branch node: the first two are embedded and the last two are hashed.
    MPT trie;
    std::array<bytes, 16> children;
    for (const auto& [nibble, value_size] :
        {std::pair{0x1, 57}, std::pair{0x2, 58}, std::pair{0x3, 59}, std::pair{0x4, 60}})
    {
        const bytes value(static_cast<size_t>(value_size), uint8_t{0xa5});
        const auto key = bytes{static_cast<uint8_t>((nibble << 4) | 0x7)};
        const auto leaf_node = rlp::encode_tuple(bytes{0x37}, value);
        EXPECT_EQ(leaf_node.size(), static_cast<size_t>(value_size) + 5);
        children[static_cast<size_t>(nibble)] =
            leaf_node.size() < 64 ? leaf_node : rlp::encode(bytes_view{keccak512(leaf_node)});
        trie.insert(key, bytes{value});
    }
    EXPECT_EQ(trie.hash(), keccak512(branch_node(children)));
    EXPECT_EQ(hex(trie.hash()),
        "92eb46e5a66f2c60db2db09c6e488329338b60ef87d0c91c0f527063a402cce962826258acfc9307dbfb39bdfa3d9069c607a31edc0dc100bea6d2181b4b7b4b");
}

TEST(state_mpt, trie_topologies)
{
    struct KVH
    {
        const char* key_hex;
        const char* value;
        const char* hash_hex;
    };

    // clang-format off
    const std::vector<KVH> tests[] = {
        { // {0:0, 7:0, f:0}
            {"00", "v_______________________0___0", "a120bdc511e0de92237fbf3aa164b05f84941f544203522c5ff5f69a5b4b7458cae0c673f3b25584034314018834e915355c3932f1cd4ede57b8a1b67273f599"},
            {"70", "v_______________________0___1", "f5ffaf3a55e31f56a0d932e080c2c3109091fd462a4660422880ab0b9f07c1e01ef0b61b96f5b11fa5399f2ef5477db1c83fe87a842d8f95c9fb5991ba78f46d"},
            {"f0", "v_______________________0___2", "4f32a33cf6e303655d3ba205cd0a68499c9262f1e408311d4378a7a789073997c296921091e50690496b1d1c08829d2b022c0d4e0bc3a34e1751d100766bcc03"},
        },
        { // {1:0cc, e:{1:fc, e:fc}}
            {"10cc", "v_______________________1___0", "ecebf840b354b67ea7f1fbf1a0e880794a41668f1c8c1295a80b5f52027c67dea9d3b8a54727e9c3e922a893e94b1246bba062d0c3819ba833e7fa1ff402daf5"},
            {"e1fc", "v_______________________1___1", "d57e3d43f129899b80558330295f7d2ab8380bd95086c2ad001c884a32e8ae487a9e5c142f6fdd4a865d81052953e7c13d648ad1b36612cfe612fa93c958c7d5"},
            {"eefc", "v_______________________1___2", "2aab6a87ea128b2884decab0cfe8e69802075221374457b27873d22c31754d547ed86b274bafa4379c6b83e94c8be2f2526e18c676368a5420b50a2a853d98b2"},
        },
        { // {1:0cc, e:{1:fc, e:fc}}
            {"10cc", "v_______________________1___0", "ecebf840b354b67ea7f1fbf1a0e880794a41668f1c8c1295a80b5f52027c67dea9d3b8a54727e9c3e922a893e94b1246bba062d0c3819ba833e7fa1ff402daf5"},
            {"e1fc", "v_______________________1___1", "d57e3d43f129899b80558330295f7d2ab8380bd95086c2ad001c884a32e8ae487a9e5c142f6fdd4a865d81052953e7c13d648ad1b36612cfe612fa93c958c7d5"},
            {"eefc", "v_______________________1___2", "2aab6a87ea128b2884decab0cfe8e69802075221374457b27873d22c31754d547ed86b274bafa4379c6b83e94c8be2f2526e18c676368a5420b50a2a853d98b2"},
        },
        { // {b:{a:ac, b:ac}, d:acc}
            {"baac", "v_______________________2___0", "6f3a16ac7114e7971987f8fd741cbd00ae55af3cf0aa3adf17b55b4519051ace8aa950bb093fda462fc0d180e981c0d99316fe6fc9013ec1183367b983bdb5ca"},
            {"bbac", "v_______________________2___1", "f09db0c78b747108bc24b512e0660a01330a1e98a6ad4921a44aae4425abeb4a0d5f68f72ba62d2afbbe07b52d343a9e5b92290e81a1ca3fdc7f7aa1dcc44239"},
            {"dacc", "v_______________________2___2", "b3a82e82ae33189aab1da963d8b2808cc1f049c8821b13a0f43c7bdf71e7a68741f009c3cc48194ac7efd461c9657ea3a35094dcd6d44970febdf788324fb77c"},
        },
        { // {0:0cccc, 2:456{0:0, 2:2}
            {"00cccc", "v_______________________3___0", "c066c6c0655f2a0f943d1423a7e0eddf1a76db6fe6336fa231c54efc6f1e524c645a71a2cc837dc119e3b2e32b2862ab35fcc34445a9a45a30336f04ec7493e4"},
            {"245600", "v_______________________3___1", "c473cacd286a324603293eb469175ba2d2c3e35420a70b85023a9bd5e3e950f1aba72cbb438b534b5e9c89c735463fcd48955478491ab2e8c5c661a689501b42"},
            {"245622", "v_______________________3___2", "4c3a5b61a8c29574046d8ef780eaa662a38304b12e35b62570b351ae1a7aa51025b2fdafdab986ad6d3b7c85cccece16f443b535d021e5b2d0cb5281fc60bbac"},
        },
        { // {1:4567{1:1c, 3:3c}, 3:0cccccc}
            {"1456711c", "v_______________________4___0", "057b2b11df4c11047797611a42816f88c4471f234a814a333c9cbbc437318677f1cc13185a7ba162e099a036457acfa3c57d3b1322fb5ccddefc999ab239537d"},
            {"1456733c", "v_______________________4___1", "ab8b5a327e1880717672d60a4fd1c7bcada7d89b572c4b6fb20782e0de0a752b71298bade0e8e5b3dc0ff118f5207c518956dac695996a3f9f99afa35f0c2e94"},
            {"30cccccc", "v_______________________4___2", "664b0f982d43803d1eeff6d68f4555f67efe0f17634b0f00bb8a8267bf87ab4e8b07a60bdb9cd28430adb5c88a82f093ca8ec476c2bd912c561c1a42d959a22d"},
        },
        { // 8800{1:f, 2:e, 3:d}
            {"88001f", "v_______________________5___0", "0af6713b155b6368601dd57566aea04d6336b92bb5d6e4be426bb6e2eb60bea3fb170878e51a16ca117e604a7bb69595649d94d3117d909f0b3bd568a4703872"},
            {"88002e", "v_______________________5___1", "79f3dbba26d398984e8e0e132f6105bf4e229475e11005c698d29df762107296e2ad1c31668e424b21aba12775d5b5a5eb98074d1f5ec651d79d77d58e2492a3"},
            {"88003d", "v_______________________5___2", "79b145ecaafc8abaf98e9b50efd4278d97fde7f9d28a13650abbd9b1df47b35cdfbb56295d378854ecde2fe0a42c05152a78a9d981c6edef8672e208a42c68a4"},
        },
        { // 0{1:fc, 2:ec, 4:dc}
            {"01fc", "v_______________________6___0", "315c3dcabb1c55c6968ce3d85ca639827e8e5c3072027cf1a46f00b43de2ab4129cd655a416ee88b43b67d6f0d971c1aa454d9df58f25be16df363dce4d203cf"},
            {"02ec", "v_______________________6___1", "3f65d90d6a437f461aebfc942c064b4ca21ff614394877fb929e159368b022bfb2b4fe2587f94bfc8c219dbe86a214daca4637f4e16ae8070240f450f0c62249"},
            {"04dc", "v_______________________6___2", "6a33cab974ce3e08bb6fa213cea06bd75320b50c2fffa7b259d5f1f054520fd858bf44aae6143925f07581cf7ec803b29268f0d2b11f5c74f32e70258bff70c9"},
        },
        { // f{0:fccc, f:ff{0:f, f:f}}
            {"f0fccc", "v_______________________7___0", "1d8d9ce3fb398f37ba9d7ea7d983c14f373e80ac902e718f405506730dbf965ea7891dc21db6ab65c7106744327c8820f53bd22ff5f7ebde84dada6932644d90"},
            {"ffff0f", "v_______________________7___1", "4f620e7281bbbd864856d669b536f45dfcf5333e20ed8924ef0959f0689fda06020ab87bf702623f318e2972b95a988ea6da71573247a26f54c9b54e231fd086"},
            {"ffffff", "v_______________________7___2", "592cb3950c820a8ae77abfc1795c44c535c5c5a503f16cf508269078a38d016e98ceb7ff8a4f497acf5817caa409a962420217893ad615d89085e563dfb60745"},
        },
        { // ff{0:f{0:f, f:f}, f:fcc}
            {"ff0f0f", "v_______________________8___0", "8ac1893361dcc7f39c002dc79f784e649f7325195094ebc5b71e536e84e4f8748e357a9452cbea690d2ad7d6cedef600b41784a859b204fd86a7342183767d40"},
            {"ff0fff", "v_______________________8___1", "75a6adec8eabdf586d52673832a96c281df5dd392357220d26cef399c80411031c23016975b3008a0497d1d36e54712d51a96444dd9d0a45fc9154a6d62f8baf"},
            {"ffffcc", "v_______________________8___2", "7123dcee17403a111205a852154ced264d28e44220608c93ae79af3a9b4774527400079dbf8a11a18a71da60fc290246d7395ee0f43347cc4a866983f8dd4e69"},
        },
        {
            {"123d", "x___________________________0", "333fa110803d48f299ab8cf11198d1f0b01a1ebfcd22a4b1f8c53fbf1f96451514d02717df262c9cc85b9bd0db57af40a69bbb8a66de7d27fb9d2619b9c6151a"},
            {"123e", "x___________________________1", "42e108819cf029a750585e16700a4a94df08eff2e7b5d51db4465e4510c9c2a312d4228cda63167b13f5e00312dd40f05686e4e097a1eb99e8167541667938ed"},
            {"123f", "x___________________________2", "e480078e85e17fbfa815aa392c3599e0daa93c2c0db2e75dd56e9dbb73441d811d548df621d1e7b4d51b22123faf50d85cb3bae781d10e58c7cb2277ea67aecd"},
        },
        {
            {"123d", "x___________________________0", "333fa110803d48f299ab8cf11198d1f0b01a1ebfcd22a4b1f8c53fbf1f96451514d02717df262c9cc85b9bd0db57af40a69bbb8a66de7d27fb9d2619b9c6151a"},
            {"123e", "x___________________________1", "42e108819cf029a750585e16700a4a94df08eff2e7b5d51db4465e4510c9c2a312d4228cda63167b13f5e00312dd40f05686e4e097a1eb99e8167541667938ed"},
            {"124a", "x___________________________2", "e0cd291918817174175d71d763067eb6a7eb62d280b8ccbb1b0a32fc03d3e31d8d1e76c5ced0e626e48e1a14c6523827946e7e25ba5511d9c065d12ad9563597"},
        },
        {
            {"123d", "x___________________________0", "333fa110803d48f299ab8cf11198d1f0b01a1ebfcd22a4b1f8c53fbf1f96451514d02717df262c9cc85b9bd0db57af40a69bbb8a66de7d27fb9d2619b9c6151a"},
            {"123e", "x___________________________1", "42e108819cf029a750585e16700a4a94df08eff2e7b5d51db4465e4510c9c2a312d4228cda63167b13f5e00312dd40f05686e4e097a1eb99e8167541667938ed"},
            {"13aa", "x___________________________2", "8f5ef9a5df467b674989c28baebee1ef4584ec12e38af58f193e7219b80a1b59f065da1b2cb982ad5b1fbf675d2815a13dec194bb878ec2ee636fb4753ea3b53"},
        },
        {
            {"123d", "x___________________________0", "333fa110803d48f299ab8cf11198d1f0b01a1ebfcd22a4b1f8c53fbf1f96451514d02717df262c9cc85b9bd0db57af40a69bbb8a66de7d27fb9d2619b9c6151a"},
            {"123e", "x___________________________1", "42e108819cf029a750585e16700a4a94df08eff2e7b5d51db4465e4510c9c2a312d4228cda63167b13f5e00312dd40f05686e4e097a1eb99e8167541667938ed"},
            {"2aaa", "x___________________________2", "1de4c5baea1d96102ad17d9af5c44cd615e9729aeb4f35cf4285f023373d5ce3a7613708cd1c001cea326b43449af162e6f140fc76b12918b339c5c3bd2dd739"},
        },
        {
            {"1234da", "x___________________________0", "f2a9ed3ca0426031c7f05a1275f775c0b76f717ac8ee264b734c9936a76d30974c37f115996854677a940554470655a1e407571a32d07c93cf5557492bf71ac7"},
            {"1234ea", "x___________________________1", "8cd90c08b160f2e3d59833b8e64fef34dbe64a36fd3989348b1af8d25e77d6641a024fda7874c2be75d43d0bc50b329e1ad03108a7bafc560cb76cf97736a415"},
            {"1234fa", "x___________________________2", "2c8fabad71e74b9c46af233eb5a9120655321387d9c16e10951561838d239ecb770220506e696b9df924e1735a962c960f189ee0324bfcab07fb3e455f7d4adc"},
        },
        {
            {"1234da", "x___________________________0", "f2a9ed3ca0426031c7f05a1275f775c0b76f717ac8ee264b734c9936a76d30974c37f115996854677a940554470655a1e407571a32d07c93cf5557492bf71ac7"},
            {"1234ea", "x___________________________1", "8cd90c08b160f2e3d59833b8e64fef34dbe64a36fd3989348b1af8d25e77d6641a024fda7874c2be75d43d0bc50b329e1ad03108a7bafc560cb76cf97736a415"},
            {"1235aa", "x___________________________2", "6166ba9606223840a1df471c665025e2c9ae8c473bd909c07cd074418b9d1f940cdc3b91fe786ae80484c94a1df98c0a97e9837475b5238b8292fb1f0b2b43c3"},
        },
        {
            {"1234da", "x___________________________0", "f2a9ed3ca0426031c7f05a1275f775c0b76f717ac8ee264b734c9936a76d30974c37f115996854677a940554470655a1e407571a32d07c93cf5557492bf71ac7"},
            {"1234ea", "x___________________________1", "8cd90c08b160f2e3d59833b8e64fef34dbe64a36fd3989348b1af8d25e77d6641a024fda7874c2be75d43d0bc50b329e1ad03108a7bafc560cb76cf97736a415"},
            {"124aaa", "x___________________________2", "4032851625891d82ae1e1588829e55c56dd2cb87abbf64c07e6306faef90bcfbc5213b3a42eaa2991ae4bb9958ce10c90bf42ddbd4950337eafb8f65c27a3621"},
        },
        {
            {"1234da", "x___________________________0", "f2a9ed3ca0426031c7f05a1275f775c0b76f717ac8ee264b734c9936a76d30974c37f115996854677a940554470655a1e407571a32d07c93cf5557492bf71ac7"},
            {"1234ea", "x___________________________1", "8cd90c08b160f2e3d59833b8e64fef34dbe64a36fd3989348b1af8d25e77d6641a024fda7874c2be75d43d0bc50b329e1ad03108a7bafc560cb76cf97736a415"},
            {"13aaaa", "x___________________________2", "2703552c216122697bd827180f45fc2c72ca9337b2626e4ca192010afe241c10b15b4b23c4d94422e4bd8fbd86857f8ab00433990c10b799daa45d224520a40e"},
        },
        {
            {"1234da", "x___________________________0", "f2a9ed3ca0426031c7f05a1275f775c0b76f717ac8ee264b734c9936a76d30974c37f115996854677a940554470655a1e407571a32d07c93cf5557492bf71ac7"},
            {"1234ea", "x___________________________1", "8cd90c08b160f2e3d59833b8e64fef34dbe64a36fd3989348b1af8d25e77d6641a024fda7874c2be75d43d0bc50b329e1ad03108a7bafc560cb76cf97736a415"},
            {"2aaaaa", "x___________________________2", "7061b7ed1a52aec6a76e1072f4c63593625ec00a81fa71649dd4f72eda3e19b1f4aaeb06bdfce22eecda0cc4dca3c45b5ccab92f90ca0b6054ba72b36a398165"},
        },
        {
            {"000000", "x___________________________0", "3c91361a404884976963fd3a0552cef8242236815947e32d2ac087ac2946de0524e1d2bb7112980cb75e482009f54f011f71b281933053fcafe3fe311566a7fa"},
            {"1234da", "x___________________________1", "9defedd371c3ab3456ea3d5a4a40293ba065eaace1da263adaeac93d26d5c3d4ac2db4adb4d4603d78884a2fc9af2fc1c697ecfc4ef014a9ff976a386c8ef15d"},
            {"1234ea", "x___________________________2", "2a2297086137a3d9a0424d2384b26c977edad2b8fc5eea78b72156ccd9340f4235f40e5a6262ceb97c24ad3e0b9c7f5edea8e52b2417c2dcff4bf8d4f24e9ac5"},
            {"1234fa", "x___________________________3", "8a8f7ae16fbd93c22f980581ec99747f337ef373d76be4dbd6b121f002e1b6ceec5959cfb38b799c2c281a9019f77279606e2ae1c0784fb02a05ef1bc232bac4"},
        },
        {
            {"000000", "x___________________________0", "3c91361a404884976963fd3a0552cef8242236815947e32d2ac087ac2946de0524e1d2bb7112980cb75e482009f54f011f71b281933053fcafe3fe311566a7fa"},
            {"1234da", "x___________________________1", "9defedd371c3ab3456ea3d5a4a40293ba065eaace1da263adaeac93d26d5c3d4ac2db4adb4d4603d78884a2fc9af2fc1c697ecfc4ef014a9ff976a386c8ef15d"},
            {"1234ea", "x___________________________2", "2a2297086137a3d9a0424d2384b26c977edad2b8fc5eea78b72156ccd9340f4235f40e5a6262ceb97c24ad3e0b9c7f5edea8e52b2417c2dcff4bf8d4f24e9ac5"},
            {"1235aa", "x___________________________3", "f96685bcd5291bd9b4c27278f81b2ed386fc2633a08c999d0c47d0f8d1f5235a3466468ce521edeb50ef709a4bc690de83b5a197762b00dde7f5da9e73678296"},
        },
        {
            {"000000", "x___________________________0", "3c91361a404884976963fd3a0552cef8242236815947e32d2ac087ac2946de0524e1d2bb7112980cb75e482009f54f011f71b281933053fcafe3fe311566a7fa"},
            {"1234da", "x___________________________1", "9defedd371c3ab3456ea3d5a4a40293ba065eaace1da263adaeac93d26d5c3d4ac2db4adb4d4603d78884a2fc9af2fc1c697ecfc4ef014a9ff976a386c8ef15d"},
            {"1234ea", "x___________________________2", "2a2297086137a3d9a0424d2384b26c977edad2b8fc5eea78b72156ccd9340f4235f40e5a6262ceb97c24ad3e0b9c7f5edea8e52b2417c2dcff4bf8d4f24e9ac5"},
            {"124aaa", "x___________________________3", "9e5fd2d5f8a05fd434d97160eee5796878cc6c8fe17319da3abf3ced27c71ffa9a7b2d37092db466203165a6257de894a12f3f340002af5e224840b6be0ffaec"},
        },
        {
            {"000000", "x___________________________0", "3c91361a404884976963fd3a0552cef8242236815947e32d2ac087ac2946de0524e1d2bb7112980cb75e482009f54f011f71b281933053fcafe3fe311566a7fa"},
            {"1234da", "x___________________________1", "9defedd371c3ab3456ea3d5a4a40293ba065eaace1da263adaeac93d26d5c3d4ac2db4adb4d4603d78884a2fc9af2fc1c697ecfc4ef014a9ff976a386c8ef15d"},
            {"1234ea", "x___________________________2", "2a2297086137a3d9a0424d2384b26c977edad2b8fc5eea78b72156ccd9340f4235f40e5a6262ceb97c24ad3e0b9c7f5edea8e52b2417c2dcff4bf8d4f24e9ac5"},
            {"13aaaa", "x___________________________3", "0f0d1f5fe618e3d6f8f1c516bae64c300711c63b009c0ef8a3de7eeaa7c828033eb351b7ceee8e78b62f018b8ae9f04db4b9dc2cf2886aaa158bfbbef1fefe02"},
        },
        {
            {"0000", "x___________________________0", "dbe6c695adb71f6ab4a09ea0bdeaa7311dd7a6c18f51c9e04cd59d514b88ebde856ffd77783698b8a4ef5f9c825be7a60e6d4dbdb06d9d33771c81012452cdab"},
            {"123d", "x___________________________1", "cb9097b805356ed382c437afa72b0ed23a96428e87857caf7b13bf8a086da019e3ef3cdcab9e0669c2637a4486df6dbe682e2f7f7be0be84055af9067f1d1e44"},
            {"123e", "x___________________________2", "d7a59eb2513ff9a80c7f24d2c941a41a68b387be5c58dc72b93e9ea5b3165dbe0eba7466158e56b83d3d3c78162f2e05c283fc6a6159b30536bb5869beead46e"},
            {"123f", "x___________________________3", "03ff0ba9d4cc1ea45b96ccb1a54a5343b1bff78980a82d6ffe9c1f25162ad11a98564ef4f60c45196bc7a439bedddae215dec4e167d24bddb9fe0e392447a052"},
        },
        {
            {"0000", "x___________________________0", "dbe6c695adb71f6ab4a09ea0bdeaa7311dd7a6c18f51c9e04cd59d514b88ebde856ffd77783698b8a4ef5f9c825be7a60e6d4dbdb06d9d33771c81012452cdab"},
            {"123d", "x___________________________1", "cb9097b805356ed382c437afa72b0ed23a96428e87857caf7b13bf8a086da019e3ef3cdcab9e0669c2637a4486df6dbe682e2f7f7be0be84055af9067f1d1e44"},
            {"123e", "x___________________________2", "d7a59eb2513ff9a80c7f24d2c941a41a68b387be5c58dc72b93e9ea5b3165dbe0eba7466158e56b83d3d3c78162f2e05c283fc6a6159b30536bb5869beead46e"},
            {"124a", "x___________________________3", "12d9b1c79e3d8e9aff681679473fda9905b79969dc21fff3f046d7fab822956192863bea62bc6d21a05b008a4316fa79c81c446db70938622991f5dc1bdea7d8"},
        },
        {
            {"0000", "x___________________________0", "dbe6c695adb71f6ab4a09ea0bdeaa7311dd7a6c18f51c9e04cd59d514b88ebde856ffd77783698b8a4ef5f9c825be7a60e6d4dbdb06d9d33771c81012452cdab"},
            {"123d", "x___________________________1", "cb9097b805356ed382c437afa72b0ed23a96428e87857caf7b13bf8a086da019e3ef3cdcab9e0669c2637a4486df6dbe682e2f7f7be0be84055af9067f1d1e44"},
            {"123e", "x___________________________2", "d7a59eb2513ff9a80c7f24d2c941a41a68b387be5c58dc72b93e9ea5b3165dbe0eba7466158e56b83d3d3c78162f2e05c283fc6a6159b30536bb5869beead46e"},
            {"13aa", "x___________________________3", "c7012e2fd000a7636aebdd0d309a57a2a123ec1d8ee4965f7f47b3ca95d285858272bf008b114c6c27e49118fa4763df94e7c54ce330f1e28a2553e37bc8794b"},
        },
    };
    // clang-format on

    for (const auto& test : tests)
    {
        // Insert in order and check hash at every step.
        {
            MPT trie;
            for (const auto& kv : test)
            {
                trie.insert(from_hex(kv.key_hex).value(), to_bytes(kv.value));
                EXPECT_EQ(hex(trie.hash()), kv.hash_hex);
            }
        }

        // Check if all insert order permutations give the same final hash.
        std::vector<size_t> order(test.size());
        std::iota(order.begin(), order.end(), size_t{0});
        while (std::next_permutation(order.begin(), order.end()))
        {
            MPT trie;
            for (size_t i = 0; i < test.size(); ++i)
                trie.insert(
                    from_hex(test[order[i]].key_hex).value(), to_bytes(test[order[i]].value));
            EXPECT_EQ(hex(trie.hash()), test.back().hash_hex);
        }
    }
}

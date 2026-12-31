# Changelog

Documentation of all notable changes to the **qrvmone** project.

The format is based on [Keep a Changelog],
and this project adheres to [Semantic Versioning].

## [Unreleased]

### Added

- The `TLOAD` (`0x5c`) and `TSTORE` (`0x5d`) instructions of
  [EIP-1153](https://eips.ethereum.org/EIPS/eip-1153), the transient storage
  go-qrl has in Zond since
  [cyyber/go-qrl@a2b6b70](https://github.com/cyyber/go-qrl/commit/a2b6b70).
  Each costs 100 gas, with no cold access, refund or minimum of gas left. As
  for `SLOAD` and `SSTORE`, the key is all 512 bits of the operand and the
  value is a whole 64-byte word. `TSTORE` fails in a static call. The state
  test host keeps the transient storage per account, reverts it with a call
  that does not succeed and empties it after every transaction.
- The `MCOPY` (`0x5e`) instruction of
  [EIP-5656](https://eips.ethereum.org/EIPS/eip-5656), which go-qrl has in
  Zond since
  [cyyber/go-qrl@4044cb7](https://github.com/cyyber/go-qrl/commit/4044cb7).
  It copies a memory range to another one, which may overlap it, for 3 gas, 3
  gas for each 64-byte word copied and the expansion of memory to the higher
  of the two ranges. A copy of size 0 does not expand memory, whatever the
  offsets.
- The `CLZ` (`0x1e`) instruction of
  [EIP-7939](https://eips.ethereum.org/EIPS/eip-7939), which go-qrl has in
  Zond since
  [cyyber/go-qrl@416ac52](https://github.com/cyyber/go-qrl/commit/416ac52).
  It replaces the top stack item with the number of its leading zero bits,
  for 5 gas. The count is over the 512-bit word, so it is 512 for zero and,
  for a value below 2^256, 256 more than the count of the EIP.
- Both interpreters now support `SHA3_512` (`0x22`) for FIPS 202 SHA3-512,
  matching [cyyber/go-qrl@5f1b1ead](https://github.com/cyyber/go-qrl/commit/5f1b1ead).
  It pushes all 64 bytes of the digest and charges the same gas as
  `KECCAK512`. Both legacy Keccak instructions keep their existing behavior.
- The `KECCAK512` (`0x21`) instruction of go-qrl's 512-bit state format, which
  go-qrl has in Zond since
  [cyyber/go-qrl@8d15acf](https://github.com/cyyber/go-qrl/commit/8d15acf).
  It takes the offset and the size of a memory range, as `KECCAK256` does, and
  pushes its Keccak-512 hash, which fills the 512-bit word. It costs 60 gas,
  12 gas for each 64-byte word hashed and the expansion of memory.
- Integration tests of `qrvmone-t8n` in `test/integration/t8n`. Each runs the
  tool on a fixture and requires the result and the allocation go-qrl's `t8n`
  wrote for the same input
  ([cyyber/go-qrl@da7c050](https://github.com/cyyber/go-qrl/commit/da7c050)).
  The fixtures are a block with storage above 2^256, logs, a revert, a
  contract creation, an access list and withdrawals, a block with rejected
  transactions, and `BLOCKHASH` with and without the hash of the block. They
  need CMake 3.19. With `QRVMONE_GO_QRL_T8N_TESTDATA` set to the
  `cmd/qrvm/testdata` directory of a go-qrl checkout, the fixtures of go-qrl's
  own `t8n` tests run too.
- `qrvmone-t8n` writes the fields of go-qrl's result that it did not have: the
  `withdrawalsRoot`, and in a receipt the `type`, the `effectiveGasPrice`, the
  logs and the address of a created contract.

### Changed

- `qrvmone-statetest` and `qrvmone-t8n` compute the roots of go-qrl's 512-bit
  state format, so they are the roots go-qrl has for the same state,
  transactions, receipts and withdrawals. A trie node is referred to by the
  64-byte Keccak-512 hash of its RLP, and a node whose RLP is shorter than 64
  bytes is embedded in its parent. The state trie is keyed by the Keccak-512
  hash of the address and holds the 64-byte storage root and Keccak-512 code
  hash of an account. The storage trie is keyed by the Keccak-512 hash of the
  whole 64-byte storage key. The roots were Keccak-256 hashes of tries with
  32-byte paths and node hashes, and the storage trie used the low 32 bytes of
  a key. The expected roots of the unit tests and the post-state root of the
  state test fixture are go-qrl's.
- Fixtures have 64-byte storage keys. A storage key of an allocation has up to
  128 hex characters, where 64 was the limit, and `qrvmone-t8n` writes all 128
  in `--output.alloc`. A storage key of an access list is `0x` and exactly 128
  hex characters, as go-qrl's `common.Hash512`, and is encoded as 64 bytes in
  the transaction. The 64 hex characters of before are an error.
- `qrvmone-t8n` hashes a transaction with Keccak-512, as go-qrl does since
  [cyyber/go-qrl@da7c050](https://github.com/cyyber/go-qrl/commit/da7c050).
  The `transactionHash` of a receipt and of a log and the `hash` of a rejected
  transaction are 64 bytes, and so is the `hash` a transaction of
  `--input.txs` may come with, which is checked. It was a Keccak-256 hash,
  printed with 32 zero bytes in front.
- `qrvmone-statetest` and `qrvmone-t8n` take the three bits a log address or
  a topic sets in the logs bloom from its Keccak-512 hash, as go-qrl does.
  They were taken from its Keccak-256 hash. The `logsBloom` of a receipt and
  of the result change with it, and so does the receipts root, which commits
  to the bloom of every receipt. The filter is still 2048 bits, and the hash
  of the logs is still Keccak-256.
- `qrvmone-t8n` prints the `logsHash` as 32 bytes, which is what a Keccak-256
  hash is in go-qrl. It had 32 zero bytes in front.
- `qrvmone-t8n` takes 1 for `--state.chainid` when it is not given, as go-qrl's
  `t8n` does. It took 0, which gave every transaction another hash than in
  go-qrl. `CHAINID` pushes that chain id: the state test host pushed 1 whatever
  the chain id was. A state test has no chain id and still gets 1.
- `qrvmone-t8n` leaves `rejected` out of the result when no transaction is
  rejected, and has no `root` in a receipt, as go-qrl's `t8n`. The
  `transactionIndex` of a receipt counts the transactions that are in the
  block, not the rejected ones.
- `qrvmone-t8n` exits with code 4 when a transaction asks, with `BLOCKHASH`,
  for the hash of a block that the `blockHashes` of the environment do not
  have, and writes no output, as go-qrl's `t8n` does. It gave the block the
  hash go-qrl's state tests make up, which is what `qrvmone-statetest` gives
  every block.
- `qrvmone-t8n` fails when `--input.txs` is not a JSON array of transactions.
  It skipped the transactions without an error, which is what happened to the
  RLP form go-qrl's `t8n` also reads, a JSON string.
- The fixture loader takes what go-qrl takes. An account of an allocation needs
  a `balance` only: without `nonce`, `code` or `storage` it has none. An
  environment with `parentBaseFee` needs no `parentGasUsed` and
  `parentGasLimit`: they are zero when not given, which leaves the base fee of
  the parent. A parent that used gas needs a gas limit of at least 2, and is an
  error without one, as in go-qrl's `t8n` since
  [cyyber/go-qrl@102041d](https://github.com/cyyber/go-qrl/commit/102041d). A
  withdrawal needs its `index` and `validatorIndex`, which are in the
  withdrawals root. A transaction may have `"to": null` for a contract
  creation, which is how go-qrl writes one, and a `chainId` above 255.

- `SLOAD`, `SSTORE`, `TLOAD` and `TSTORE` use all 512 bits of the slot operand
  as the key, as go-qrl does since
  [cyyber/go-qrl@8d15acf](https://github.com/cyyber/go-qrl/commit/8d15acf).
  `SLOAD` and `SSTORE` used the low 256 bits, so `2^256 + 5` was the slot `5`.
  Operands that differ above bit 255 now address two slots, and the Host gets
  the whole 64-byte key. For `SLOAD` and `SSTORE` each of the two slots has
  its own access status: the first access to a slot is cold unless the access
  list of the transaction has warmed it, whether or not the other slot is
  warm. `TLOAD` and `TSTORE` have no cold access. The state test host warms
  the storage keys of an access list as they are, without clearing their
  upper half.
- `CREATE2` charges 12 gas for each 64-byte word of init code for hashing it,
  the price of `KECCAK512`, where it charged 6. With the 2 gas of
  [EIP-3860](https://eips.ethereum.org/EIPS/eip-3860) a word of init code
  costs 14 gas, as in go-qrl's `gasCreate2Eip3860`.
- The state test host reports the Keccak-512 hash of an account's code to
  `EXTCODEHASH`, a 64-byte value, and derives the address of a `CREATE2` from
  the 64-byte Keccak-512 hash of the init code, as go-qrl's
  `crypto.CreateAddress2` does. Both were Keccak-256 hashes.
- A block hash is the Keccak-512 hash of the block header, 64 bytes, as in
  go-qrl since
  [cyyber/go-qrl@1b8d476](https://github.com/cyyber/go-qrl/commit/1b8d476).
  `BLOCKHASH` already pushed the 64 bytes the Host reports, so the VM is as it
  was; the state test host is not. It read no block hashes and reported zero
  for every block. Now `qrvmone-t8n` reads the `blockHashes` of the
  environment as go-qrl's `t8n` does, a block number to `0x` and exactly 128
  hex characters, so the 32-byte hashes of before are an error.
  `qrvmone-statetest` gives every block the hash go-qrl's state tests make up,
  the Keccak-512 hash of its number in decimal. It does not read `blockHashes`:
  the environment of a state test has none in go-qrl.
- QRVMC is updated to the revision after 3.0.0 that has the Host methods of
  the transient storage, `get_transient_storage` and `set_transient_storage`,
  which `TLOAD` and `TSTORE` call. A Host has to be built against these
  headers: the QRVMC ABI version is still 3, so the loader does not reject one
  built against QRVMC 3.0.0, whose interface table ends before the two
  methods. The update also brings the `MockedHost` that `qrvmone-conformance`
  runs on to the always-warm addresses of go-qrl, `0x01` to `0x08`, and
  `MCOPY`, `CLZ` and `KECCAK512` to the instruction tables of QRVMC, which
  the unit tests compare with the ones of qrvmone.
- The `expmod` precompile (`0x05`) of the state test host is priced by
  [EIP-7883](https://eips.ethereum.org/EIPS/eip-7883) and bounded by
  [EIP-7823](https://eips.ethereum.org/EIPS/eip-7823), as go-qrl's `bigModExp`
  is since [cyyber/go-qrl@6392e39](https://github.com/cyyber/go-qrl/commit/6392e39).
  The minimum cost is 500 gas, the multiplication complexity is 16 for a base
  and modulus of up to 32 bytes and `2 * words^2` above, every exponent byte
  over 32 counts for 16 iterations, and the result is no longer divided by 3.
  A call with a base, exponent or modulus length over 1024 bytes fails and
  burns all its gas. As in go-qrl the change is not gated by a revision.

### Fixed

- In a block of more than one transaction, `qrvmone-t8n` starts every
  transaction with all accounts and storage slots cold, and with the values
  the storage has then as the original values. It kept both from the
  transactions before, so a slot one of them had touched cost 2100 gas less to
  access and `SSTORE` was priced against the value from the start of the
  block. State tests run one transaction and were not affected.
- The receipts root is over the gas used in the block up to each transaction,
  which is what a receipt holds. It was over the gas of the transaction alone,
  so the root was wrong from the second receipt on.
- `qrvmone-t8n` writes the status of a receipt. It was `0x1` for every
  transaction, also one that failed.
- A withdrawal of nothing to an address without an account does not leave an
  empty account in the state. Empty accounts were deleted before the
  withdrawals were applied.
- A transaction from an address without an account is rejected for its
  balance. `qrvmone-t8n` crashed on it.
- `--output.body` of `qrvmone-t8n` is the RLP list go-qrl's `t8n` writes, in
  which a transaction is a byte string of its type and its RLP, and is written
  as a JSON string. The transactions were put in the list without that string
  around them, and the file had no quotes, so go-qrl could not read it. The
  body has all transactions of the input, as go-qrl's, not only the ones in
  the block.
- The precompile table of the state test host is indexed by the precompile
  address. It had been one entry short since the precompile at `0x03` was
  removed, so every address from `0x03` up got the pricing and execution of
  the next one (`0x04` was charged as `expmod`, `0x05` as `ecadd`) and a call
  to `0x08` or `0x09` went through a null table entry.
- The precompiles of the state test host are the ones of go-qrl
  (`vm.PrecompiledContractsZond`), with its gas costs and output sizes:
  `depositroot` (`0x01`), `sha256` (`0x02`), `mldsa87Verify` (`0x03`),
  `identity` (`0x04`), `expmod` (`0x05`), `shake256` (`0x06`), `xmssVerify`
  (`0x07`) and `sha512` (`0x08`), which go-qrl has since
  [cyyber/go-qrl@2262b29](https://github.com/cyyber/go-qrl/commit/2262b29).
  The host had `ecadd`, `ecmul` and `ecpairing` at `0x06` to `0x08` and
  nothing at `0x03`. `depositroot` costs 18000 gas, not 19992, and returns
  the 64-byte root go-qrl computes since the same commit. The input of
  `sha256` and `identity` is priced per 64-byte word, as in go-qrl, not per
  32 bytes. Only `identity` is executed: a call to another precompile is
  charged and then fails, as before.
  The recorded results in `test/state/precompiles_stub.json` are cut down to
  the two precompiles that are the same as before, `sha256` and `expmod`:
  the others were results of the precompiles the addresses used to have.
- The state test host reports as always warm the addresses go-qrl puts in the
  access list of every transaction, the ones of its precompiles, `0x01` to
  `0x08`. It did so for `0x09` too, where go-qrl has no precompile, which
  made the first access to it 2500 gas cheaper than in go-qrl.
- `qrvmone-conformance` starts every vector with the coinbase, the zero
  address there, already warm, as go-qrl's runner does: go-qrl puts the
  coinbase in the access list of every transaction. The first access to the
  zero address cost 2500 gas more than in go-qrl.
- Precompile output is not limited to 256 bytes any more. The `identity`
  precompile wrote past a 256-byte stack buffer for longer inputs in builds
  without assertions, and failed an assertion otherwise.

## [0.13.0] — 2026-11-13

### Added

- `qrvmone-conformance`, a runner for the go-qrl VM conformance corpus
  (`core/vm/conformance` in go-qrl). It reads vectors as tab separated lines on
  stdin and prints return data, error class and gas used, so go-qrl's
  `TestGoVMMatchesQrvmone` (driven by `hack/vm-conformance.sh` there) can
  compare both runtimes vector by vector. Built with `QRVMONE_TESTING=ON`.
  From [cyyber/qrvmone#9](https://github.com/cyyber/qrvmone/pull/9).

### Changed

- `README.md` rewritten for qrvmone and go-qrl. It drops the gzond plugin
  instructions (go-qrl runs its own VM and has no QRVMC loader), the Docker Hub
  image that was never published, the `qrvm-test` tool that does not exist
  (the QRVMC compliance tool is `qrvmc-vmtester`), the CI and coverage badges
  of the upstream project and the broken link references. It describes the
  QRVM's differences from the EVM, the tools built with `QRVMONE_TESTING=ON`,
  how hyperion and go-qrl consume qrvmone, and the go-qrl conformance check.

### Fixed

- `SLOAD` and `SSTORE` key contract storage by the low 256 bits of the
  64-byte stack operand, matching go-qrl, which keys state storage by 32-byte
  hashes. The upper 32 bytes of the key are zeroed before it reaches the
  host's `get_storage`, `set_storage` and `access_storage`, so operands that
  differ only above bit 255 address the same slot and share its warm or cold
  status. The QRVMC host ABI (`qrvmc_bytes64` key) is unchanged. Resolves the
  qrvmone side of [theQRL/go-qrl#119](https://github.com/theQRL/go-qrl/issues/119);
  the new unit tests use the same bytecode as the go-qrl conformance vectors
  from [cyyber/go-qrl#214](https://github.com/cyyber/go-qrl/pull/214).
  The state test host warms transaction access-list storage keys under the
  same folded key.
- `CREATE2` address derivation in the state test host embeds the 32-byte
  keccak256 digest of the init code, as go-qrl's `crypto.CreateAddress2`
  does, instead of the 64-byte container holding it (Ciphsure QRVM-1).
  Expected addresses in `state_new_account_address_test.cpp` were recomputed
  with go-qrl, and go-qrl's own `TestNewContractAddress` vectors were added.
- The state and storage tries are keyed by the 32-byte keccak256 digest, as
  go-qrl's secure trie is, and the storage trie hashes the 32-byte storage
  key rather than its 64-byte container (Ciphsure QRVM-12). State roots now
  match go-qrl: the expected roots in `state_mpt_hash_test.cpp` were
  recomputed with go-qrl's trie package, and the post-state root of the
  statetest integration fixture is the one go-qrl's `qrvm statetest`
  reports for it.
- The state test transaction RLP matches go-qrl's `DynamicFeeTx` wire
  encoding: access-list storage keys are encoded as 32-byte strings, the
  transaction carries go-qrl's 3-byte `descriptor` and `extraParams` fields
  (read from JSON under those names, descriptor empty or 3 bytes), and the
  tail is `descriptor, extraParams, signature, publicKey`. Transaction hashes
  and `qrvmone-t8n`'s `txRoot` now agree with go-qrl; expected values in
  `state_rlp_test.cpp` and `state_mpt_hash_test.cpp` were recomputed with
  go-qrl's encoder, and vectors with ML-DSA-87 sized signature and public key
  were added.
- The state test loader requires addresses in JSON to be `Q` followed by
  exactly 128 hex characters, as go-qrl's `common.Address` parsing does,
  instead of left-padding shorter forms or reading an empty string as the
  zero address. An empty `to` still denotes contract creation. The
  statetest integration fixture
  and the benchmark fixtures under `test/qrvm-benchmarks` were rewritten with
  full-length addresses, so go-qrl's `qrvm statetest` loads the integration
  fixture unchanged and passes it.
- `qrvmone-t8n` writes allocation addresses, and a receipt's
  `contractAddress`, as `Q` followed by 128 hex characters instead of `0x`
  hex, so its `--output.alloc` can be fed back as `--input.alloc`. The
  export lives in `export_state()` in the state test utilities and has a
  round-trip test.
- Storage keys in JSON are 32 bytes, as in go-qrl. The state test loader
  takes an allocation storage key as go-qrl's `storageJSON` does (optional
  `0x`, at most 64 hex characters, left-padded) and an access-list storage
  key as go-qrl's `common.Hash` does (`0x` or `0X` and exactly 64 hex
  characters), so no allocation can hold a slot that `SLOAD`, which
  addresses storage by the low 256 bits, cannot read, and the state trie
  never sees two keys on one path. As in go-qrl, an allocation key takes
  only a lowercase `0x` prefix and an even number of hex digits; malformed
  keys of either kind are rejected with a message instead of failing inside
  the decoder. `export_state()` writes storage keys as 32-byte hex.

## [0.12.1] — 2026-10-25

### Fixed

- Configures with CMake 4 on a machine without a populated Hunter cache:
  `cmake/cable/HunterGate.cmake` now generates its download project with
  `cmake_minimum_required(VERSION 3.10)` instead of 3.2, as in
  [cpp-pm/gate#18](https://github.com/cpp-pm/gate/pull/18).

## [0.12.0] — 2026-10-25

### Breaking changes

- Built against QRVMC 3.0.0, ABI version 3, where Zond is revision 0. Hosts need QRVMC 3 headers.

### Fixed

- `execute()` returns `QRVMC_REJECTED` for a revision above
  `QRVMC_MAX_REVISION` instead of indexing the per-revision instruction and
  gas tables past their end. A host built against QRVMC headers from before
  Zond became revision `0` passes `1`, which previously read out of bounds
  silently.
- Byte strings use QRVMC's `qrvmc::bytes` and `qrvmc::bytes_view`, so with a
  QRVMC that provides `byte_traits` the build no longer relies on
  `std::char_traits<uint8_t>`, which libc++ 19 and later deprecate.
- Test builds configure with CMake 4: Hunter's CLI11 and nlohmann_json
  packages are built with `CMAKE_POLICY_VERSION_MINIMUM=3.5`.

## [0.11.0] — 2026-04-23

### Breaking changes

Release aligned to the QRVMC v2.0.0 ABI, which widens the VM word to
512 bits and the QRL address to 64 bytes for the Zond network.

- Stack slot is now `uint512` (512-bit big-endian integers on the
  interpreter stack).
- `qrvmc_bytes32` is 64 bytes wide (wire-level value for SSTORE/SLOAD
  values, log topics, `qrvmc_message.create2_salt`, block/transaction
  context fields).
- `qrvmc_address` is 64 bytes wide (ML-DSA-87 QRL address layout).
- New opcodes `PUSH33`..`PUSH64` at `0x80`..`0x9f`.
- `DUP1`..`DUP16` shifted from `0x80`..`0x8f` to `0xa0`..`0xaf`.
- `SWAP1`..`SWAP16` shifted from `0x90`..`0x9f` to `0xb0`..`0xbf`.
- `LOG0`..`LOG4` shifted from `0xa0`..`0xa4` to `0xc0`..`0xc4`.
- `MLOAD`/`MSTORE` now read/write 64 bytes per word.
- `CALLDATALOAD` reads 64 bytes and zero-pads on short input.
- `BYTE`/`SIGNEXTEND` index 64-byte words (valid range 0..63).
- Generic `addmod`/`mulmod` implementations for `uint512` operands
  (intx only provides native `uint256` specialisations).

### Fixed

- `CREATE2` salt default widened from `uint256{}` to `uint512{}` to
  match the widened stack slot and avoid a mixed-width ternary that
  could silently drop the upper 256 bits if intx conversion rules
  ever shift.
- Dead `load_uint<T>` helper removed; it incorrectly narrowed any
  `qrvmc_bytes32` source via `intx::be::load<uint256>`, which would
  drop the upper 32 bytes of the new 64-byte values.

### Notes

- `QRVMONE_TESTING=ON` requires the `qrvmc-vmtester` tool, which is
  not installed by the bundled qrvmc package. Ship tests stay off in
  release builds until that dependency is resolved.

[Unreleased]: https://github.com/theQRL/qrvmone/compare/v0.13.0...HEAD
[0.13.0]: https://github.com/theQRL/qrvmone/releases/tag/v0.13.0
[0.12.1]: https://github.com/theQRL/qrvmone/releases/tag/v0.12.1
[0.12.0]: https://github.com/theQRL/qrvmone/releases/tag/v0.12.0
[0.11.0]: https://github.com/theQRL/qrvmone/releases/tag/v0.11.0

[Keep a Changelog]: https://keepachangelog.com
[Semantic Versioning]: https://semver.org

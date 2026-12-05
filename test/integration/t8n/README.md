# qrvmone-t8n integration tests

Each test runs `qrvmone-t8n` on a fixture and compares what it writes with what
go-qrl's `t8n` (`qrvm t8n`, in `cmd/qrvm` of go-qrl) wrote for the same
allocation, environment and signed transactions. `t8n_check.cmake` does the
comparison: the result must be equal as JSON and the allocations must hold the
same accounts. It lists the exceptions.

The tests need CMake 3.19 or newer. They are left out with an older one.

## Fixtures

The expected outputs are from go-qrl at
[cyyber/go-qrl@da7c050](https://github.com/cyyber/go-qrl/commit/da7c050).
Those of `prevrandao` are from
[cyyber/go-qrl@706988a](https://github.com/cyyber/go-qrl/commit/706988a), in
which `prevRandao` is 64 bytes: the one at `da7c050` does not read a
`currentRandom` above 2^256.
The logs bloom and the receipts root of `block` are from a go-qrl that takes
the bits of the bloom from Keccak-512 hashes, which those two commits do not
do yet.

| Fixture | What it covers |
|---|---|
| `block` | A block of eight transactions and three withdrawals. A storage slot above 2^256 is written by three transactions in a row, so each finds it cold and with the value of the one before as its original value. There are logs with 64-byte topics, a transaction that reverts, a contract creation, an access list with 64-byte storage keys, a refund, and a withdrawal of nothing to an address without an account. The base fee comes from the parent block. |
| `rejected` | Seven transactions, five of which both tools reject: for the balance, the fee cap, the tip, the gas limit of the block and the intrinsic gas. The environment has `parentBaseFee` alone and the accounts have no `code`. |
| `blockhash` | `BLOCKHASH` of a block the environment has the hash of. The body go-qrl writes is compared too. With `env_missing.json` the environment has no hash of that block and both tools exit with code 4. |
| `prevrandao` | `PREVRANDAO` of an environment whose `currentRandom` is above 2^256. go-qrl's `prevRandao` is 64 bytes and the contract stores all of them. |

A fixture has these files:

- `alloc.json` and `env.json`, the input of both tools.
- `txs.json`, the transactions unsigned, with the seeds go-qrl signs them with.
  `qrvmone-t8n` does not read it: it does not sign.
- `signed_txs.json`, the same transactions signed, each with its signature,
  public key, hash and sender. It is the `--input.txs` of `qrvmone-t8n`, and
  go-qrl's `t8n` reads it too.
- `exp.json`, the result and the allocation go-qrl's `t8n` wrote.

### Regenerating a fixture

go-qrl signs with ML-DSA-87 in its hedged mode, so signing `txs.json` again
gives other signatures and other transaction hashes. `signed_txs.json` and
`exp.json` have to be replaced together, from one run:

1. Run go-qrl's `t8n` on `alloc.json`, `env.json` and `txs.json` with
   `--output.result stdout --output.alloc stdout --output.body stdout`. The
   result and the allocation are `exp.json`.
2. Write the transactions of the body as JSON, each with its sender, as
   `signedTxsJSON` in go-qrl's `cmd/qrvm/regen_test.go` does. That is
   `signed_txs.json`.

For `blockhash`, `exp.json` keeps the body as well.

## go-qrl's own fixtures

go-qrl has fixtures of its own `t8n` tests in `cmd/qrvm/testdata`, with the
transactions of some of them in their signed form. To run them on
`qrvmone-t8n` too, configure with the path of that directory in a go-qrl
checkout, build the tool and run the tests:

```bash
cmake -S . -B build -DQRVMONE_TESTING=ON \
    -DQRVMONE_GO_QRL_T8N_TESTDATA=/path/to/go-qrl/cmd/qrvm/testdata
cmake --build build --target qrvmone-t8n
(cd build && ctest -R integration/t8n)
```

This adds the tests `go-qrl/1`, `go-qrl/3`, `go-qrl/24`, `go-qrl/25` and
`go-qrl/26`, which expect the `exp.json` of each directory, and `go-qrl/4`,
which expects exit code 4.

Where the checkout has `25/env-missingparentgaslimit.json`, which go-qrl has
since [cyyber/go-qrl@102041d](https://github.com/cyyber/go-qrl/commit/102041d),
it also adds `go-qrl/25/missing_parent_gas_limit`. The parent block of that
environment used gas and has no gas limit, so there is no base fee to compute
from it. Both tools refuse it: go-qrl's `t8n` with exit code 3, its code for a
configuration error, and `qrvmone-t8n` with exit code 1, the one it has for
every error of its input.

# qrvmone: Fast Quantum Resistant Virtual Machine implementation
# SPDX-License-Identifier: Apache-2.0

# Integration tests for qrvmone-t8n.
#
# Each runs the tool on a fixture and compares what it writes with what go-qrl's t8n
# (cmd/qrvm) wrote for the same allocation, environment and signed transactions.
# See README.md for the fixtures and t8n_check.cmake for the comparison.

if(CMAKE_VERSION VERSION_LESS 3.19)
    message(STATUS "The qrvmone-t8n integration tests need CMake 3.19 and are left out")
    return()
endif()

set(PREFIX ${PREFIX}/t8n)

# Adds a test of qrvmone-t8n on the given input files. What follows them is either
# EXPECTED and the output of go-qrl's t8n, or EXPECT_EXIT_CODE and the exit code of a
# failure, which EXPECT_ERROR and a regular expression for the error may follow.
function(add_t8n_test NAME ALLOC_FILE ENV_FILE TXS_FILE EXPECTATION VALUE)
    set(expectations -D${EXPECTATION}=${VALUE})
    if(ARGC GREATER 6)
        if(NOT ARGC EQUAL 8 OR NOT ARGV6 STREQUAL "EXPECT_ERROR")
            message(FATAL_ERROR "add_t8n_test(${NAME}): unknown arguments: ${ARGN}")
        endif()
        list(APPEND expectations -DEXPECT_ERROR=${ARGV7})
    endif()
    add_test(
        NAME ${PREFIX}/${NAME}
        COMMAND ${CMAKE_COMMAND}
            -DT8N=$<TARGET_FILE:qrvmone-t8n>
            -DALLOC_FILE=${ALLOC_FILE} -DENV_FILE=${ENV_FILE} -DTXS_FILE=${TXS_FILE}
            -DOUT_DIR=${CMAKE_CURRENT_BINARY_DIR}/out/${NAME}
            ${expectations}
            -P ${CMAKE_CURRENT_SOURCE_DIR}/t8n_check.cmake
    )
endfunction()

# The fixtures of this directory.
set(DIR ${CMAKE_CURRENT_SOURCE_DIR})
add_t8n_test(block
    ${DIR}/block/alloc.json ${DIR}/block/env.json ${DIR}/block/signed_txs.json
    EXPECTED ${DIR}/block/exp.json)
add_t8n_test(rejected
    ${DIR}/rejected/alloc.json ${DIR}/rejected/env.json ${DIR}/rejected/signed_txs.json
    EXPECTED ${DIR}/rejected/exp.json)
add_t8n_test(blockhash
    ${DIR}/blockhash/alloc.json ${DIR}/blockhash/env.json ${DIR}/blockhash/signed_txs.json
    EXPECTED ${DIR}/blockhash/exp.json)
add_t8n_test(blockhash_missing
    ${DIR}/blockhash/alloc.json ${DIR}/blockhash/env_missing.json ${DIR}/blockhash/signed_txs.json
    EXPECT_EXIT_CODE 4)
add_t8n_test(prevrandao
    ${DIR}/prevrandao/alloc.json ${DIR}/prevrandao/env.json ${DIR}/prevrandao/signed_txs.json
    EXPECTED ${DIR}/prevrandao/exp.json)

# The fixtures of go-qrl's own t8n tests, read from a checkout of go-qrl.
set(QRVMONE_GO_QRL_T8N_TESTDATA "" CACHE PATH
    "The cmd/qrvm/testdata directory of a go-qrl checkout, to run its t8n fixtures on qrvmone-t8n too")
if(QRVMONE_GO_QRL_T8N_TESTDATA)
    set(DIR ${QRVMONE_GO_QRL_T8N_TESTDATA})
    if(NOT EXISTS ${DIR}/1/signed_txs.json)
        message(FATAL_ERROR "QRVMONE_GO_QRL_T8N_TESTDATA: no go-qrl t8n fixtures with signed transactions in ${DIR}")
    endif()

    # The fixtures whose transactions go-qrl has in their signed form too.
    foreach(N 1 3 24 25)
        add_t8n_test(go-qrl/${N}
            ${DIR}/${N}/alloc.json ${DIR}/${N}/env.json ${DIR}/${N}/signed_txs.json
            EXPECTED ${DIR}/${N}/exp.json)
    endforeach()

    # No transactions, and a withdrawal.
    add_t8n_test(go-qrl/26
        ${DIR}/26/alloc.json ${DIR}/26/env.json ${DIR}/26/txs.json
        EXPECTED ${DIR}/26/exp.json)

    # BLOCKHASH of a block the environment has no hash of. The transaction is the one of
    # testdata/3, to a contract that asks for another block.
    add_t8n_test(go-qrl/4
        ${DIR}/4/alloc.json ${DIR}/4/env.json ${DIR}/3/signed_txs.json
        EXPECT_EXIT_CODE 4)

    # A parent block that used gas and has no gas limit: there is no base fee to compute
    # from it. go-qrl's t8n refuses the environment with its exit code for a configuration
    # error, 3. qrvmone-t8n refuses it as well, with the exit code it has for every error
    # of its input. A checkout from before go-qrl had the fixture is without the test.
    if(EXISTS ${DIR}/25/env-missingparentgaslimit.json)
        add_t8n_test(go-qrl/25/missing_parent_gas_limit
            ${DIR}/25/alloc.json ${DIR}/25/env-missingparentgaslimit.json ${DIR}/25/signed_txs.json
            EXPECT_EXIT_CODE 1 EXPECT_ERROR "parentGasUsed needs a parentGasLimit")
    endif()
endif()

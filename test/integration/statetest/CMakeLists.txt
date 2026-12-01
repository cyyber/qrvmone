# qrvmone: Fast Quantum Resistant Virtual Machine implementation
# Copyright 2022 The zvmone Authors.
# SPDX-License-Identifier: Apache-2.0

# Integration tests for qrvmone-statetest.

set(PREFIX ${PREFIX}/statetest)
set(TESTS1 ${CMAKE_CURRENT_SOURCE_DIR}/tests1)
set(TESTS2 ${CMAKE_CURRENT_SOURCE_DIR}/tests2)

add_test(
    NAME ${PREFIX}/no_arguments
    COMMAND qrvmone-statetest
)
set_tests_properties(
    ${PREFIX}/no_arguments PROPERTIES
    PASS_REGULAR_EXPRESSION "path is required"
)

add_test(
    NAME ${PREFIX}/tests1_list
    COMMAND qrvmone-statetest ${TESTS1} --gtest_list_tests
)
set_tests_properties(
    ${PREFIX}/tests1_list PROPERTIES
    PASS_REGULAR_EXPRESSION [[
B\.
  T
SuiteA\.
  test1
  test2
]]
)

add_test(
    NAME ${PREFIX}/single_file_list
    COMMAND qrvmone-statetest ${TESTS1}/SuiteA/test1.json --gtest_list_tests
)
set_tests_properties(
    ${PREFIX}/single_file_list PROPERTIES
    PASS_REGULAR_EXPRESSION [[
.*test/integration/statetest/tests1/SuiteA\.
  test1
]]
)

add_test(
    NAME ${PREFIX}/multiple_args_list
    COMMAND qrvmone-statetest ${TESTS1} ${TESTS2} ${TESTS1}/B/T.json ${TESTS1}/SuiteA --gtest_list_tests
)
set_tests_properties(
    ${PREFIX}/multiple_args_list PROPERTIES
    PASS_REGULAR_EXPRESSION [[
B\.
  T
SuiteA\.
  test1
  test2
  test1
.*test/integration/statetest/tests1/B\.
  T
\.
  test1
  test2
]]
)

add_test(
    NAME ${PREFIX}/invalid_path
    COMMAND qrvmone-statetest invalid.json
)
set_tests_properties(
    ${PREFIX}/invalid_path PROPERTIES
    PASS_REGULAR_EXPRESSION "path: Path does not exist: invalid\\.json"
)

# A state test whose environment has "blockHashes", which is of the environment of t8n.
# The expected post-state root is the one go-qrl's `qrvm statetest` has for the file: it
# does not read them, and BLOCKHASH pushes the made-up hash of the block.
add_test(
    NAME ${PREFIX}/blockhash
    COMMAND qrvmone-statetest ${CMAKE_CURRENT_SOURCE_DIR}/blockhash/blockhash.json
)
set_tests_properties(
    ${PREFIX}/blockhash PROPERTIES
    PASS_REGULAR_EXPRESSION [=[\[  PASSED  \] 1 test]=]
)

add_test(
    NAME ${PREFIX}/trace
    COMMAND qrvmone-statetest ${TESTS1}/SuiteA/test1.json --trace
)
set_tests_properties(
    ${PREFIX}/trace PROPERTIES
    PASS_REGULAR_EXPRESSION [=[\{"pc":4,"op":1,"opName":"ADD","gas":0x5c872,"stack":\["0x1","0x1"\],"memorySize":0\}]=]
)

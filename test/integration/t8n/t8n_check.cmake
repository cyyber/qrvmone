# qrvmone: Fast Quantum Resistant Virtual Machine implementation
# SPDX-License-Identifier: Apache-2.0

# Runs qrvmone-t8n on an allocation, an environment and signed transactions, and compares
# what it writes with what go-qrl's t8n (cmd/qrvm) wrote for the same input.
#
# Run with cmake -P and these variables:
#   T8N               the qrvmone-t8n executable
#   ALLOC_FILE, ENV_FILE, TXS_FILE
#                     the files for --input.alloc, --input.env and --input.txs
#   OUT_DIR           a directory for the output, emptied first
#   EXPECTED          the output of go-qrl's t8n, a JSON object with "result" and "alloc",
#                     and "body" if the body is to be compared too
#   EXPECT_EXIT_CODE  instead of EXPECTED: the exit code qrvmone-t8n must fail with, after
#                     which it must have written nothing
#   EXPECT_ERROR      with EXPECT_EXIT_CODE: a regular expression that what the tool prints
#                     as the error must match
#
# The result must be equal to go-qrl's as JSON, with these exceptions. Hex digits are compared
# without their case: go-qrl writes an address in mixed case. Of the rejected transactions
# only the indexes are compared: the text of an error is each tool's own, and qrvmone adds
# the hash of the transaction. The allocations must hold the same accounts: go-qrl leaves
# out a zero nonce, empty code and empty storage, which qrvmone writes.

cmake_minimum_required(VERSION 3.19)  # string(JSON)

foreach(var T8N ALLOC_FILE ENV_FILE TXS_FILE OUT_DIR)
    if(NOT DEFINED ${var})
        message(FATAL_ERROR "${var} is not set")
    endif()
endforeach()

file(REMOVE_RECURSE "${OUT_DIR}")
file(MAKE_DIRECTORY "${OUT_DIR}")

execute_process(
    COMMAND "${T8N}" --state.fork Zond
        --input.alloc "${ALLOC_FILE}" --input.env "${ENV_FILE}" --input.txs "${TXS_FILE}"
        --output.basedir "${OUT_DIR}"
        --output.result result.json --output.alloc alloc.json --output.body body.json
    RESULT_VARIABLE exit_code
    ERROR_VARIABLE stderr
)

if(DEFINED EXPECT_EXIT_CODE)
    if(NOT exit_code STREQUAL EXPECT_EXIT_CODE)
        message(FATAL_ERROR "exit code ${exit_code}, expected ${EXPECT_EXIT_CODE}: ${stderr}")
    endif()
    file(GLOB written "${OUT_DIR}/*")
    if(written)
        message(FATAL_ERROR "output written although the run failed: ${written}")
    endif()
    if(DEFINED EXPECT_ERROR AND NOT stderr MATCHES "${EXPECT_ERROR}")
        message(FATAL_ERROR "the error does not match \"${EXPECT_ERROR}\": ${stderr}")
    endif()
    message(STATUS "failed with exit code ${exit_code} as expected: ${stderr}")
    return()
endif()

if(NOT exit_code STREQUAL "0")
    message(FATAL_ERROR "qrvmone-t8n failed with exit code ${exit_code}: ${stderr}")
endif()

# Reads a JSON file with its letters in lower case.
function(read_json out_var path)
    file(READ "${path}" content)
    string(TOLOWER "${content}" content)
    set(${out_var} "${content}" PARENT_SCOPE)
endfunction()

# Gets a member of a JSON object, or the default where the object has none.
function(json_member out_var json name default)
    string(JSON value ERROR_VARIABLE error GET "${json}" "${name}")
    if(error)
        set(value "${default}")
    endif()
    set(${out_var} "${value}" PARENT_SCOPE)
endfunction()

# Notes a difference. They are all reported at the end.
function(fail message)
    set_property(GLOBAL APPEND PROPERTY T8N_FAILURES "${message}")
endfunction()

# Notes the places where the member or the element `key` of two JSON objects or arrays
# differs: `want_json` is go-qrl's and `have_json` is qrvmone's.
function(diff_member path want_json have_json key)
    string(JSON want_type ERROR_VARIABLE want_error TYPE "${want_json}" "${key}")
    string(JSON have_type ERROR_VARIABLE have_error TYPE "${have_json}" "${key}")
    if(want_error AND have_error)
        return()
    elseif(want_error)
        fail("${path}: not in go-qrl's")
        return()
    elseif(have_error)
        fail("${path}: in go-qrl's only")
        return()
    endif()

    string(JSON want GET "${want_json}" "${key}")
    string(JSON have GET "${have_json}" "${key}")
    string(COMPARE EQUAL "${want_type}" "${have_type}" same_type)
    if(same_type AND want_type MATCHES "^(OBJECT|ARRAY)$")
        string(JSON equal EQUAL "${want}" "${have}")
        if(NOT equal)
            diff_json("${path}" "${want}" "${have}" ${want_type})
        endif()
        return()
    endif()
    # A string comes without its quotes here, so the two are compared as text.
    string(COMPARE EQUAL "${want}" "${have}" equal)
    if(NOT (same_type AND equal))
        fail("${path}:\n    qrvmone: ${have_type} ${have}\n    go-qrl:  ${want_type} ${want}")
    endif()
endfunction()

# Notes the places where two JSON values of the same type, OBJECT or ARRAY, differ.
function(diff_json path want have type)
    string(JSON want_count LENGTH "${want}")
    string(JSON have_count LENGTH "${have}")
    if(type STREQUAL "ARRAY")
        if(NOT have_count EQUAL want_count)
            fail("${path}: ${have_count} elements, go-qrl: ${want_count}")
        elseif(want_count GREATER 0)
            math(EXPR last "${want_count} - 1")
            foreach(i RANGE ${last})
                diff_member("${path}[${i}]" "${want}" "${have}" ${i})
            endforeach()
        endif()
        return()
    endif()

    set(names "")
    foreach(json_count IN ITEMS "want=${want_count}" "have=${have_count}")
        string(REPLACE "=" ";" json_count "${json_count}")
        list(GET json_count 0 which)
        list(GET json_count 1 count)
        if(count GREATER 0)
            math(EXPR last "${count} - 1")
            foreach(i RANGE ${last})
                string(JSON name MEMBER "${${which}}" ${i})
                list(APPEND names "${name}")
            endforeach()
        endif()
    endforeach()
    list(REMOVE_DUPLICATES names)
    foreach(name IN LISTS names)
        diff_member("${path}.${name}" "${want}" "${have}" "${name}")
    endforeach()
endfunction()

# Gets the indexes of the rejected transactions of a result, and the result without them.
function(split_rejected out_indexes out_rest result)
    set(indexes "")
    string(JSON count ERROR_VARIABLE error LENGTH "${result}" rejected)
    if(NOT error)
        if(count GREATER 0)
            math(EXPR last "${count} - 1")
            foreach(i RANGE ${last})
                string(JSON index GET "${result}" rejected ${i} index)
                list(APPEND indexes ${index})
            endforeach()
        endif()
        string(JSON result REMOVE "${result}" rejected)
    endif()
    set(${out_indexes} "${indexes}" PARENT_SCOPE)
    set(${out_rest} "${result}" PARENT_SCOPE)
endfunction()

read_json(expected "${EXPECTED}")
read_json(result "${OUT_DIR}/result.json")
read_json(alloc "${OUT_DIR}/alloc.json")
string(JSON expected_result GET "${expected}" result)
string(JSON expected_alloc GET "${expected}" alloc)

# The result.
split_rejected(expected_rejected expected_result "${expected_result}")
split_rejected(rejected result "${result}")
if(NOT rejected STREQUAL expected_rejected)
    fail("rejected transactions: [${rejected}], go-qrl: [${expected_rejected}]")
endif()

string(JSON equal EQUAL "${expected_result}" "${result}")
if(NOT equal)
    diff_json("result" "${expected_result}" "${result}" OBJECT)
    get_property(failures GLOBAL PROPERTY T8N_FAILURES)
    if(NOT failures)
        fail("the results differ")
    endif()
endif()

# The allocation.
string(JSON count LENGTH "${alloc}")
string(JSON expected_count LENGTH "${expected_alloc}")
if(NOT count EQUAL expected_count)
    fail("${count} accounts in the allocation, go-qrl: ${expected_count}")
endif()
if(expected_count GREATER 0)
    math(EXPR last "${expected_count} - 1")
    foreach(i RANGE ${last})
        string(JSON address MEMBER "${expected_alloc}" ${i})
        string(JSON expected_account GET "${expected_alloc}" ${address})
        string(JSON account ERROR_VARIABLE error GET "${alloc}" ${address})
        if(error)
            fail("no account ${address} in the allocation")
            continue()
        endif()
        foreach(field_default IN ITEMS "balance=0x0" "nonce=0x0" "code=0x" "storage={}")
            string(REPLACE "=" ";" field_default "${field_default}")
            list(GET field_default 0 field)
            list(GET field_default 1 default)
            json_member(want "${expected_account}" ${field} "${default}")
            json_member(have "${account}" ${field} "${default}")
            if(field STREQUAL "storage")
                string(JSON same EQUAL "${want}" "${have}")
            else()
                string(COMPARE EQUAL "${want}" "${have}" same)
            endif()
            if(NOT same)
                fail("${field} of ${address}:\n    qrvmone: ${have}\n    go-qrl:  ${want}")
            endif()
        endforeach()
    endforeach()
endif()

# The body, where go-qrl's is given.
string(JSON expected_body ERROR_VARIABLE error GET "${expected}" body)
if(NOT error)
    read_json(body "${OUT_DIR}/body.json")
    string(JSON body GET "[${body}]" 0)  # The file holds a JSON string.
    if(NOT body STREQUAL expected_body)
        fail("the body differs from go-qrl's")
    endif()
endif()

get_property(failures GLOBAL PROPERTY T8N_FAILURES)
if(failures)
    list(JOIN failures "\n  " failures)
    message(FATAL_ERROR "qrvmone-t8n differs from go-qrl's t8n:\n  ${failures}")
endif()
message(STATUS "result and allocation equal go-qrl's")

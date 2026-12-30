# Cross-platform CLI test script run by CTest via cmake -P.
if(NOT DEFINED PROGRAM OR PROGRAM STREQUAL "")
    message(FATAL_ERROR "PROGRAM is not set")
endif()

string(RANDOM LENGTH 12 suffix)
set(work "${CMAKE_CURRENT_BINARY_DIR}/cli-test-${suffix}")
file(MAKE_DIRECTORY "${work}")

function(run_ok label)
    execute_process(
        COMMAND "${PROGRAM}" ${ARGN}
        WORKING_DIRECTORY "${work}"
        RESULT_VARIABLE result
        OUTPUT_VARIABLE out
        ERROR_VARIABLE err
    )
    if(NOT result EQUAL 0)
        message(FATAL_ERROR "${label} failed with ${result}\nargs: ${ARGN}\nstdout: ${out}\nstderr: ${err}")
    endif()
    set(LAST_OUTPUT "${out}" PARENT_SCOPE)
endfunction()

function(run_fail label)
    execute_process(
        COMMAND "${PROGRAM}" ${ARGN}
        WORKING_DIRECTORY "${work}"
        RESULT_VARIABLE result
        OUTPUT_VARIABLE out
        ERROR_VARIABLE err
    )
    if(result EQUAL 0)
        message(FATAL_ERROR "${label} unexpectedly succeeded\nargs: ${ARGN}\nstdout: ${out}")
    endif()
    if(err STREQUAL "")
        message(FATAL_ERROR "${label} failed without printing to stderr")
    endif()
    set(LAST_ERROR "${err}" PARENT_SCOPE)
endfunction()

function(check_same label a b)
    file(SHA256 "${work}/${a}" hash_a)
    file(SHA256 "${work}/${b}" hash_b)
    if(NOT hash_a STREQUAL hash_b)
        message(FATAL_ERROR "${label}: ${a} and ${b} differ")
    endif()
endfunction()

# 1. Dual-mode round trip on a normal file, plus default freq mode.
string(REPEAT "ABBAACABC\n" 200 sample_text)
file(WRITE "${work}/sample.txt" "${sample_text}")

run_ok("compress freq" compress -H freq sample.txt freq.huf)
if(NOT LAST_OUTPUT MATCHES "mode: freq")
    message(FATAL_ERROR "compress -H freq did not report freq mode: ${LAST_OUTPUT}")
endif()
run_ok("decompress freq" decompress freq.huf freq_restored.txt)
run_ok("verify freq" verify sample.txt freq_restored.txt)
check_same("freq round trip" sample.txt freq_restored.txt)

run_ok("compress tree" compress -H tree sample.txt tree.huf)
if(NOT LAST_OUTPUT MATCHES "mode: tree")
    message(FATAL_ERROR "compress -H tree did not report tree mode: ${LAST_OUTPUT}")
endif()
run_ok("decompress tree" decompress tree.huf tree_restored.txt)
run_ok("verify tree" verify sample.txt tree_restored.txt)
check_same("tree round trip" sample.txt tree_restored.txt)

run_ok("compress default mode" compress sample.txt default.huf)
if(NOT LAST_OUTPUT MATCHES "mode: freq")
    message(FATAL_ERROR "default compress mode should be freq: ${LAST_OUTPUT}")
endif()

# 2. Empty file: ratio and speed must be N/A.
file(WRITE "${work}/empty.txt" "")
foreach(mode IN ITEMS freq tree)
    run_ok("empty compress ${mode}" compress -H ${mode} empty.txt empty_${mode}.huf)
    if(NOT LAST_OUTPUT MATCHES "compression ratio: N/A" OR NOT LAST_OUTPUT MATCHES "speed: N/A")
        message(FATAL_ERROR "empty compress ${mode} expected N/A fields: ${LAST_OUTPUT}")
    endif()
    run_ok("empty decompress ${mode}" decompress empty_${mode}.huf empty_${mode}_out.txt)
    run_ok("empty verify ${mode}" verify empty.txt empty_${mode}_out.txt)
    file(SIZE "${work}/empty_${mode}_out.txt" empty_size)
    if(NOT empty_size EQUAL 0)
        message(FATAL_ERROR "empty decompressed file is not 0 bytes (${mode})")
    endif()
endforeach()

# 3. Single-character file.
file(WRITE "${work}/single.txt" "A")
foreach(mode IN ITEMS freq tree)
    run_ok("single compress ${mode}" compress -H ${mode} single.txt single_${mode}.huf)
    run_ok("single decompress ${mode}" decompress single_${mode}.huf single_${mode}_out.txt)
    run_ok("single verify ${mode}" verify single.txt single_${mode}_out.txt)
    check_same("single round trip ${mode}" single.txt single_${mode}_out.txt)
endforeach()

# 4. Stats output: hex, char, count, length, and 0/1 bits in ascending byte order.
file(WRITE "${work}/stats.txt" "ABBA")
run_ok("stats" stats stats.txt)
string(FIND "${LAST_OUTPUT}" "0x41" pos_a)
string(FIND "${LAST_OUTPUT}" "0x42" pos_b)
if(pos_a LESS 0 OR pos_b LESS 0 OR pos_a GREATER pos_b)
    message(FATAL_ERROR "stats output missing 0x41/0x42 or wrong order: ${LAST_OUTPUT}")
endif()
if(NOT LAST_OUTPUT MATCHES "0x41 +A +2 +1 +0" OR NOT LAST_OUTPUT MATCHES "0x42 +B +2 +1 +1")
    message(FATAL_ERROR "unexpected stats lines for ABBA: ${LAST_OUTPUT}")
endif()

# 5. Help.
run_ok("help -h" -h)
run_ok("help --help" --help)

# 6. Common error cases.
run_fail("no arguments")
run_fail("unknown command" frobnicate)
run_fail("compress missing args" compress only_one_path)
run_fail("compress extra args" compress a b c)
run_fail("compress bad -H mode" compress -H lzma sample.txt bad.huf)
run_fail("compress dangling -H" compress sample.txt bad.huf -H)
run_fail("decompress missing args" decompress only_one_arg)
run_fail("verify missing args" verify only_one_arg)
run_fail("stats missing args" stats)

run_fail("compress missing input" compress no_such_input.txt no_such.huf)
run_fail("decompress missing archive" decompress no_such.huf no_such_out.bin)
run_fail("stats missing input" stats no_such_input.txt)
run_fail("verify missing file" verify sample.txt no_such_file.txt)

# Existing output must not be overwritten.
run_fail("compress overwrite existing" compress sample.txt freq.huf)
file(READ "${work}/freq.huf" keep_check HEX)
if(keep_check STREQUAL "")
    message(FATAL_ERROR "existing archive became empty after failed overwrite")
endif()

# Corrupted archive header.
file(WRITE "${work}/corrupt.huf" "NOT_A_VALID_HUF1_ARCHIVE")
run_fail("decompress corrupt header" decompress corrupt.huf corrupt_out.bin)

# verify mismatch reports the first differing byte offset on stderr.
file(WRITE "${work}/cmp_a.txt" "AB")
file(WRITE "${work}/cmp_b.txt" "AC")
run_fail("verify content mismatch" verify cmp_a.txt cmp_b.txt)
if(NOT LAST_ERROR MATCHES "offset 1")
    message(FATAL_ERROR "verify mismatch stderr should mention offset 1: ${LAST_ERROR}")
endif()

file(WRITE "${work}/cmp_c.txt" "ABC")
run_fail("verify length mismatch" verify cmp_a.txt cmp_c.txt)
if(NOT LAST_ERROR MATCHES "offset 2")
    message(FATAL_ERROR "verify length mismatch stderr should mention offset 2: ${LAST_ERROR}")
endif()

file(REMOVE_RECURSE "${work}")

cmake_minimum_required(VERSION 3.25)
project(hufflog LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
option(HUFFLOG_SANITIZE "Enable AddressSanitizer and UndefinedBehaviorSanitizer" OFF)
option(HUFFLOG_LARGE_TEST "Run the 4 GiB frequency boundary test" OFF)

if(MSVC)
    add_compile_options(/W4 /utf-8)
    add_compile_definitions(_CRT_SECURE_NO_WARNINGS)
elseif(CMAKE_C_COMPILER_ID MATCHES "^(AppleClang|Clang|GNU)$")
    add_compile_options(-Wall -Wextra -Wpedantic -Werror)
endif()

if(HUFFLOG_SANITIZE)
    if(WIN32 OR NOT CMAKE_C_COMPILER_ID MATCHES "^(AppleClang|Clang|GNU)$")
        message(FATAL_ERROR "The sanitize preset requires GCC or Clang on macOS/Linux")
    endif()
    add_compile_options(-O1 -fsanitize=address,undefined -fno-omit-frame-pointer
                        -fno-sanitize-recover=all)
    add_link_options(-fsanitize=address,undefined)
endif()

add_library(huffcore STATIC
    src/freq.c
    src/min_heap.c
    src/huffman.c
    src/bitstream.c
    src/codec.c
)
target_include_directories(huffcore PUBLIC include)

add_executable(hufflog src/main.c)
target_link_libraries(hufflog PRIVATE huffcore)

include(CTest)
if(BUILD_TESTING)
    function(hufflog_test name target)
        add_test(NAME ${name}
            COMMAND "${CMAKE_COMMAND}"
                "-DPROGRAM=$<TARGET_FILE:${target}>"
                "-DCASE_NAME=${name}"
                -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/run_case.cmake")
    endfunction()

    foreach(module IN ITEMS freq min_heap huffman bitstream codec)
        add_executable(test_${module} tests/test_${module}.c)
        target_link_libraries(test_${module} PRIVATE huffcore)
        hufflog_test(${module} test_${module})
    endforeach()
    add_test(NAME cli
        COMMAND "${CMAKE_COMMAND}"
            "-DPROGRAM=$<TARGET_FILE:hufflog>"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_cli.cmake")
    if(HUFFLOG_LARGE_TEST)
        hufflog_test(freq_large test_freq)
        set_tests_properties(freq_large PROPERTIES LABELS large TIMEOUT 300)
    endif()
endif()

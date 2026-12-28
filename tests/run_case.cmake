# 每次运行使用独立目录。codec 的两个进程只通过归档文件共享数据。
string(RANDOM LENGTH 16 suffix)
set(work "${CMAKE_CURRENT_BINARY_DIR}/cases/${CASE_NAME}-${suffix}")
file(MAKE_DIRECTORY "${work}")

function(run_program)
    execute_process(COMMAND "${PROGRAM}" ${ARGN}
                    WORKING_DIRECTORY "${work}" RESULT_VARIABLE result)
    if(NOT result STREQUAL "0")
        file(REMOVE_RECURSE "${work}")
        message(FATAL_ERROR "${CASE_NAME} ${ARGN} failed: ${result}")
    endif()
endfunction()

if(CASE_NAME STREQUAL "freq_large")
    run_program(--large)
else()
    run_program()
    if(CASE_NAME STREQUAL "codec")
        run_program(--restore)
    endif()
endif()
file(REMOVE_RECURSE "${work}")

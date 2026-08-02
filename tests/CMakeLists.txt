add_executable(test-smoke smoke.c)
target_link_libraries(test-smoke brainfuck)

add_test(smoke test-smoke)

add_executable(bf-bench perf/bench.c)
target_link_libraries(bf-bench brainfuck)

if(TARGET brainfuck-cli)
    find_package(Python3 COMPONENTS Interpreter)
    if(Python3_Interpreter_FOUND)
        add_test(NAME examples
            COMMAND ${Python3_EXECUTABLE}
                    "${CMAKE_CURRENT_SOURCE_DIR}/run_examples.py"
                    --binary "$<TARGET_FILE:brainfuck-cli>"
                    --examples-dir "${CMAKE_SOURCE_DIR}/examples"
                    --expected-dir "${CMAKE_CURRENT_SOURCE_DIR}/expected"
                    --manifest "${CMAKE_CURRENT_SOURCE_DIR}/examples.list")
    endif()
endif()

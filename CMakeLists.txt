cmake_minimum_required(VERSION 3.16)
project(optimizer VERSION 0.1.0 LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    add_compile_options($<$<COMPILE_LANGUAGE:C>:-Wall>
        $<$<COMPILE_LANGUAGE:C>:-Wextra> $<$<COMPILE_LANGUAGE:C>:-Wpedantic>)
endif()

set(DOT_BACKEND "C" CACHE STRING "Dot product backend: C or SSE2")
set_property(CACHE DOT_BACKEND PROPERTY STRINGS C SSE2)
if(NOT DOT_BACKEND STREQUAL "C" AND NOT DOT_BACKEND STREQUAL "SSE2")
    message(FATAL_ERROR "DOT_BACKEND must be C or SSE2")
endif()
if(DOT_BACKEND STREQUAL "SSE2")
    if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux" OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8 OR
       NOT CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|amd64|AMD64)$")
        message(FATAL_ERROR "The NASM SSE2 backend requires Linux x86-64 (System V ABI)")
    endif()
    set(CMAKE_ASM_NASM_OBJECT_FORMAT elf64)
    enable_language(ASM_NASM)
endif()
message(STATUS "Dot product backend: ${DOT_BACKEND}")

add_library(objective src/objective.c)
target_include_directories(objective PUBLIC include)
if(UNIX)
    target_link_libraries(objective PUBLIC m)
endif()

add_library(search src/search.c src/random.c)
target_link_libraries(search PUBLIC objective)

add_library(linalg src/matrix.c src/linalg.c src/dot.c)
target_include_directories(linalg PUBLIC include)
if(DOT_BACKEND STREQUAL "SSE2")
    target_sources(linalg PRIVATE src/dot_sse2.asm)
    target_compile_definitions(linalg PUBLIC OPTIMIZER_HAVE_SSE2=1)
endif()
if(UNIX)
    target_link_libraries(linalg PUBLIC m)
endif()

add_library(gp src/gp.c)
target_link_libraries(gp PUBLIC linalg)

add_library(csv src/csv.c)
target_link_libraries(csv PUBLIC gp)

add_library(bayes src/bayes.c)
target_link_libraries(bayes PUBLIC gp search)

add_library(ucb src/ucb.c)
target_link_libraries(ucb PUBLIC bayes)

add_library(ei src/ei.c)
target_link_libraries(ei PUBLIC bayes)

add_executable(optimizer src/main.c)
target_link_libraries(optimizer PRIVATE search gp csv ucb ei)

if(UNIX)
    add_executable(benchmark_backends benchmarks/benchmark.c)
    target_link_libraries(benchmark_backends PRIVATE gp)
endif()

include(CTest)
if(BUILD_TESTING)
    if(UNIX)
        add_test(NAME benchmark_smoke COMMAND benchmark_backends
            ${CMAKE_CURRENT_BINARY_DIR}/benchmark-smoke-accuracy.csv --quick)
    endif()
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
        add_executable(test_allocation_failures tests/test_allocation_failures.c)
        target_link_libraries(test_allocation_failures PRIVATE ucb ei)
        target_link_options(test_allocation_failures PRIVATE -Wl,--wrap=malloc -Wl,--wrap=calloc)
        add_test(NAME allocation_failures COMMAND test_allocation_failures)
    endif()
    if(UNIX)
        find_program(GNUPLOT_EXECUTABLE NAMES gnuplot)
        if(GNUPLOT_EXECUTABLE)
            add_test(NAME plots
                COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/tests/check_plots.sh
                    $<TARGET_FILE:optimizer> ${CMAKE_CURRENT_SOURCE_DIR}/scripts
                    ${GNUPLOT_EXECUTABLE} ${CMAKE_CURRENT_BINARY_DIR}/plots-test)
        else()
            message(STATUS "gnuplot not found: plot rendering test is disabled")
        endif()
        add_test(NAME experiments
            COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/tests/check_experiments.sh
                ${CMAKE_CURRENT_SOURCE_DIR}/scripts/run_experiments.sh
                $<TARGET_FILE:optimizer> ${CMAKE_CURRENT_BINARY_DIR}/experiments-test)
    endif()

    add_executable(test_dot tests/test_dot.c)
    target_link_libraries(test_dot PRIVATE linalg)
    add_test(NAME dot COMMAND test_dot)

    add_executable(test_objective tests/test_objective.c)
    target_link_libraries(test_objective PRIVATE objective)
    add_test(NAME objective COMMAND test_objective)

    add_executable(test_search tests/test_search.c)
    target_link_libraries(test_search PRIVATE search)
    add_test(NAME search COMMAND test_search)

    add_executable(test_random tests/test_random.c)
    target_link_libraries(test_random PRIVATE search)
    add_test(NAME random COMMAND test_random)

    add_executable(test_benchmarks tests/test_benchmarks.c)
    target_link_libraries(test_benchmarks PRIVATE ei ucb)
    add_test(NAME benchmarks COMMAND test_benchmarks)

    add_test(NAME cli_benchmarks
        COMMAND ${CMAKE_COMMAND} -DPROGRAM=$<TARGET_FILE:optimizer>
            -DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}/benchmark-test
            -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/check_benchmarks.cmake)

    add_executable(test_gp tests/test_gp.c)
    target_link_libraries(test_gp PRIVATE gp)
    add_test(NAME gp COMMAND test_gp)

    add_executable(test_prediction tests/test_prediction.c)
    target_link_libraries(test_prediction PRIVATE gp search)
    add_test(NAME prediction COMMAND test_prediction)

    add_executable(test_ucb tests/test_ucb.c)
    target_link_libraries(test_ucb PRIVATE ucb)
    add_test(NAME ucb COMMAND test_ucb)

    add_executable(test_ei tests/test_ei.c)
    target_link_libraries(test_ei PRIVATE ei ucb)
    add_test(NAME ei COMMAND test_ei)

    add_test(NAME cli_ei
        COMMAND ${CMAKE_COMMAND} -DPROGRAM=$<TARGET_FILE:optimizer>
            -DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}/ei-test
            -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/check_ei.cmake)

    add_test(NAME cli_ucb
        COMMAND ${CMAKE_COMMAND} -DPROGRAM=$<TARGET_FILE:optimizer>
            -DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}/ucb-test
            -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/check_ucb.cmake)

    add_test(NAME csv_export
        COMMAND ${CMAKE_COMMAND} -DPROGRAM=$<TARGET_FILE:optimizer>
            -DOUTPUT_DIR=${CMAKE_CURRENT_BINARY_DIR}/csv-test
            -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/check_csv.cmake)

    foreach(case IN ITEMS storage cholesky triangular failures)
        add_executable(test_${case} tests/test_${case}.c)
        target_link_libraries(test_${case} PRIVATE linalg)
        add_test(NAME ${case} COMMAND test_${case})
    endforeach()

    foreach(case IN ITEMS grid two_points odd_interval wide_interval invalid_interval reversed_interval invalid_budget
            negative_budget fractional_budget oversized_budget nonfinite
            malformed missing required duplicate unknown overflow help
            gp_fit gp_parameters gp_invalid_scale gp_invalid_variance gp_duplicate_scale)
        add_test(NAME cli_${case}
            COMMAND ${CMAKE_COMMAND}
                -DPROGRAM=$<TARGET_FILE:optimizer>
                -DCASE=${case}
                -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/check_cli.cmake)
    endforeach()
endif()

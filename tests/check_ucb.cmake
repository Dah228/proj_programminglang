cmake_minimum_required(VERSION 3.16)
file(MAKE_DIRECTORY "${OUTPUT_DIR}")
set(observations "${OUTPUT_DIR}/observations.csv")
set(prediction "${OUTPUT_DIR}/prediction.csv")
execute_process(COMMAND "${PROGRAM}" --lower -2 --upper 4 --budget 9 --strategy ucb
    --initial-points 2 --candidate-points 9 --ucb-kappa 2
    --observations-csv "${observations}" --prediction-csv "${prediction}"
    RESULT_VARIABLE status OUTPUT_VARIABLE output ERROR_VARIABLE error)
if(NOT "${status}" STREQUAL "0" OR NOT error STREQUAL "" OR
   NOT output MATCHES "strategy=ucb\nx=1\nvalue=1\nevaluations=9\nbudget=9\ngp_observations=9")
    message(FATAL_ERROR "UCB failed: ${status}: ${output}${error}")
endif()
file(STRINGS "${observations}" rows)
list(LENGTH rows row_count)
if(NOT row_count EQUAL 10)
    message(FATAL_ERROR "Wrong number of observations: ${rows}")
endif()
list(GET rows 1 first)
list(GET rows 2 second)
if(NOT first STREQUAL "-2,-8" OR NOT second STREQUAL "4,-8")
    message(FATAL_ERROR "Initial points must include both endpoints")
endif()
set(coordinates)
foreach(index RANGE 1 9)
    list(GET rows ${index} row)
    string(REPLACE "," ";" fields "${row}")
    list(GET fields 0 x)
    if(x IN_LIST coordinates)
        message(FATAL_ERROR "Repeated measurement: ${x}")
    endif()
    list(APPEND coordinates "${x}")
endforeach()

set(input "${OUTPUT_DIR}/input.txt")
file(WRITE "${input}" "-2\n-2\n7\n0\n")
execute_process(COMMAND "${PROGRAM}" --lower 0 --upper 2 --budget 4 --strategy ucb
    --initial-points 2 --candidate-points 5 --manual
    INPUT_FILE "${input}" RESULT_VARIABLE status OUTPUT_VARIABLE output ERROR_VARIABLE error)
if(NOT "${status}" STREQUAL "0" OR
   NOT output MATCHES "objective=manual\nstrategy=ucb\nx=[^\n]+\nvalue=7\nevaluations=4\nbudget=4")
    message(FATAL_ERROR "Manual UCB failed: ${status}: ${output}${error}")
endif()
# Invalid input is retried at the same coordinate without spending the budget.
file(WRITE "${input}" "nan\nabc\n 9 \n")
execute_process(COMMAND "${PROGRAM}" --lower 0 --upper 2 --budget 1 --strategy ucb
    --candidate-points 1 --manual INPUT_FILE "${input}"
    RESULT_VARIABLE status OUTPUT_VARIABLE output ERROR_VARIABLE error)
if(NOT "${status}" STREQUAL "0" OR
   NOT output STREQUAL "objective=manual\nstrategy=ucb\nx=1\nvalue=9\nevaluations=1\nbudget=1\n")
    message(FATAL_ERROR "Manual retries failed: ${status}: ${output}${error}")
endif()
file(WRITE "${input}" "")
execute_process(COMMAND "${PROGRAM}" --lower 0 --upper 2 --budget 2 --strategy ucb --manual
    INPUT_FILE "${input}" RESULT_VARIABLE status OUTPUT_VARIABLE output ERROR_VARIABLE error)
if(NOT "${status}" STREQUAL "1" OR NOT error MATCHES "Error: objective measurement failed")
    message(FATAL_ERROR "Expected a clear error at EOF: ${status}: ${output}${error}")
endif()
# The same manual objective interface also works with the existing grid search.
file(WRITE "${input}" "4\n")
execute_process(COMMAND "${PROGRAM}" --lower 0 --upper 2 --budget 1 --manual
    INPUT_FILE "${input}" RESULT_VARIABLE status OUTPUT_VARIABLE output ERROR_VARIABLE error)
if(NOT "${status}" STREQUAL "0" OR NOT output MATCHES "strategy=grid\nx=1\nvalue=4\nevaluations=1")
    message(FATAL_ERROR "Manual grid failed: ${status}: ${output}${error}")
endif()

foreach(case IN ITEMS strategy kappa initial candidates too_small orphan duplicate)
    set(extra --strategy ucb)
    if(case STREQUAL "strategy")
        set(extra --strategy unknown)
    elseif(case STREQUAL "kappa")
        list(APPEND extra --ucb-kappa -1)
    elseif(case STREQUAL "initial")
        list(APPEND extra --initial-points 0)
    elseif(case STREQUAL "candidates")
        list(APPEND extra --candidate-points 0)
    elseif(case STREQUAL "too_small")
        list(APPEND extra --candidate-points 1)
    elseif(case STREQUAL "orphan")
        set(extra --candidate-points 9)
    else()
        list(APPEND extra --strategy ucb)
    endif()
    execute_process(COMMAND "${PROGRAM}" --lower 0 --upper 2 --budget 3 ${extra}
        RESULT_VARIABLE status OUTPUT_VARIABLE output ERROR_VARIABLE error)
    if(NOT "${status}" STREQUAL "1" OR NOT error MATCHES "^Error:")
        message(FATAL_ERROR "Expected an error for ${case}: ${status}: ${output}${error}")
    endif()
endforeach()

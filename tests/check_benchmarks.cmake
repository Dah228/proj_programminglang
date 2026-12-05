cmake_minimum_required(VERSION 3.16)
file(MAKE_DIRECTORY "${OUTPUT_DIR}")
foreach(objective IN ITEMS parabola narrow multimodal)
    foreach(strategy IN ITEMS grid random ucb ei)
        set(extra)
        if(strategy STREQUAL "random")
            set(extra --seed 42)
        elseif(strategy STREQUAL "ucb" OR strategy STREQUAL "ei")
            set(extra --initial-points 3 --candidate-points 61)
        endif()
        set(observations "${OUTPUT_DIR}/${objective}-${strategy}.csv")
        execute_process(COMMAND "${PROGRAM}" --lower -2 --upper 4 --budget 12
            --objective ${objective} --strategy ${strategy} --length-scale 0.4
            --observations-csv "${observations}"
            --prediction-csv "${OUTPUT_DIR}/${objective}-${strategy}-prediction.csv" ${extra}
            RESULT_VARIABLE status OUTPUT_VARIABLE output ERROR_VARIABLE error)
        if(NOT "${status}" STREQUAL "0" OR NOT error STREQUAL "" OR
           NOT output MATCHES "objective=${objective}\nstrategy=${strategy}\n" OR
           NOT output MATCHES "evaluations=12\nbudget=12\n")
            message(FATAL_ERROR "${objective}/${strategy} failed: ${status}: ${output}${error}")
        endif()
        file(STRINGS "${observations}" rows)
        list(LENGTH rows count)
        if(NOT count EQUAL 13)
            message(FATAL_ERROR "Wrong observation count for ${objective}/${strategy}")
        endif()
    endforeach()
endforeach()

foreach(seed IN ITEMS 0 42 18446744073709551615)
    foreach(run IN ITEMS 1 2)
        execute_process(COMMAND "${PROGRAM}" --lower -2 --upper 4 --budget 12
            --strategy random --objective multimodal --seed ${seed}
            --observations-csv "${OUTPUT_DIR}/repeat-${run}.csv"
            RESULT_VARIABLE status OUTPUT_VARIABLE output ERROR_VARIABLE error)
        if(NOT "${status}" STREQUAL "0" OR NOT output MATCHES "seed=${seed}\n")
            message(FATAL_ERROR "Seed ${seed} failed: ${status}: ${output}${error}")
        endif()
    endforeach()
    file(READ "${OUTPUT_DIR}/repeat-1.csv" first)
    file(READ "${OUTPUT_DIR}/repeat-2.csv" second)
    if(NOT first STREQUAL second)
        message(FATAL_ERROR "Seed ${seed} is not reproducible")
    endif()
endforeach()

set(input "${OUTPUT_DIR}/manual.txt")
file(WRITE "${input}" "2\n5\n-1\n")
execute_process(COMMAND "${PROGRAM}" --lower 0 --upper 2 --budget 3 --strategy random
    --manual --seed 0 INPUT_FILE "${input}"
    RESULT_VARIABLE status OUTPUT_VARIABLE output ERROR_VARIABLE error)
if(NOT "${status}" STREQUAL "0" OR
   NOT output MATCHES "objective=manual\nstrategy=random\nx=[^\n]+\nvalue=5\nevaluations=3\nbudget=3\nseed=0")
    message(FATAL_ERROR "Manual random search failed: ${status}: ${output}${error}")
endif()

foreach(case IN ITEMS negative overflow fractional empty orphan duplicate unknown_objective duplicate_objective manual_objective)
    set(extra --strategy random)
    if(case STREQUAL "negative")
        list(APPEND extra --seed -1)
    elseif(case STREQUAL "overflow")
        list(APPEND extra --seed 18446744073709551616)
    elseif(case STREQUAL "fractional")
        list(APPEND extra --seed 1.5)
    elseif(case STREQUAL "empty")
        list(APPEND extra --seed)
    elseif(case STREQUAL "orphan")
        set(extra --strategy grid --seed 0)
    elseif(case STREQUAL "duplicate")
        list(APPEND extra --seed 0 --seed 1)
    elseif(case STREQUAL "unknown_objective")
        list(APPEND extra --objective unknown)
    elseif(case STREQUAL "duplicate_objective")
        list(APPEND extra --objective narrow --objective multimodal)
    else()
        list(APPEND extra --manual --objective narrow)
    endif()
    execute_process(COMMAND "${PROGRAM}" --lower 0 --upper 2 --budget 3 ${extra}
        RESULT_VARIABLE status OUTPUT_VARIABLE output ERROR_VARIABLE error)
    if(NOT "${status}" STREQUAL "1" OR NOT error MATCHES "^Error:")
        message(FATAL_ERROR "Expected error for ${case}: ${status}: ${output}${error}")
    endif()
endforeach()

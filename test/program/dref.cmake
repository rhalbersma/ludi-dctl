#          Copyright Rein Halbersma 2010-2026.
# Distributed under the Boost Software License, Version 1.0.
#    (See accompanying file LICENSE_1_0.txt or copy at
#          http://www.boost.org/LICENSE_1_0.txt)

# Runs dref on the files beside this one, as cmake -DPROGRAM=<its command, with | between the words> -P dref.cmake

string(REPLACE "|" ";" command "${PROGRAM}")

function(check_answer input pattern)
    execute_process(
        COMMAND ${command}
        INPUT_FILE ${CMAKE_CURRENT_LIST_DIR}/${input}
        OUTPUT_VARIABLE output
        RESULT_VARIABLE result
        TIMEOUT 60
    )
    string(REPLACE "\r\n" "\n" output "${output}")
    if(NOT result STREQUAL "0" OR NOT output MATCHES "${pattern}")
        message(FATAL_ERROR "${input}: dref ended with ${result}, and answered:\n${output}")
    endif()
endfunction()

# What comes after quit is not answered.
check_answer(quit.txt "^id name .*\nrefereeok\n.*\nstartpos W:.*\nturn black\nmoves 14x23x19=14x23 13x24x19=13x24\nresult none\n$")
# The input may end without it, and its last line without a newline.
check_answer(end.txt "^board 8 8\n.*\nstartpos B:[^\n]*\n$")

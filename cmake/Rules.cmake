# tmui_check_rules(<name> [ROOT <dir>] PATHS <files or folders...>)
#
# Adds a test that fails when the screens in PATHS style things outside the UI kit: hard coded colors, text sizes,
# corner radii or fonts (tools/tm_rules.py says what each rule is). Paths are shown relative to ROOT, the calling
# folder by default. Needs Python 3; without it the test is left out, with a message.
#
#     tmui_check_rules(screens-use-the-kit PATHS ui src/screens)

set(TMUI_RULES_SCRIPT "${CMAKE_CURRENT_LIST_DIR}/../tools/tm_rules.py" CACHE INTERNAL "")

function(tmui_check_rules name)
    cmake_parse_arguments(ARG "" "ROOT" "PATHS" ${ARGN})
    if(NOT ARG_PATHS)
        message(FATAL_ERROR "tmui_check_rules(${name}): give the screens to check with PATHS")
    endif()
    if(NOT ARG_ROOT)
        set(ARG_ROOT "${CMAKE_CURRENT_SOURCE_DIR}")
    endif()
    find_package(Python3 COMPONENTS Interpreter QUIET)
    if(NOT Python3_FOUND)
        message(STATUS "tmui_check_rules(${name}): no Python 3, so the UI kit rules aren't checked")
        return()
    endif()
    set(paths)
    foreach(path IN LISTS ARG_PATHS)
        cmake_path(ABSOLUTE_PATH path BASE_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}" NORMALIZE)
        list(APPEND paths "${path}")
    endforeach()
    add_test(NAME ${name} COMMAND Python3::Interpreter -I "${TMUI_RULES_SCRIPT}" --root "${ARG_ROOT}" ${paths})
endfunction()

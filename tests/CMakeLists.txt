add_executable(tmui-tests
    main.cpp
    theme_tests.cpp
    kit_tests.cpp
    platform_tests.cpp
)
target_link_libraries(tmui-tests PRIVATE TmUiKit::tmui doctest::doctest)
add_test(NAME tmui-tests COMMAND tmui-tests)

# The generated theme files must match tokens/tm-tokens.json
find_package(Python3 COMPONENTS Interpreter)
if(Python3_FOUND)
    # The rules checker's own tests
    add_test(NAME rules-checker COMMAND Python3::Interpreter -I "${PROJECT_SOURCE_DIR}/tools/test_tm_rules.py")
    add_test(NAME tokens-up-to-date COMMAND Python3::Interpreter -I "${PROJECT_SOURCE_DIR}/tools/gen_tokens.py" --check)
endif()

# Compares screenshots for the visual tests (tools/visual_test.py)
add_executable(tm-image-diff visual/image_diff.cpp)
target_link_libraries(tm-image-diff PRIVATE tmui_stb)

# The visual tests need a display (or xvfb-run) and Mesa, so they're only a ctest test when asked for; CI runs
# tools/visual_test.py itself on Linux
option(TMUI_VISUAL_TESTS "Add the visual tests to ctest" OFF)
if(TMUI_VISUAL_TESTS AND Python3_FOUND AND TARGET tm-gallery)
    add_test(NAME visual COMMAND Python3::Interpreter -I "${PROJECT_SOURCE_DIR}/tools/visual_test.py"
        --build "${PROJECT_BINARY_DIR}" --out "${PROJECT_BINARY_DIR}/visual")
endif()

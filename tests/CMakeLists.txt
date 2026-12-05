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

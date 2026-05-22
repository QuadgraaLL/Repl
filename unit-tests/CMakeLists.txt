add_executable(repl-unit-tests)

# Add sources
target_sources(repl-unit-tests
        PRIVATE
        repl-tests.cpp
)

# Setup warnings
ct_set_compiler_warnings(repl-unit-tests)

# Link with 'repl-lib'
target_link_libraries(repl-unit-tests PRIVATE repl-lib
        repl-autocomplete-lib
        repl-parsers-lib
        repl-request-lib
        repl-schema-lib
        repl-serialization-lib
        repl-deserialization-lib
)

# Link with third-party dependencies
target_link_libraries(repl-unit-tests PRIVATE GTest::gtest_main httplib)

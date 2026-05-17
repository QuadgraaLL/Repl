add_library(repl-parsers-lib)

target_sources(repl-parsers-lib
        PUBLIC FILE_SET HEADERS FILES
        PRIVATE
        "schema-parser.cpp"
)

target_include_directories(repl-parsers-lib
        PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${PROJECT_SOURCE_DIR}/lib/schema
)

target_link_libraries(repl-parsers-lib
        PRIVATE
        ctpg
        repl-lib
)

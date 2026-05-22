add_library(repl-parsers-lib)

target_sources(repl-parsers-lib
        PUBLIC FILE_SET HEADERS FILES
        "schema-parser.h"
        "schema-checker.h"
        "request-parser.h"
        "request-checker.h"
        PRIVATE
        "schema-parser.cpp"
        "schema-checker.cpp"
        "request-parser.cpp"
        "request-checker.cpp"
)

target_include_directories(repl-parsers-lib
        PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(repl-parsers-lib
        PUBLIC
        repl-schema-lib
        repl-request-lib
        PRIVATE
        ctpg
        xxhash
)

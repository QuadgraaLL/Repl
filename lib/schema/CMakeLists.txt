add_library(repl-schema-lib)

target_sources(repl-schema-lib
        PUBLIC FILE_SET HEADERS FILES
        "schema.h"
        "schema-template.h"
        PRIVATE
        "schema.cpp"
        "schema-template.cpp"
)

target_include_directories(repl-schema-lib
        PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}
)

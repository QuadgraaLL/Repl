add_library(repl-lib)

target_sources(repl-lib
        PUBLIC FILE_SET HEADERS FILES
        "example.h"
        PRIVATE
        "example.cpp"
)

target_include_directories(repl-lib
        PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}
)

add_subdirectory(parsers)
add_subdirectory(rpc)

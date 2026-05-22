add_library(repl-request-lib)

target_sources(repl-request-lib
        PUBLIC FILE_SET HEADERS FILES
        "request.h"
        "request-template.h"
        PRIVATE
        "request.cpp"
        "request-template.cpp"
)

target_include_directories(repl-request-lib
        PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}
)

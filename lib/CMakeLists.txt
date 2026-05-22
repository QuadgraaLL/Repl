add_library(repl-lib)

target_sources(repl-lib
        PUBLIC FILE_SET HEADERS FILES
        "repl.h"
        PRIVATE
        "repl.cpp"
)

target_include_directories(repl-lib
        PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}
)

add_subdirectory(schema)
add_subdirectory(request)
add_subdirectory(parsers)
add_subdirectory(rpc)
add_subdirectory(serialization)
add_subdirectory(deserialization)
add_subdirectory(autocomplete)


target_link_libraries(repl-lib
        PUBLIC
        repl-rpc-lib
        repl-schema-lib
        PRIVATE
        repl-deserialization-lib
        repl-parsers-lib
        repl-request-lib
        repl-serialization-lib
        repl-autocomplete-lib
        replxx
)

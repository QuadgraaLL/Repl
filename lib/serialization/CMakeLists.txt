add_library(repl-serialization-lib)

target_sources(repl-serialization-lib
        PUBLIC FILE_SET HEADERS FILES
        "serializer.h"
        PRIVATE
        "serializer.cpp"
)

target_include_directories(repl-serialization-lib
        PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(repl-serialization-lib
        PUBLIC
        repl-schema-lib
        repl-request-lib
        PRIVATE
        xxhash
)

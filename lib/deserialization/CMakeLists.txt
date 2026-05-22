add_library(repl-deserialization-lib)

target_sources(repl-deserialization-lib
        PUBLIC FILE_SET HEADERS FILES
        "deserializer.h"
        PRIVATE
        "deserializer.cpp"
)

target_include_directories(repl-deserialization-lib
        PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(repl-deserialization-lib
        PUBLIC
        repl-schema-lib
        repl-request-lib
)

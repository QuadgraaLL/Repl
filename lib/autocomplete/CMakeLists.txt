add_library(repl-autocomplete-lib)

target_sources(repl-autocomplete-lib
        PUBLIC FILE_SET HEADERS FILES
        "autocomplete.h"
        PRIVATE
        "autocomplete.cpp"
)

target_include_directories(repl-autocomplete-lib
        PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(repl-autocomplete-lib
        PUBLIC
        repl-schema-lib
)

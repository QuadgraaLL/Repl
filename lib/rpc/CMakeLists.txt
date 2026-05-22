add_library(repl-rpc-lib)

# Add sources
target_sources(repl-rpc-lib
        PUBLIC FILE_SET HEADERS FILES
        "client.h"
        PRIVATE
        "client.cpp"
)

target_include_directories(repl-rpc-lib
        PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}
)

# Link with third-party dependencies
target_link_libraries(repl-rpc-lib
        PRIVATE
        httplib
)

set_target_properties(repl-rpc-lib PROPERTIES
        CXX_SCAN_FOR_MODULES OFF
)

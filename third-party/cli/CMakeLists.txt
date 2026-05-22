include(FetchContent)

message(STATUS "Fetching cli11...")
FetchContent_Declare(
        cli
        URL https://github.com/CLIUtils/CLI11/archive/refs/tags/v2.6.2.tar.gz
        SYSTEM
)
FetchContent_MakeAvailable(cli)

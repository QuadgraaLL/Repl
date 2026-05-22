include(FetchContent)

message(STATUS "Fetching replxx...")
FetchContent_Declare(
        replxx
        URL https://github.com/AmokHuginnsson/replxx/archive/refs/tags/release-0.0.4.tar.gz
        SYSTEM
)
FetchContent_MakeAvailable(replxx)

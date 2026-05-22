include(FetchContent)
message(STATUS "Fetching ctpg...")

FetchContent_Declare(
        ctpg
        GIT_REPOSITORY https://github.com/peter-winter/ctpg.git
        GIT_TAG 624b4d1fa407a19f863841673b07563ec4b83ac9
        GIT_SHALLOW TRUE
        SOURCE_SUBDIR cmake-do-not-use
)
FetchContent_MakeAvailable(ctpg)

add_library(ctpg INTERFACE)

target_include_directories(ctpg INTERFACE
        ${ctpg_SOURCE_DIR}/include
)

cmake_minimum_required(VERSION 3.20)
project(asio VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

include(FetchContent)

FetchContent_Declare(
    nlohmann_json
    GIT_REPOSITORY https://github.com/nlohmann/json.git
    GIT_TAG v3.11.3
)

FetchContent_Declare(
    Catch2
    GIT_REPOSITORY https://github.com/catchorg/Catch2.git
    GIT_TAG v3.7.1
)

FetchContent_MakeAvailable(nlohmann_json Catch2)

# Module core
add_library(asio_core STATIC
    src/core/types.cpp
)

target_include_directories(asio_core
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(asio_core
    PUBLIC
        nlohmann_json::nlohmann_json
)

target_compile_options(asio_core PRIVATE -Wall -Wextra -Wpedantic)

# Module render (interface)
add_library(asio_render INTERFACE)
target_include_directories(asio_render INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(asio_render INTERFACE asio_core)

# Module video
add_library(asio_video STATIC
    src/video/video_writer.cpp
)

target_link_libraries(asio_video PUBLIC asio_core)
target_compile_options(asio_video PRIVATE -Wall -Wextra -Wpedantic)

# Exécutable principal
add_executable(asio
    src/main.cpp
)

target_link_libraries(asio PRIVATE asio_core asio_render asio_video)
target_compile_options(asio PRIVATE -Wall -Wextra -Wpedantic)

# Tests unitaires
enable_testing()
list(APPEND CMAKE_MODULE_PATH ${catch2_SOURCE_DIR}/extras)
include(CTest)
include(Catch)

add_executable(asio_tests
    tests/test_core.cpp
    tests/test_video.cpp
)

target_link_libraries(asio_tests
    PRIVATE
        asio_core
        asio_render
        asio_video
        Catch2::Catch2WithMain
)

target_compile_options(asio_tests PRIVATE -Wall -Wextra -Wpedantic)
catch_discover_tests(asio_tests)
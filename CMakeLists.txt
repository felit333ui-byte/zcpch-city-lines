cmake_minimum_required(VERSION 3.16)
project(ZCPCH_NightRail LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(raylib 5.0 QUIET)
if(NOT raylib_FOUND)
    message(FATAL_ERROR "raylib 5.0+ was not found. Install raylib and rerun CMake.")
endif()

add_executable(zcpch src/main.cpp)
target_link_libraries(zcpch PRIVATE raylib)
if(WIN32)
    target_link_libraries(zcpch PRIVATE winmm)
endif()

if(MSVC)
    target_compile_options(zcpch PRIVATE /W4 /permissive-)
else()
    target_compile_options(zcpch PRIVATE -Wall -Wextra -Wpedantic)
endif()

# Keep assets beside the executable so launching it by double-click works.
add_custom_command(TARGET zcpch POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_SOURCE_DIR}/assets" "$<TARGET_FILE_DIR:zcpch>/assets"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_SOURCE_DIR}/shaders" "$<TARGET_FILE_DIR:zcpch>/shaders"
)

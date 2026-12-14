cmake_minimum_required(VERSION 3.16)
project(lab1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(PkgConfig REQUIRED)
pkg_check_modules(GTK4 REQUIRED IMPORTED_TARGET gtk4 pangocairo)

add_executable(lab1 WIN32
    src/main.cpp
    src/app_window.cpp
    src/button_actions.cpp
)
target_link_libraries(lab1 PRIVATE PkgConfig::GTK4)

find_package(GTest CONFIG REQUIRED)
enable_testing()
add_executable(lab1_tests tests/tests.cpp)
target_include_directories(lab1_tests PRIVATE src)
target_link_libraries(lab1_tests PRIVATE GTest::gtest_main)
include(GoogleTest)
gtest_add_tests(TARGET lab1_tests)

add_executable(lab1_benchmark benchmark/benchmark.cpp)
target_include_directories(lab1_benchmark PRIVATE src)

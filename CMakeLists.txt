cmake_minimum_required(VERSION 3.20)
project(lab1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
    add_compile_options(/utf-8)
endif()

find_package(PkgConfig REQUIRED)
pkg_check_modules(GTK4 REQUIRED IMPORTED_TARGET gtk4 pangocairo)

add_library(lab1_ui STATIC
    src/app_window.cpp
    src/button_actions.cpp
)
target_include_directories(lab1_ui PUBLIC src)
target_link_libraries(lab1_ui PUBLIC PkgConfig::GTK4)

add_executable(lab1 WIN32 src/main.cpp)
target_link_libraries(lab1 PRIVATE lab1_ui)

find_package(GTest CONFIG REQUIRED)
enable_testing()
add_executable(lab1_tests
    tests/tests.cpp
    tests/dynamic_array_tests.cpp
    tests/value_types_tests.cpp
    tests/benchmark_tests.cpp
)
target_include_directories(lab1_tests PRIVATE src benchmark)
target_link_libraries(lab1_tests PRIVATE GTest::gtest_main)
include(GoogleTest)
gtest_add_tests(TARGET lab1_tests)

add_executable(lab1_gtk_tests tests/gtk_tests.cpp)
target_link_libraries(lab1_gtk_tests PRIVATE lab1_ui GTest::gtest_main)
gtest_add_tests(TARGET lab1_gtk_tests)

add_executable(lab1_benchmark benchmark/benchmark.cpp)
target_include_directories(lab1_benchmark PRIVATE src)

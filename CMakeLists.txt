cmake_minimum_required(VERSION 3.20)
project(Valiant VERSION 0.1.0 LANGUAGES CXX)

add_executable(valiant src/cli/main.cpp)
target_include_directories(valiant PRIVATE include)

add_executable(test_phase1_parser tests/host/test_phase1_parser.cpp)
target_include_directories(test_phase1_parser PRIVATE include)
target_link_libraries(test_phase1_parser PRIVATE gtest gtest_main pthread)

add_executable(test_phase2_model tests/host/test_phase2_model.cpp)
target_include_directories(test_phase2_model PRIVATE include)
target_link_libraries(test_phase2_model PRIVATE gtest gtest_main pthread)

add_executable(test_phase3_makefile tests/host/test_phase3_makefile.cpp)
target_include_directories(test_phase3_makefile PRIVATE include)
target_link_libraries(test_phase3_makefile PRIVATE gtest gtest_main pthread)

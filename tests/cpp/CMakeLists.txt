# Tests of the code without hardware access (the headers in components/nixie_tubes): just test
cmake_minimum_required(VERSION 3.20)
project(esphome_pulsar_nixie_tests CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(GTest REQUIRED)
include(GoogleTest)
enable_testing()

# once for the coverage, and once with sanitizers, which would add branches of their own to the coverage
set(coverage_flags --coverage)
set(sanitized_flags -fsanitize=undefined,address -fno-sanitize-recover)
foreach(variant coverage sanitized)
  add_executable(${variant} test_tube_frame.cpp test_effects.cpp test_faces.cpp test_values.cpp test_clock_display.cpp test_tube_wear.cpp test_automatic_cleaning.cpp test_text.cpp test_timer.cpp test_random.cpp test_status.cpp test_new_options.cpp test_ambient.cpp test_noise.cpp test_transitions.cpp test_countdown.cpp)
  target_include_directories(${variant} PRIVATE ../../components/nixie_tubes)
  target_compile_options(${variant} PRIVATE -Wall -Wextra -Werror -O0 -g ${${variant}_flags})
  target_link_options(${variant} PRIVATE ${${variant}_flags})
  target_link_libraries(${variant} PRIVATE GTest::gtest_main)
  gtest_discover_tests(${variant} TEST_PREFIX ${variant}.)
endforeach()

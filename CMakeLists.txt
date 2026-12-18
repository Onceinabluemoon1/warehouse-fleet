cmake_minimum_required(VERSION 3.16)
project(warehouse_fleet LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(FLEET_SANITIZE "Build with AddressSanitizer and UBSan" OFF)

add_library(fleet_core
  src/messages.cpp
  src/clock.cpp
  src/link_monitor.cpp
  src/command_gate.cpp
  src/net.cpp
  src/fault_injector.cpp
  src/stream_decoder.cpp
  src/lease.cpp
)
target_include_directories(fleet_core PUBLIC include)
target_compile_options(fleet_core PUBLIC -Wall -Wextra -Wpedantic -Werror)
if(FLEET_SANITIZE)
  target_compile_options(fleet_core PUBLIC -fsanitize=address,undefined -fno-omit-frame-pointer)
  target_link_options(fleet_core PUBLIC -fsanitize=address,undefined)
endif()

find_package(Threads REQUIRED)
target_link_libraries(fleet_core PUBLIC Threads::Threads)

include(CTest)
if(BUILD_TESTING)
  include(FetchContent)
  FetchContent_Declare(googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG v1.15.2)
  set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
  FetchContent_MakeAvailable(googletest)

  #Each test binary carries a ctest label.
  function(fleet_test name label)
    add_executable(${name} tests/${name}.cpp)
    target_link_libraries(${name} PRIVATE fleet_core GTest::gtest_main)
    add_test(NAME ${name} COMMAND ${name})
    set_tests_properties(${name} PROPERTIES LABELS ${label})
  endfunction()

  fleet_test(test_messages      ready)
  fleet_test(test_clock         ready)
  fleet_test(test_bounded_queue todo)
  fleet_test(test_link_monitor  todo)
  fleet_test(test_command_gate  todo)
  fleet_test(test_net             ready)
  fleet_test(test_fault_injector  ready)
  fleet_test(test_stream_decoder  todo)
  fleet_test(test_lease           todo)
endif()

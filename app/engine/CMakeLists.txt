cmake_minimum_required(VERSION 3.20)
project(minix_engine CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

option(MINIX_BUILD_TESTS "Build the GoogleTest suite" ON)

include(FetchContent)
find_package(Threads REQUIRED)

# Pinned, header-only HTTP server. No TLS or compression: those libraries are not in the runtime image.
set(HTTPLIB_USE_OPENSSL_IF_AVAILABLE OFF CACHE BOOL "" FORCE)
set(HTTPLIB_USE_ZLIB_IF_AVAILABLE OFF CACHE BOOL "" FORCE)
set(HTTPLIB_USE_BROTLI_IF_AVAILABLE OFF CACHE BOOL "" FORCE)
FetchContent_Declare(httplib
  URL https://github.com/yhirose/cpp-httplib/archive/refs/tags/v0.15.3.tar.gz)
FetchContent_MakeAvailable(httplib)

# Engine sources shared by the binary and the tests.
add_library(minix_core INTERFACE)
target_include_directories(minix_core INTERFACE src)

add_executable(minix-engine src/main.cpp)
target_link_libraries(minix-engine PRIVATE minix_core httplib::httplib Threads::Threads)
# The builder's libstdc++ is newer than the runtime image's, so link it in.
target_link_options(minix-engine PRIVATE -static-libstdc++ -static-libgcc)

if(MINIX_BUILD_TESTS)
  FetchContent_Declare(googletest
    URL https://github.com/google/googletest/archive/refs/tags/v1.14.0.tar.gz)
  FetchContent_MakeAvailable(googletest)

  add_executable(minix-tests tests/smoke_test.cpp)
  target_link_libraries(minix-tests PRIVATE minix_core GTest::gtest_main)
endif()

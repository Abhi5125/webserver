cmake_minimum_required(VERSION 3.10.0)
project(bayareabeavers)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(${CMAKE_SOURCE_DIR} STREQUAL ${CMAKE_BINARY_DIR})
  message(
    FATAL_ERROR
      "In-source builds not allowed.
    Please make a new directory (called a build directory) and run CMake from there.
    You may need to remove CMakeCache.txt.")
endif()

if(CMAKE_BUILD_TYPE STREQUAL "" AND "$ENV{DEVEL_SHELL}" STREQUAL "1")
  message(STATUS "Setting debug build type by default in devel shell")
  set(CMAKE_BUILD_TYPE Debug)
endif()

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

include(CTest)
enable_testing()

include(GoogleTest)
if(EXISTS "/usr/src/googletest")
  add_subdirectory(/usr/src/googletest googletest)
endif()

set(Boost_USE_STATIC_LIBS ON)
find_package(Boost 1.50 REQUIRED COMPONENTS system log log_setup thread)
message(STATUS "Boost version: ${Boost_VERSION}")

find_package(OpenSSL REQUIRED)
find_package(CURL REQUIRED)

# --- Targets ---
add_library(config_parser_lib src/config_parser.cc)
target_include_directories(
  config_parser_lib
  PUBLIC $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>)

add_library(
  webserver_lib
  src/server.cc
  src/session.cc
  src/echo_request_handler.cc
  src/health_request_handler.cc
  src/static_request_handler.cc
  src/config_utils.cc
  src/crud_handler.cc
  src/sleep_request_handler.cc
  src/auth_manager.cc
  src/oauth_handler.cc
  src/user_info_handler.cc)
target_include_directories(
  webserver_lib PUBLIC $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>)
target_link_libraries(
  webserver_lib
  PUBLIC config_parser_lib
         Boost::log_setup
         Boost::log
         Boost::system
         Boost::thread
         OpenSSL::SSL
         OpenSSL::Crypto
         CURL::libcurl)

add_executable(webserver src/server_main.cc src/logger.cc)
target_link_libraries(webserver PRIVATE webserver_lib Boost::log_setup
                                        Boost::log Boost::system Boost::thread)

add_subdirectory(tests)

# Integration test
add_executable(crud_integration_test tests/crud_integration_test.cc)
target_include_directories(crud_integration_test PRIVATE include src)
target_link_libraries(
  crud_integration_test
  PRIVATE webserver_lib
          config_parser_lib
          Boost::system
          Boost::thread
          Boost::log
          Boost::log_setup
          GTest::gtest_main
          pthread)
gtest_discover_tests(crud_integration_test)

include(cmake/CodeCoverageReportConfig.cmake)

generate_coverage_report(
  TARGETS
  webserver
  webserver_lib
  unit_tests
  crud_integration_test
  TESTS
  unit_tests
  crud_integration_test)

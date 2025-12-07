add_executable(
  unit_tests
  request_handler_test.cc
  session_test.cc
  server_test.cc
  config_parser_test.cc
  integration_unit_test.cc
  session_error_test.cc
  session_routing_test.cc
  config_utils_test.cc
  health_request_handler_test.cc
  not_found_handler_test.cc
  crud_handler_test.cc
  multithreaded_test.cc)

# Link against webserver_lib
target_link_libraries(unit_tests PRIVATE webserver_lib config_parser_lib)

# Link against Google Test
target_link_libraries(unit_tests PRIVATE gtest_main)

# Allow CTest to discover and run the tests in this executable
include(GoogleTest)
gtest_discover_tests(unit_tests)

add_test(
  NAME IntegrationTest
  COMMAND python3 ${CMAKE_CURRENT_SOURCE_DIR}/integration_test.py
          ${PROJECT_BINARY_DIR}/bin/webserver
  WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})

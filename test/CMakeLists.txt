foreach(test_target example_pool_test task_data_import_test)
  add_executable(${test_target} ${test_target}.cpp)
  set_property(TARGET ${test_target} PROPERTY CXX_STANDARD 17)
  set_property(TARGET ${test_target} PROPERTY CXX_STANDARD_REQUIRED true)
  target_link_libraries(${test_target} PRIVATE ddop_core tinyxml2::tinyxml2)
endforeach()

add_test(NAME example_v3_pool_round_trip
         COMMAND example_pool_test
                 "${PROJECT_SOURCE_DIR}/examples/EXAMPLE.ddop" 3)

add_test(NAME example_v4_pool_round_trip
         COMMAND example_pool_test
                 "${PROJECT_SOURCE_DIR}/examples/EXAMPLE_V4.ddop" 4)

add_test(NAME task_data_import
         COMMAND task_data_import_test
                 "${PROJECT_SOURCE_DIR}/examples/TASKDATA.XML")

add_executable(ddop_validator_test ddop_validator_test.cpp)
set_property(TARGET ddop_validator_test PROPERTY CXX_STANDARD 17)
set_property(TARGET ddop_validator_test PROPERTY CXX_STANDARD_REQUIRED true)
target_link_libraries(ddop_validator_test PRIVATE ddop_core)

add_test(NAME ddop_validator_rules COMMAND ddop_validator_test)

add_executable(c_export_test c_export_test.cpp)
set_property(TARGET c_export_test PROPERTY CXX_STANDARD 17)
set_property(TARGET c_export_test PROPERTY CXX_STANDARD_REQUIRED true)
target_link_libraries(c_export_test PRIVATE ddop_core)

add_test(NAME c_export COMMAND c_export_test)

add_test(NAME c_export_example_v3
         COMMAND c_export_test "${PROJECT_SOURCE_DIR}/examples/EXAMPLE.ddop" 3)

add_test(NAME c_export_example_v4
         COMMAND c_export_test "${PROJECT_SOURCE_DIR}/examples/EXAMPLE_V4.ddop"
                 4)

add_executable(ddop_files_test ddop_files_test.cpp)
set_property(TARGET ddop_files_test PROPERTY CXX_STANDARD 17)
set_property(TARGET ddop_files_test PROPERTY CXX_STANDARD_REQUIRED true)
target_link_libraries(ddop_files_test PRIVATE ddop_core)

add_test(NAME ddop_files
         COMMAND ddop_files_test "${PROJECT_SOURCE_DIR}/examples/EXAMPLE.ddop"
                 "${PROJECT_SOURCE_DIR}/examples/EXAMPLE_V4.ddop")

add_executable(ddop_info_test ddop_info_test.cpp)
set_property(TARGET ddop_info_test PROPERTY CXX_STANDARD 17)
set_property(TARGET ddop_info_test PROPERTY CXX_STANDARD_REQUIRED true)
target_link_libraries(ddop_info_test PRIVATE ddop_core)

add_test(NAME ddop_info
         COMMAND ddop_info_test "${PROJECT_SOURCE_DIR}/examples/EXAMPLE.ddop"
                 "${PROJECT_SOURCE_DIR}/examples/EXAMPLE_V4.ddop")

add_executable(ddop_cli_test ddop_cli_test.cpp)
set_property(TARGET ddop_cli_test PROPERTY CXX_STANDARD 17)
set_property(TARGET ddop_cli_test PROPERTY CXX_STANDARD_REQUIRED true)
target_link_libraries(ddop_cli_test PRIVATE ddop_core)

add_test(
  NAME ddop_cli
  COMMAND
    ddop_cli_test "${PROJECT_SOURCE_DIR}/examples/EXAMPLE.ddop"
    "${PROJECT_SOURCE_DIR}/examples/EXAMPLE_V4.ddop"
    "${PROJECT_SOURCE_DIR}/examples/TASKDATA.XML"
    "${CMAKE_CURRENT_BINARY_DIR}/ddop_cli_test_files")

# Run the built tool itself, the way a script or a CI job would
add_test(NAME agisoddop_help COMMAND agisoddop --help)
add_test(NAME agisoddop_check_example_v3
         COMMAND agisoddop check "${PROJECT_SOURCE_DIR}/examples/EXAMPLE.ddop")
add_test(NAME agisoddop_check_example_v4
         COMMAND agisoddop check
                 "${PROJECT_SOURCE_DIR}/examples/EXAMPLE_V4.ddop")
add_test(NAME agisoddop_info_example_v4
         COMMAND agisoddop info
                 "${PROJECT_SOURCE_DIR}/examples/EXAMPLE_V4.ddop")
set_tests_properties(agisoddop_info_example_v4
                     PROPERTIES PASS_REGULAR_EXPRESSION "TC version: +4")
add_test(NAME agisoddop_unknown_command COMMAND agisoddop frobnicate)
set_tests_properties(agisoddop_unknown_command PROPERTIES WILL_FAIL true)

# Export both example DDOPs at build time and compile the headers as strict C99
# and as C++, the way firmware would include them
enable_language(C)

add_executable(c_export_writer c_export_writer.cpp)
set_property(TARGET c_export_writer PROPERTY CXX_STANDARD 17)
set_property(TARGET c_export_writer PROPERTY CXX_STANDARD_REQUIRED true)
target_link_libraries(c_export_writer PRIVATE ddop_core)

add_custom_target(c_export_header_tests
                  COMMENT "C/C++ header export tests are built")

foreach(version 3 4)
  if(version EQUAL 3)
    set(EXAMPLE_DDOP "${PROJECT_SOURCE_DIR}/examples/EXAMPLE.ddop")
  else()
    set(EXAMPLE_DDOP "${PROJECT_SOURCE_DIR}/examples/EXAMPLE_V4.ddop")
  endif()
  set(HEADER_DIR "${CMAKE_CURRENT_BINARY_DIR}/exported_v${version}")

  add_custom_command(
    OUTPUT "${HEADER_DIR}/example_ddop.h"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${HEADER_DIR}"
    COMMAND c_export_writer "${EXAMPLE_DDOP}" ${version}
            "${HEADER_DIR}/example_ddop.h"
    DEPENDS c_export_writer "${EXAMPLE_DDOP}"
    COMMENT "Exporting ${EXAMPLE_DDOP} as a version ${version} C header")

  add_executable(c_export_header_c_v${version}_test
                 c_export_header_test.c "${HEADER_DIR}/example_ddop.h")
  set_property(TARGET c_export_header_c_v${version}_test PROPERTY C_STANDARD 99)
  set_property(TARGET c_export_header_c_v${version}_test
               PROPERTY C_STANDARD_REQUIRED true)
  set_property(TARGET c_export_header_c_v${version}_test PROPERTY C_EXTENSIONS
                                                                  false)
  target_include_directories(c_export_header_c_v${version}_test
                             PRIVATE "${HEADER_DIR}")

  add_executable(c_export_header_cpp_v${version}_test
                 c_export_header_cpp_test.cpp "${HEADER_DIR}/example_ddop.h")
  set_property(TARGET c_export_header_cpp_v${version}_test PROPERTY CXX_STANDARD
                                                                    17)
  set_property(TARGET c_export_header_cpp_v${version}_test
               PROPERTY CXX_STANDARD_REQUIRED true)
  target_include_directories(c_export_header_cpp_v${version}_test
                             PRIVATE "${HEADER_DIR}")
  target_link_libraries(c_export_header_cpp_v${version}_test
                        PRIVATE isobus::Isobus isobus::Utility)

  if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(c_export_header_c_v${version}_test
                           PRIVATE -Wall -Wextra -pedantic -Werror)
  endif()

  add_dependencies(c_export_header_tests c_export_header_c_v${version}_test
                   c_export_header_cpp_v${version}_test)

  add_test(NAME c_export_header_c_v${version}
           COMMAND c_export_header_c_v${version}_test "${EXAMPLE_DDOP}"
                   ${version})
  add_test(NAME c_export_header_cpp_v${version}
           COMMAND c_export_header_cpp_v${version}_test)
endforeach()

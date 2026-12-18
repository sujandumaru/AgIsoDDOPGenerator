foreach(test_target example_pool_test task_data_import_test)
  add_executable(${test_target} ${test_target}.cpp
                                ${PROJECT_SOURCE_DIR}/src/task_data_import.cpp)
  set_property(TARGET ${test_target} PROPERTY CXX_STANDARD 17)
  set_property(TARGET ${test_target} PROPERTY CXX_STANDARD_REQUIRED true)
  target_include_directories(${test_target}
                             PRIVATE ${PROJECT_SOURCE_DIR}/include)
  target_link_libraries(${test_target} PRIVATE isobus::Isobus isobus::Utility
                                               tinyxml2::tinyxml2)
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

add_executable(
  ddop_validator_test ddop_validator_test.cpp
                      "${PROJECT_SOURCE_DIR}/src/ddop_validator.cpp")
set_property(TARGET ddop_validator_test PROPERTY CXX_STANDARD 17)
set_property(TARGET ddop_validator_test PROPERTY CXX_STANDARD_REQUIRED true)
target_include_directories(ddop_validator_test
                           PRIVATE "${PROJECT_SOURCE_DIR}/include")
target_link_libraries(ddop_validator_test PRIVATE isobus::Isobus
                                                  isobus::Utility)

add_test(NAME ddop_validator_rules COMMAND ddop_validator_test)

add_executable(c_export_test c_export_test.cpp
                             "${PROJECT_SOURCE_DIR}/src/c_export.cpp")
set_property(TARGET c_export_test PROPERTY CXX_STANDARD 17)
set_property(TARGET c_export_test PROPERTY CXX_STANDARD_REQUIRED true)
target_include_directories(c_export_test
                           PRIVATE "${PROJECT_SOURCE_DIR}/include")
target_link_libraries(c_export_test PRIVATE isobus::Isobus isobus::Utility)

add_test(NAME c_export COMMAND c_export_test)

add_test(NAME c_export_example_v3
         COMMAND c_export_test "${PROJECT_SOURCE_DIR}/examples/EXAMPLE.ddop" 3)

add_test(NAME c_export_example_v4
         COMMAND c_export_test "${PROJECT_SOURCE_DIR}/examples/EXAMPLE_V4.ddop"
                 4)

# The firmware loader example keeps a header exported from EXAMPLE.ddop. Export
# it again and check the kept one still matches.
add_executable(exported_header_check exported_header_check.cpp
                                     "${PROJECT_SOURCE_DIR}/src/c_export.cpp")
set_property(TARGET exported_header_check PROPERTY CXX_STANDARD 17)
set_property(TARGET exported_header_check PROPERTY CXX_STANDARD_REQUIRED true)
target_include_directories(exported_header_check
                           PRIVATE "${PROJECT_SOURCE_DIR}/include")
target_link_libraries(exported_header_check PRIVATE isobus::Isobus
                                                    isobus::Utility)

add_test(
  NAME firmware_loader_header_up_to_date
  COMMAND
    exported_header_check "${PROJECT_SOURCE_DIR}/examples/EXAMPLE.ddop" 3
    "${PROJECT_SOURCE_DIR}/examples/firmware_loader/generated/example_ddop.h")

# Export both example DDOPs at build time and compile the headers as strict C99
# and as C++, the way firmware would include them
enable_language(C)

add_executable(c_export_writer c_export_writer.cpp
                               "${PROJECT_SOURCE_DIR}/src/c_export.cpp")
set_property(TARGET c_export_writer PROPERTY CXX_STANDARD 17)
set_property(TARGET c_export_writer PROPERTY CXX_STANDARD_REQUIRED true)
target_include_directories(c_export_writer
                           PRIVATE "${PROJECT_SOURCE_DIR}/include")
target_link_libraries(c_export_writer PRIVATE isobus::Isobus isobus::Utility)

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

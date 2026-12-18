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

add_executable(ddop_file_test ddop_file_test.cpp
                              "${PROJECT_SOURCE_DIR}/src/ddop_file.cpp")
set_property(TARGET ddop_file_test PROPERTY CXX_STANDARD 17)
set_property(TARGET ddop_file_test PROPERTY CXX_STANDARD_REQUIRED true)
target_include_directories(ddop_file_test
                           PRIVATE "${PROJECT_SOURCE_DIR}/include")
target_link_libraries(ddop_file_test PRIVATE isobus::Isobus isobus::Utility)

add_test(NAME ddop_file_version_detection
         COMMAND ddop_file_test "${PROJECT_SOURCE_DIR}/examples")

add_executable(
  ddop_summary_test
  ddop_summary_test.cpp "${PROJECT_SOURCE_DIR}/src/ddop_summary.cpp"
  "${PROJECT_SOURCE_DIR}/src/ddop_file.cpp")
set_property(TARGET ddop_summary_test PROPERTY CXX_STANDARD 17)
set_property(TARGET ddop_summary_test PROPERTY CXX_STANDARD_REQUIRED true)
target_include_directories(ddop_summary_test
                           PRIVATE "${PROJECT_SOURCE_DIR}/include")
target_link_libraries(ddop_summary_test PRIVATE isobus::Isobus isobus::Utility)

add_test(NAME ddop_summary COMMAND ddop_summary_test
                                   "${PROJECT_SOURCE_DIR}/examples")

add_executable(recent_files_test recent_files_test.cpp
                                 "${PROJECT_SOURCE_DIR}/src/recent_files.cpp")
set_property(TARGET recent_files_test PROPERTY CXX_STANDARD 17)
set_property(TARGET recent_files_test PROPERTY CXX_STANDARD_REQUIRED true)
target_include_directories(recent_files_test
                           PRIVATE "${PROJECT_SOURCE_DIR}/include")

add_test(NAME recent_files COMMAND recent_files_test)

add_executable(
  ddop_diff_test
  ddop_diff_test.cpp "${PROJECT_SOURCE_DIR}/src/ddop_diff.cpp"
  "${PROJECT_SOURCE_DIR}/src/ddop_summary.cpp"
  "${PROJECT_SOURCE_DIR}/src/ddop_file.cpp")
set_property(TARGET ddop_diff_test PROPERTY CXX_STANDARD 17)
set_property(TARGET ddop_diff_test PROPERTY CXX_STANDARD_REQUIRED true)
target_include_directories(ddop_diff_test
                           PRIVATE "${PROJECT_SOURCE_DIR}/include")
target_link_libraries(ddop_diff_test PRIVATE isobus::Isobus isobus::Utility)

add_test(NAME ddop_diff COMMAND ddop_diff_test "${PROJECT_SOURCE_DIR}/examples")

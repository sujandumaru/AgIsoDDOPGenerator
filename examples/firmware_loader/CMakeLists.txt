cmake_minimum_required(VERSION 3.16)

# Builds on its own, apart from the editor: cmake -S examples/firmware_loader
project(
  firmware_loader_example
  LANGUAGES CXX
  DESCRIPTION
    "Loads a DDOP exported from AgIsoDDOPGenerator into AgIsoStack++'s TC client"
)

set(AGISOSTACK_DIR
    "${CMAKE_CURRENT_SOURCE_DIR}/../../submodules/agisostack"
    CACHE PATH "AgIsoStack++ source folder; empty to use an installed isobus")

# The platform's usual driver, plus VirtualCAN for the self test
if(NOT CAN_DRIVER)
  if(WIN32)
    set(CAN_DRIVER "WindowsPCANBasic;VirtualCAN")
  elseif(APPLE)
    set(CAN_DRIVER "MacCANPCAN;VirtualCAN")
  else()
    set(CAN_DRIVER "SocketCAN;VirtualCAN")
  endif()
endif()

set(THREADS_PREFER_PTHREAD_FLAG ON)
find_package(Threads REQUIRED)

if(AGISOSTACK_DIR AND EXISTS "${AGISOSTACK_DIR}/CMakeLists.txt")
  # Keep the stack's own unit tests out of this build
  set(BUILD_TESTING OFF)
  add_subdirectory("${AGISOSTACK_DIR}" agisostack)
else()
  find_package(isobus REQUIRED)
endif()

# The firmware: the sprayer and the code that hands the exported pool to the TC
# client. The header in generated/ is File > Export as C/C++ of
# examples/EXAMPLE.ddop.
add_library(sprayer_firmware STATIC sprayer.cpp firmware_loader.cpp)
target_compile_features(sprayer_firmware PUBLIC cxx_std_11)
set_target_properties(sprayer_firmware PROPERTIES CXX_EXTENSIONS OFF)
target_include_directories(
  sprayer_firmware PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}"
                          "${CMAKE_CURRENT_SOURCE_DIR}/generated")
target_link_libraries(sprayer_firmware PUBLIC isobus::Isobus isobus::Utility
                                              Threads::Threads)

add_executable(firmware_loader main.cpp)
set_target_properties(firmware_loader PROPERTIES CXX_EXTENSIONS OFF)
target_link_libraries(firmware_loader PRIVATE sprayer_firmware
                                              isobus::HardwareIntegration)

# Runs the sprayer against AgIsoStack++'s TC server, both in this process on one
# virtual CAN bus, so it needs no hardware
if("VirtualCAN" IN_LIST CAN_DRIVER)
  enable_testing()
  add_executable(firmware_loader_self_test self_test.cpp)
  set_target_properties(firmware_loader_self_test PROPERTIES CXX_EXTENSIONS OFF)
  target_link_libraries(firmware_loader_self_test
                        PRIVATE sprayer_firmware isobus::HardwareIntegration)
  add_test(NAME firmware_loader_self_test COMMAND firmware_loader_self_test)
  set_tests_properties(firmware_loader_self_test PROPERTIES TIMEOUT 120)
endif()

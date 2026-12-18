cmake_minimum_required(VERSION 3.16)

set(CMAKE_OSX_DEPLOYMENT_TARGET
    "11.0"
    CACHE STRING "Minimum macOS version the binary supports")

project(
  AgIsoDDOPGenerator
  VERSION 1.3.0
  LANGUAGES CXX
  DESCRIPTION "DDOP Generator based on AgIsoStack++")

add_library(ddop_core STATIC)
set_property(TARGET ddop_core PROPERTY CXX_STANDARD 17)
set_property(TARGET ddop_core PROPERTY CXX_STANDARD_REQUIRED true)

add_executable(AgIsoDDOPGenerator)
set_property(TARGET AgIsoDDOPGenerator PROPERTY CXX_STANDARD 17)
set_property(TARGET AgIsoDDOPGenerator PROPERTY CXX_STANDARD_REQUIRED true)

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)
set(CPACK_DEBIAN_FILENAME DEB-DEFAULT)
set(CPACK_COMPONENTS_GROUPING ALL_COMPONENTS_IN_ONE)
set(CPACK_PACKAGE_VENDOR "Open-Agriculture")
set(CPACK_PACKAGE_CONTACT "delgrossoengineering@protonmail.com")
set(CPACK_DEBIAN_PACKAGE_HOMEPAGE "https://github.com/Open-Agriculture")
set(CPACK_PACKAGE_VERSION ${CMAKE_PROJECT_VERSION})
if(CPack_CMake_INCLUDED EQUAL 1)
  include(CPack)
endif()

set(THREADS_PREFER_PTHREAD_FLAG ON)
find_package(Threads REQUIRED)
find_package(OpenGL REQUIRED)

set(BUILD_TESTING OFF)
add_subdirectory(submodules/agisostack)
set(SDL_STATIC
    ON
    CACHE BOOL "" FORCE)
add_subdirectory(submodules/sdl EXCLUDE_FROM_ALL)
add_subdirectory(submodules/tinyxml2 EXCLUDE_FROM_ALL)

# The DDOP logic that needs no window, shared by the editor and the tests
target_sources(
  ddop_core
  PRIVATE src/ddop_validator.cpp src/task_data_import.cpp src/c_export.cpp
          src/ddop_files.cpp src/ddop_info.cpp src/ddop_cli.cpp)
set_property(
  SOURCE src/ddop_cli.cpp
  APPEND
  PROPERTY COMPILE_DEFINITIONS AGISODDOP_VERSION="${PROJECT_VERSION}")
target_include_directories(ddop_core PUBLIC "include")
target_link_libraries(
  ddop_core
  PUBLIC isobus::Isobus isobus::Utility
  PRIVATE tinyxml2::tinyxml2)

target_sources(
  AgIsoDDOPGenerator
  PRIVATE src/main.cpp
          src/gui.cpp
          src/section_layout.cpp
          submodules/imgui/imgui.cpp
          submodules/imgui/imgui_demo.cpp
          submodules/imgui/imgui_draw.cpp
          submodules/imgui/imgui_tables.cpp
          submodules/imgui/imgui_widgets.cpp
          submodules/imgui/backends/imgui_impl_sdl3.cpp
          submodules/imgui/backends/imgui_impl_opengl3.cpp)

if(WIN32)
  target_sources(AgIsoDDOPGenerator PRIVATE res/AgIsoDDOPGenerator.rc)
endif()

target_include_directories(AgIsoDDOPGenerator PUBLIC "include" submodules/imgui
                                                     submodules/imgui/backends)

target_link_libraries(
  AgIsoDDOPGenerator PRIVATE ddop_core isobus::Isobus isobus::Utility
                             OpenGL::GL SDL3::SDL3-static ${CMAKE_DL_LIBS})

# The command-line tool: the same DDOP logic, with no window, for scripts, CI
# and firmware builds
add_executable(agisoddop src/cli/main.cpp)
set_property(TARGET agisoddop PROPERTY CXX_STANDARD 17)
set_property(TARGET agisoddop PROPERTY CXX_STANDARD_REQUIRED true)
target_link_libraries(agisoddop PRIVATE ddop_core)

enable_testing()
include(cmake/AgIsoDDOPGenerator.cmake)
add_subdirectory(test)

install(TARGETS AgIsoDDOPGenerator agisoddop RUNTIME DESTINATION bin)
install(FILES cmake/AgIsoDDOPGenerator.cmake
        DESTINATION ${CMAKE_INSTALL_DATADIR}/agisoddop/cmake)

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  install(FILES packaging/agisoddopgenerator.desktop
          DESTINATION "${CMAKE_INSTALL_DATADIR}/applications")
  install(FILES packaging/agisoddopgenerator.xml
          DESTINATION "${CMAKE_INSTALL_DATADIR}/mime/packages")
  install(FILES packaging/agisoddopgenerator.svg
          DESTINATION "${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps")
  install(
    FILES packaging/agisoddopgenerator.svg
    DESTINATION "${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/mimetypes"
    RENAME application-x-iso11783-ddop.svg)
endif()

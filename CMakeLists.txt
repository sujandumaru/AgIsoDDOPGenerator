cmake_minimum_required(VERSION 3.16)

set(CMAKE_OSX_DEPLOYMENT_TARGET
    "11.0"
    CACHE STRING "Minimum macOS version the binary supports")

project(
  AgIsoDDOPGenerator
  VERSION 1.3.0
  LANGUAGES CXX
  DESCRIPTION "DDOP Generator based on AgIsoStack++")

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

# The browser build gets WebGL from Emscripten, and builds without -pthread so
# the page runs without the cross-origin isolation headers GitHub Pages can't
# send. The stack's mutexes then compile to no-ops, which is safe because the
# editor never starts a thread.
if(NOT EMSCRIPTEN)
  set(THREADS_PREFER_PTHREAD_FLAG ON)
  find_package(Threads REQUIRED)
  find_package(OpenGL REQUIRED)
endif()

set(BUILD_TESTING OFF)
add_subdirectory(submodules/agisostack)
set(SDL_STATIC
    ON
    CACHE BOOL "" FORCE)
add_subdirectory(submodules/sdl EXCLUDE_FROM_ALL)
add_subdirectory(submodules/tinyxml2 EXCLUDE_FROM_ALL)

target_sources(
  AgIsoDDOPGenerator
  PRIVATE src/main.cpp
          src/gui.cpp
          src/browser_files.cpp
          src/section_layout.cpp
          src/ddop_validator.cpp
          src/ddop_file.cpp
          src/ddop_summary.cpp
          src/recent_files.cpp
          src/task_data_import.cpp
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
  AgIsoDDOPGenerator PRIVATE isobus::Isobus isobus::Utility SDL3::SDL3-static
                             tinyxml2::tinyxml2 ${CMAKE_DL_LIBS})

if(EMSCRIPTEN)
  # Build a page, AgIsoDDOPGenerator.html, around web/shell.html, with the .js
  # and .wasm files beside it.
  target_sources(AgIsoDDOPGenerator PRIVATE src/browser_file_dialogs.cpp)
  set_target_properties(AgIsoDDOPGenerator PROPERTIES SUFFIX ".html")
  target_link_options(
    AgIsoDDOPGenerator PRIVATE -sMIN_WEBGL_VERSION=2 -sMAX_WEBGL_VERSION=2
    -sALLOW_MEMORY_GROWTH=1 "--shell-file=${PROJECT_SOURCE_DIR}/web/shell.html")
  set_property(
    TARGET AgIsoDDOPGenerator
    APPEND
    PROPERTY LINK_DEPENDS "${PROJECT_SOURCE_DIR}/web/shell.html")
else()
  target_link_libraries(AgIsoDDOPGenerator PRIVATE OpenGL::GL)

  # The tests run on the build machine, which a browser build is not
  enable_testing()
  add_subdirectory(test)
endif()

install(TARGETS AgIsoDDOPGenerator RUNTIME DESTINATION bin)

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

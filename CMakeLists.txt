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

target_sources(
  AgIsoDDOPGenerator
  PRIVATE src/main.cpp
          src/gui.cpp
          src/section_layout.cpp
          src/ddop_validator.cpp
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
  AgIsoDDOPGenerator
  PRIVATE isobus::Isobus isobus::Utility OpenGL::GL SDL3::SDL3-static
          tinyxml2::tinyxml2 ${CMAKE_DL_LIBS})

enable_testing()
add_subdirectory(test)

install(TARGETS AgIsoDDOPGenerator RUNTIME DESTINATION bin
                                           COMPONENT Application)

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

# Windows installer. After building, run `cpack -C Release` in the build
# directory to get an unsigned NSIS installer with a Start menu entry and an
# uninstaller. Only the Application component goes in, so AgIsoStack++'s headers
# and libraries stay out of it.
if(WIN32)
  set(CPACK_GENERATOR "NSIS")
  set(CPACK_VERBATIM_VARIABLES ON)
  set(CPACK_INSTALL_CMAKE_PROJECTS
      "${CMAKE_BINARY_DIR};${PROJECT_NAME};Application;/")
  set(CPACK_PACKAGE_INSTALL_DIRECTORY "AgIsoDDOPGenerator")
  # A registry key without the version lets a newer installer find and remove
  # the older one.
  set(CPACK_PACKAGE_INSTALL_REGISTRY_KEY "AgIsoDDOPGenerator")
  set(CPACK_PACKAGE_EXECUTABLES "AgIsoDDOPGenerator" "AgIsoDDOP Generator")
  set(CPACK_RESOURCE_FILE_LICENSE "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE")
  set(CPACK_NSIS_PACKAGE_NAME "AgIsoDDOP Generator")
  set(CPACK_NSIS_DISPLAY_NAME "AgIsoDDOP Generator")
  set(CPACK_NSIS_INSTALL_ROOT "$PROGRAMFILES64")
  set(CPACK_NSIS_MUI_ICON
      "${CMAKE_CURRENT_SOURCE_DIR}/res/AgIsoDDOPGenerator.ico")
  set(CPACK_NSIS_MUI_UNIICON
      "${CMAKE_CURRENT_SOURCE_DIR}/res/AgIsoDDOPGenerator.ico")
  set(CPACK_NSIS_INSTALLED_ICON_NAME "bin\\AgIsoDDOPGenerator.exe")
  set(CPACK_NSIS_URL_INFO_ABOUT
      "https://github.com/Open-Agriculture/AgIsoDDOPGenerator")
  set(CPACK_NSIS_HELP_LINK
      "https://github.com/Open-Agriculture/AgIsoDDOPGenerator/issues")
  set(CPACK_NSIS_ENABLE_UNINSTALL_BEFORE_INSTALL ON)
  set(CPACK_NSIS_MANIFEST_DPI_AWARE ON)
  # Double-clicking a .ddop opens it, and the uninstaller removes that again
  file(READ packaging/windows/file_association_install.nsh
       CPACK_NSIS_EXTRA_INSTALL_COMMANDS)
  file(READ packaging/windows/file_association_uninstall.nsh
       CPACK_NSIS_EXTRA_UNINSTALL_COMMANDS)
  include(CPack)
endif()

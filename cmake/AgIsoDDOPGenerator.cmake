# Generates a C header from a DDOP file at build time with the agisoddop
# command-line tool, so firmware keeps the .ddop file as its source and the
# header always matches it.
#
# include(path/to/AgIsoDDOPGenerator.cmake) agisoddop_export_c_header(<target>
# DDOP <file.ddop> HEADER <file.h> [TC_VERSION 3|4] [PREFIX <name>])
#
# DDOP is relative to the current source folder and HEADER to the current build
# folder. The header is rebuilt whenever the DDOP changes, and its folder is
# added to the target's include path, so the target can #include it by name.
# TC_VERSION is the task controller version to export at; without it the header
# keeps the version the DDOP was saved at. PREFIX names the header's macros and
# defaults to the header's file name, as in the editor's export. Call it in the
# same CMakeLists.txt that creates the target.
#
# The tool is the agisoddop target when this build has one. Otherwise it is
# found on the PATH, or set AGISODDOP_EXECUTABLE to its full path, for example
# when cross-compiling.
function(agisoddop_export_c_header target)
  cmake_parse_arguments(ARG "" "DDOP;HEADER;TC_VERSION;PREFIX" "" ${ARGN})

  if(ARG_UNPARSED_ARGUMENTS)
    message(
      FATAL_ERROR
        "agisoddop_export_c_header: unknown arguments ${ARG_UNPARSED_ARGUMENTS}"
    )
  endif()
  if(NOT TARGET ${target})
    message(FATAL_ERROR "agisoddop_export_c_header: ${target} is not a target")
  endif()
  if(NOT ARG_DDOP OR NOT ARG_HEADER)
    message(FATAL_ERROR "agisoddop_export_c_header: DDOP and HEADER are needed")
  endif()

  set(tool_arguments)
  if(DEFINED ARG_TC_VERSION)
    if(NOT ARG_TC_VERSION MATCHES "^[34]$")
      message(
        FATAL_ERROR "agisoddop_export_c_header: TC_VERSION must be 3 or 4")
    endif()
    list(APPEND tool_arguments --tc-version ${ARG_TC_VERSION})
  endif()
  if(DEFINED ARG_PREFIX)
    list(APPEND tool_arguments --prefix "${ARG_PREFIX}")
  endif()

  if(AGISODDOP_EXECUTABLE)
    set(tool "${AGISODDOP_EXECUTABLE}")
    set(tool_dependency)
  elseif(TARGET agisoddop)
    set(tool agisoddop)
    set(tool_dependency agisoddop)
  else()
    find_program(AGISODDOP_EXECUTABLE agisoddop)
    if(NOT AGISODDOP_EXECUTABLE)
      message(
        FATAL_ERROR
          "agisoddop_export_c_header: agisoddop was not found. Put it on the "
          "PATH or set AGISODDOP_EXECUTABLE to its full path.")
    endif()
    set(tool "${AGISODDOP_EXECUTABLE}")
    set(tool_dependency)
  endif()

  get_filename_component(ddop "${ARG_DDOP}" ABSOLUTE BASE_DIR
                         "${CMAKE_CURRENT_SOURCE_DIR}")
  get_filename_component(header "${ARG_HEADER}" ABSOLUTE BASE_DIR
                         "${CMAKE_CURRENT_BINARY_DIR}")
  get_filename_component(header_folder "${header}" DIRECTORY)
  get_filename_component(header_name "${header}" NAME)

  add_custom_command(
    OUTPUT "${header}"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${header_folder}"
    COMMAND ${tool} export-c "${ddop}" "${header}" ${tool_arguments}
    DEPENDS "${ddop}" ${tool_dependency}
    COMMENT "Exporting ${ARG_DDOP} as ${header_name}"
    VERBATIM)

  target_sources(${target} PRIVATE "${header}")
  target_include_directories(${target} PRIVATE "${header_folder}")
endfunction()

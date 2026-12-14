# A configuration-only build directory, independent of the cross toolchain.
if(DEFINED CSCONFIG_PROJECT_INPUTS)
  file(READ "${CSCONFIG_PROJECT_INPUTS}" _selection)
  string(JSON _board_id GET "${_selection}" board id)
  string(JSON _board_profile GET "${_selection}" board profile)
  set(CSCONFIG_BOARD "${_board_id}:${_board_profile}")
endif()
if(DEFINED CSCONFIG_CONFIGURED_BOARD AND NOT CSCONFIG_BOARD STREQUAL CSCONFIG_CONFIGURED_BOARD)
  set(CSCONFIG_BOARD "${CSCONFIG_CONFIGURED_BOARD}" CACHE STRING "Board configuration for this workspace" FORCE)
  message(FATAL_ERROR "This build directory belongs to ${CSCONFIG_CONFIGURED_BOARD}. Choose a new build directory.")
endif()

include("${CMAKE_CURRENT_LIST_DIR}/selected-board.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/ensure-host.cmake")

if(NOT DEFINED CSCONFIG_PROJECT_INPUTS)
  find_package(Python3 REQUIRED COMPONENTS Interpreter)
  set(CSCONFIG_PROJECT_INPUTS "${CMAKE_BINARY_DIR}/csconfig-inputs.json")
  execute_process(
    COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_LIST_DIR}/ProjectInit/project.py"
            resolve --repo-root "${CMAKE_SOURCE_DIR}" --board "${CSCONFIG_BOARD}"
            --output "${CSCONFIG_PROJECT_INPUTS}"
    ENCODING UTF-8 COMMAND_ERROR_IS_FATAL ANY)
endif()

file(WRITE "${CMAKE_BINARY_DIR}/csconfig-configuring" "Reconfigure the project to complete publication.\n")
csconfig_resolve_selected_board("${CSCONFIG_PROJECT_INPUTS}")

csconfig_ensure_host()
file(WRITE "${CMAKE_BINARY_DIR}/csconfig-host.txt" "${CSCONFIG_CLI_EXE}\n")

execute_process(
  COMMAND "${CSCONFIG_CLI_EXE}" --host nuttx configure-selected
          --workspace "${CMAKE_BINARY_DIR}" --inputs "${CSCONFIG_PROJECT_INPUTS}"
  ENCODING UTF-8 COMMAND_ERROR_IS_FATAL ANY)

file(STRINGS "${CMAKE_BINARY_DIR}/catalog/software-inputs.txt" _software_inputs ENCODING UTF-8)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${_software_inputs})
set(CSCONFIG_CONFIGURED_BOARD "${CSCONFIG_BOARD}" CACHE INTERNAL "CSConfig workspace board")

if(WIN32 AND DEFINED CSCONFIG_WPF_EXE AND NOT "${CSCONFIG_WPF_EXE}" STREQUAL "")
  add_custom_target(menuconfig
    COMMAND "${CSCONFIG_WPF_EXE}" --host nuttx --workspace "${CMAKE_BINARY_DIR}"
    USES_TERMINAL VERBATIM)
endif()
add_custom_target(config-header
  COMMAND "${CSCONFIG_CLI_EXE}" --host nuttx export-header --workspace "${CMAKE_BINARY_DIR}"
  USES_TERMINAL VERBATIM)
if(DEFINED CSCONFIG_BOARD_MANIFEST)
  add_custom_target(devicetree
    COMMAND "${CSCONFIG_CLI_EXE}" --host nuttx export-devicetree --workspace "${CMAKE_BINARY_DIR}" --dtb-out "${CMAKE_BINARY_DIR}/dtb"
    USES_TERMINAL VERBATIM)
  add_custom_target(dtb DEPENDS devicetree)
endif()

file(REMOVE "${CMAKE_BINARY_DIR}/csconfig-configuring")

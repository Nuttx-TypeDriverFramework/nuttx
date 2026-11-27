# A configuration-only build directory, independent of the cross toolchain.
if(DEFINED CSCONFIG_PROJECT_INPUTS)
  file(READ "${CSCONFIG_PROJECT_INPUTS}" _selection)
  string(JSON CSCONFIG_BOARD GET "${_selection}" boardConfig)
endif()
if(DEFINED CSCONFIG_CONFIGURED_BOARD AND NOT CSCONFIG_BOARD STREQUAL CSCONFIG_CONFIGURED_BOARD)
  set(CSCONFIG_BOARD "${CSCONFIG_CONFIGURED_BOARD}" CACHE STRING "Board configuration for this workspace" FORCE)
  message(FATAL_ERROR "This build directory belongs to ${CSCONFIG_CONFIGURED_BOARD}. Choose a new build directory.")
endif()
include("${CMAKE_CURRENT_LIST_DIR}/selected-board.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/ensure-host.cmake")
if(DEFINED CSCONFIG_PROJECT_INPUTS)
  file(WRITE "${CMAKE_BINARY_DIR}/csconfig-configuring" "Reconfigure the project to complete publication.\n")
  csconfig_resolve_selected_board("${CSCONFIG_PROJECT_INPUTS}")
  string(JSON _baseline GET "${_selection}" board defconfig)
elseif(DEFINED CSCONFIG_BOARD_MANIFEST)
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    "${CSCONFIG_BOARD_MANIFEST}" "${CSCONFIG_SOC_MANIFEST}")
  file(READ "${CSCONFIG_BOARD_MANIFEST}" _board_metadata)
  string(JSON _config_root GET "${_board_metadata}" boardConfigRoot)
  get_filename_component(_board_root "${CSCONFIG_BOARD_MANIFEST}" DIRECTORY)
  set(_baseline "${_board_root}/${_config_root}/${CSCONFIG_BOARD_PROFILE}/defconfig")
endif()

csconfig_ensure_host()
file(WRITE "${CMAKE_BINARY_DIR}/csconfig-host.txt" "${CSCONFIG_CLI_EXE}\n")

if(DEFINED CSCONFIG_PROJECT_INPUTS)
  set(_configure_args --host nuttx configure-selected --workspace "${CMAKE_BINARY_DIR}" --inputs "${CSCONFIG_PROJECT_INPUTS}")
elseif(DEFINED CSCONFIG_BOARD_MANIFEST)
  set(_configure_args --host nuttx configure-workspace --workspace "${CMAKE_BINARY_DIR}" --source-root "${CMAKE_SOURCE_DIR}"
    --board "${CSCONFIG_BOARD}" --baseline "${_baseline}"
    --board-manifest "${CSCONFIG_BOARD_MANIFEST}" --soc-manifest "${CSCONFIG_SOC_MANIFEST}")
elseif(DEFINED _baseline)
  set(_configure_args --host nuttx configure-workspace --workspace "${CMAKE_BINARY_DIR}" --source-root "${CMAKE_SOURCE_DIR}"
    --board "${CSCONFIG_BOARD}" --baseline "${_baseline}")
else()
  set(_configure_args --host nuttx configure-workspace --workspace "${CMAKE_BINARY_DIR}" --source-root "${CMAKE_SOURCE_DIR}"
    --board "${CSCONFIG_BOARD}")
endif()
execute_process(COMMAND "${CSCONFIG_CLI_EXE}" ${_configure_args}
  ENCODING UTF-8 COMMAND_ERROR_IS_FATAL ANY)
if(DEFINED CSCONFIG_PROJECT_INPUTS)
  file(STRINGS "${CMAKE_BINARY_DIR}/catalog/software-inputs.txt" _software_inputs ENCODING UTF-8)
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${_software_inputs})
endif()
set(CSCONFIG_CONFIGURED_BOARD "${CSCONFIG_BOARD}" CACHE INTERNAL "CSConfig workspace board")

add_custom_target(menuconfig
  COMMAND "${CSCONFIG_WPF_EXE}" --host nuttx --workspace "${CMAKE_BINARY_DIR}"
  USES_TERMINAL VERBATIM)
add_custom_target(config-header
  COMMAND "${CSCONFIG_CLI_EXE}" --host nuttx export-header --workspace "${CMAKE_BINARY_DIR}"
  USES_TERMINAL VERBATIM)
if(DEFINED CSCONFIG_BOARD_MANIFEST)
  add_custom_target(devicetree
    COMMAND "${CSCONFIG_CLI_EXE}" --host nuttx export-devicetree --workspace "${CMAKE_BINARY_DIR}" --dtb-out "${CMAKE_BINARY_DIR}/dtb"
    USES_TERMINAL VERBATIM)
  add_custom_target(dtb DEPENDS devicetree)
endif()

if(DEFINED CSCONFIG_PROJECT_INPUTS)
  file(REMOVE "${CMAKE_BINARY_DIR}/csconfig-configuring")
endif()

# A configuration-only build directory, independent of the cross toolchain.
find_program(_dotnet dotnet REQUIRED)
if(DEFINED CSCONFIG_PROJECT_INPUTS)
  file(READ "${CSCONFIG_PROJECT_INPUTS}" _selection)
  string(JSON CSCONFIG_BOARD GET "${_selection}" boardConfig)
  string(JSON _board_module GET "${_selection}" board module)
  if(_board_module MATCHES "NuttxModule::IcsH723Board$" AND CSCONFIG_BOARD MATCHES ":typed-base$")
    set(CSCONFIG_BOARD "ics-stm32h723zg:typed-base")
  endif()
  set(_selected_host "-p:SelectedWorkspace=true")
endif()
if(DEFINED CSCONFIG_CONFIGURED_BOARD AND NOT CSCONFIG_BOARD STREQUAL CSCONFIG_CONFIGURED_BOARD)
  set(CSCONFIG_BOARD "${CSCONFIG_CONFIGURED_BOARD}" CACHE STRING "Board configuration for this workspace" FORCE)
  message(FATAL_ERROR "This build directory belongs to ${CSCONFIG_CONFIGURED_BOARD}. Choose a new build directory.")
endif()
if(CSCONFIG_BOARD STREQUAL "ics-stm32h723zg:typed-base")
  if(DEFINED CSCONFIG_PROJECT_INPUTS)
    include("${CMAKE_CURRENT_LIST_DIR}/selected-board.cmake")
    csconfig_generate_selected_board("${CSCONFIG_PROJECT_INPUTS}" "${CMAKE_BINARY_DIR}/board-tree")
  else()
    set(_board_host "${CMAKE_SOURCE_DIR}/modules/boards/ics/ics-stm32h723zg/host")
    generate_board_tree("${_board_host}/board.cs" "${_board_host}"
      "${CMAKE_SOURCE_DIR}/modules/soc/st/stm32/h7/host" "${CMAKE_BINARY_DIR}/board-tree")
  endif()
endif()
set(_editor "${CMAKE_CURRENT_LIST_DIR}/Wpf/CSConfig.Wpf.csproj")
set(_artifacts "${CMAKE_BINARY_DIR}/host-tools")
execute_process(
  COMMAND "${_dotnet}" build "${_editor}" ${_selected_host} -c Debug --artifacts-path "${_artifacts}" --nologo -v:q
  ENCODING UTF-8 COMMAND_ERROR_IS_FATAL ANY)
set(_host_bin "${_artifacts}/bin/CSConfig.Wpf/debug")
set(_runtime "${_host_bin}/CSConfig.ConvertedRuntime.dll")
if(DEFINED CSCONFIG_PROJECT_INPUTS)
  find_package(Python3 REQUIRED COMPONENTS Interpreter)
  set(_compiler "${_artifacts}/bin/CSConfig.AuthorCompiler/debug/CSConfig.AuthorCompiler.dll")
  execute_process(COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_LIST_DIR}/Convert/workspace_catalog.py"
    "${CSCONFIG_PROJECT_INPUTS}" "${CMAKE_BINARY_DIR}" "${_runtime}" "${_compiler}"
    ENCODING UTF-8 COMMAND_ERROR_IS_FATAL ANY)
  set(_configure_args --configure-selected "${CMAKE_BINARY_DIR}" "${CSCONFIG_PROJECT_INPUTS}"
    "${CMAKE_BINARY_DIR}/catalog/bin/Debug/net10.0/WorkspaceDescriptions.dll")
else()
  set(_configure_args --configure-workspace "${CMAKE_BINARY_DIR}" "${CMAKE_SOURCE_DIR}" "${CSCONFIG_BOARD}")
endif()
execute_process(COMMAND "${_dotnet}" "${_runtime}" ${_configure_args}
  ENCODING UTF-8 COMMAND_ERROR_IS_FATAL ANY)
set(CSCONFIG_CONFIGURED_BOARD "${CSCONFIG_BOARD}" CACHE INTERNAL "CSConfig workspace board")

add_custom_target(menuconfig
  COMMAND "${_dotnet}" "${_host_bin}/CSConfig.Wpf.dll" --build-dir "${CMAKE_BINARY_DIR}"
  USES_TERMINAL VERBATIM)
add_custom_target(config-header
  COMMAND "${_dotnet}" "${_runtime}" --build-dir "${CMAKE_BINARY_DIR}" --export-header
  USES_TERMINAL VERBATIM)

include_guard(GLOBAL)
include(CMakeParseArguments)
include(ExternalProject)

function(_nuttx_sdk_canonical out input kind)
  if(NOT IS_ABSOLUTE "${input}" OR NOT EXISTS "${input}")
    message(FATAL_ERROR "NuttxSDK ${kind} must be an existing absolute path: ${input}")
  endif()
  if(kind STREQUAL "DIRECTORY" AND NOT IS_DIRECTORY "${input}")
    message(FATAL_ERROR "NuttxSDK expected a directory: ${input}")
  endif()
  if(kind STREQUAL "FILE" AND IS_DIRECTORY "${input}")
    message(FATAL_ERROR "NuttxSDK expected a file: ${input}")
  endif()
  get_filename_component(_path "${input}" REALPATH)
  set(${out} "${_path}" PARENT_SCOPE)
endfunction()

function(_nuttx_sdk_json_escape out_var raw_val)
  string(REPLACE "\\" "\\\\" _esc "${raw_val}")
  string(REPLACE "\"" "\\\"" _esc "${_esc}")
  string(REPLACE "\r" "" _esc "${_esc}")
  string(REPLACE "\n" "\\n" _esc "${_esc}")
  set(${out_var} "${_esc}" PARENT_SCOPE)
endfunction()

function(_nuttx_sdk_resolve_csconfig_tools)
  set(_cli "${CSCONFIG_CLI_EXE}")
  set(_wpf "${CSCONFIG_WPF_EXE}")
  set(_host "${CSCONFIG_HOST_PLUGIN}")

  if(NOT _cli AND DEFINED ENV{CSCONFIG_CLI_EXE} AND NOT "$ENV{CSCONFIG_CLI_EXE}" STREQUAL "")
    set(_cli "$ENV{CSCONFIG_CLI_EXE}")
  endif()
  if(NOT _cli AND DEFINED ENV{NUTTX_CSCONFIG_CLI} AND NOT "$ENV{NUTTX_CSCONFIG_CLI}" STREQUAL "")
    set(_cli "$ENV{NUTTX_CSCONFIG_CLI}")
  endif()
  if(NOT _wpf AND DEFINED ENV{CSCONFIG_WPF_EXE} AND NOT "$ENV{CSCONFIG_WPF_EXE}" STREQUAL "")
    set(_wpf "$ENV{CSCONFIG_WPF_EXE}")
  endif()
  if(NOT _wpf AND DEFINED ENV{NUTTX_CSCONFIG_WPF} AND NOT "$ENV{NUTTX_CSCONFIG_WPF}" STREQUAL "")
    set(_wpf "$ENV{NUTTX_CSCONFIG_WPF}")
  endif()

  if(WIN32)
    set(_exe_ext ".exe")
    if(DEFINED ENV{LOCALAPPDATA} AND NOT "$ENV{LOCALAPPDATA}" STREQUAL "")
      set(_sdk_home "$ENV{LOCALAPPDATA}/IcsStudio")
    endif()
  else()
    set(_exe_ext "")
    if(DEFINED ENV{HOME} AND NOT "$ENV{HOME}" STREQUAL "")
      set(_sdk_home "$ENV{HOME}/.local/share/IcsStudio")
    endif()
  endif()
  if(DEFINED ENV{ICS_STUDIO_HOME} AND NOT "$ENV{ICS_STUDIO_HOME}" STREQUAL "")
    set(_sdk_home "$ENV{ICS_STUDIO_HOME}")
  endif()

  set(_candidate_dirs "")
  if(_sdk_home)
    file(TO_CMAKE_PATH "${_sdk_home}" _sdk_home)
    set(_props_file "${_sdk_home}/ics-studio.props")
    if(EXISTS "${_props_file}")
      file(READ "${_props_file}" _props_text)
      if(_props_text MATCHES "<IcsCsConfigDir[^>]*>([^<]+)</IcsCsConfigDir>")
        string(STRIP "${CMAKE_MATCH_1}" _props_csconfig_dir)
        if(_props_csconfig_dir)
          file(TO_CMAKE_PATH "${_props_csconfig_dir}" _props_csconfig_dir)
          list(APPEND _candidate_dirs "${_props_csconfig_dir}")
        endif()
      endif()
    endif()
    list(APPEND _candidate_dirs "${_sdk_home}/tools/csconfig")
  endif()

  if(_cli)
    file(TO_CMAKE_PATH "${_cli}" _cli)
    if(IS_DIRECTORY "${_cli}" AND EXISTS "${_cli}/CSConfig.Cli${_exe_ext}")
      set(_cli "${_cli}/CSConfig.Cli${_exe_ext}")
    endif()
  endif()

  if(NOT _cli OR NOT EXISTS "${_cli}")
    set(_cli "")
    foreach(_dir IN LISTS _candidate_dirs)
      if(EXISTS "${_dir}/CSConfig.Cli${_exe_ext}")
        set(_cli "${_dir}/CSConfig.Cli${_exe_ext}")
        break()
      endif()
    endforeach()
  endif()

  if(NOT _cli)
    find_program(_found_cli NAMES "CSConfig.Cli${_exe_ext}" CSConfig.Cli)
    if(_found_cli)
      set(_cli "${_found_cli}")
    endif()
  endif()

  if(NOT _cli OR NOT EXISTS "${_cli}")
    message(FATAL_ERROR
      "NuttxSDK: Could not locate CSConfig.Cli${_exe_ext}.\n"
      "Install ICS.EmbeddedStudio.VsExtension or register CSConfig and CSConfig.NuttX in ICS Embedded Studio,\n"
      "or set -DCSCONFIG_CLI_EXE=<path> / NUTTX_CSCONFIG_CLI.")
  endif()

  get_filename_component(_cli "${_cli}" REALPATH)
  get_filename_component(_cli_dir "${_cli}" DIRECTORY)

  if(_wpf)
    file(TO_CMAKE_PATH "${_wpf}" _wpf)
    if(IS_DIRECTORY "${_wpf}" AND EXISTS "${_wpf}/CSConfig.Wpf${_exe_ext}")
      set(_wpf "${_wpf}/CSConfig.Wpf${_exe_ext}")
    endif()
  endif()
  if(WIN32 AND (NOT _wpf OR NOT EXISTS "${_wpf}"))
    set(_wpf "")
    foreach(_dir IN ITEMS "${_cli_dir}" ${_candidate_dirs})
      if(EXISTS "${_dir}/CSConfig.Wpf${_exe_ext}")
        get_filename_component(_wpf "${_dir}/CSConfig.Wpf${_exe_ext}" REALPATH)
        break()
      endif()
    endforeach()
  endif()

  if(NOT _host)
    foreach(_dir IN ITEMS "${_cli_dir}" ${_candidate_dirs})
      if(EXISTS "${_dir}/hosts/nuttx/CSConfig.NuttX.dll")
        get_filename_component(_host "${_dir}/hosts/nuttx/CSConfig.NuttX.dll" REALPATH)
        break()
      elseif(EXISTS "${_dir}/CSConfig.NuttX.dll")
        get_filename_component(_host "${_dir}/CSConfig.NuttX.dll" REALPATH)
        break()
      endif()
    endforeach()
    if(NOT _host)
      set(_host "nuttx")
    endif()
  endif()

  set(CSCONFIG_CLI_EXE "${_cli}" PARENT_SCOPE)
  set(CSCONFIG_WPF_EXE "${_wpf}" PARENT_SCOPE)
  set(CSCONFIG_HOST_PLUGIN "${_host}" PARENT_SCOPE)
endfunction()

function(nuttx_add_firmware)
  cmake_parse_arguments(F "" "NAME;INPUTS;CSCONFIG_DIR;GENERATED_DIR;APP_DIR" "SOURCES;SYNC_ARGS" ${ARGN})
  if(F_UNPARSED_ARGUMENTS OR F_KEYWORDS_MISSING_VALUES)
    message(FATAL_ERROR "nuttx_add_firmware: invalid arguments: ${F_UNPARSED_ARGUMENTS} ${F_KEYWORDS_MISSING_VALUES}")
  endif()
  foreach(_field NAME INPUTS CSCONFIG_DIR GENERATED_DIR)
    if(NOT F_${_field})
      message(FATAL_ERROR "nuttx_add_firmware: missing ${_field}")
    endif()
  endforeach()

  get_property(_firmware GLOBAL PROPERTY NUTTX_SDK_FIRMWARE)
  if(_firmware)
    message(FATAL_ERROR "One firmware is allowed per build tree; already declared ${_firmware}")
  endif()
  set_property(GLOBAL PROPERTY NUTTX_SDK_FIRMWARE "${F_NAME}")

  _nuttx_sdk_canonical(_inputs_json "${F_INPUTS}" FILE)
  _nuttx_sdk_canonical(_csconfig_dir "${F_CSCONFIG_DIR}" DIRECTORY)
  get_filename_component(_generated_dir "${F_GENERATED_DIR}" ABSOLUTE)

  set(_app_dir "")
  if(F_APP_DIR)
    get_filename_component(_app_abs "${F_APP_DIR}" ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
    _nuttx_sdk_canonical(_app_dir "${_app_abs}" DIRECTORY)
  endif()

  file(READ "${_inputs_json}" _inputs_text)
  string(JSON _core GET "${_inputs_text}" nuttxRoot)
  string(JSON _apps_root GET "${_inputs_text}" appsRoot)
  string(JSON _board_id GET "${_inputs_text}" board id)
  string(JSON _board_profile GET "${_inputs_text}" board profile)
  string(JSON _baseline GET "${_inputs_text}" board baseline)
  string(JSON _board_mod_type ERROR_VARIABLE _no_bmod TYPE "${_inputs_text}" board module)
  set(_board_dll "")
  string(JSON _board_dll_type ERROR_VARIABLE _no_bdll_type TYPE "${_inputs_text}" boardDll)
  if(NOT _no_bdll_type AND _board_dll_type STREQUAL "STRING")
    string(JSON _board_dll GET "${_inputs_text}" boardDll)
  endif()
  set(_is_module_backed TRUE)
  if((_no_bmod OR _board_mod_type STREQUAL "NULL") AND NOT _board_dll)
    set(_is_module_backed FALSE)
  endif()

  _nuttx_sdk_canonical(_core "${_core}" DIRECTORY)
  if(NOT EXISTS "${_core}/CMakeLists.txt")
    message(FATAL_ERROR "nuttx_add_firmware: NuttX CMakeLists.txt missing in ${_core}")
  endif()
  _nuttx_sdk_canonical(_apps_root "${_apps_root}" DIRECTORY)
  _nuttx_sdk_canonical(_baseline "${_baseline}" FILE)

  set(_sources "")
  foreach(_src IN LISTS F_SOURCES)
    get_filename_component(_src_abs "${_src}" ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
    _nuttx_sdk_canonical(_src_real "${_src_abs}" FILE)
    list(APPEND _sources "${_src_real}")
  endforeach()

  set(_inputs "${_inputs_json}" "${_baseline}" ${_sources})
  set(_outer_configure_deps "${_inputs_json}")
  set(_toolchain "")

  if(_is_module_backed)
    if(_board_dll AND EXISTS "${_board_dll}")
      list(APPEND _inputs "${_board_dll}")
    endif()
    string(JSON _tc_type ERROR_VARIABLE _no_tc TYPE "${_inputs_text}" board toolchainFile)
    if(NOT _no_tc AND _tc_type STREQUAL "STRING")
      string(JSON _tc_val GET "${_inputs_text}" board toolchainFile)
      if(_tc_val)
        _nuttx_sdk_canonical(_toolchain "${_tc_val}" FILE)
        list(APPEND _inputs "${_toolchain}")
      endif()
    endif()
    string(JSON _bld_type ERROR_VARIABLE _no_bld TYPE "${_inputs_text}" board linkerScript)
    if(NOT _no_bld AND _bld_type STREQUAL "STRING")
      string(JSON _bld_val GET "${_inputs_text}" board linkerScript)
      if(_bld_val)
        _nuttx_sdk_canonical(_board_ld "${_bld_val}" FILE)
        list(APPEND _inputs "${_board_ld}")
      endif()
    endif()

    string(JSON _mod_count LENGTH "${_inputs_text}" modules)
    if(_mod_count GREATER 0)
      math(EXPR _mod_last "${_mod_count} - 1")
      foreach(_i RANGE 0 ${_mod_last})
        string(JSON _mod GET "${_inputs_text}" modules ${_i})
        string(JSON _manifest GET "${_mod}" manifest)
        _nuttx_sdk_canonical(_manifest "${_manifest}" FILE)
        list(APPEND _outer_configure_deps "${_manifest}")
        list(APPEND _inputs "${_manifest}")

        string(JSON _native_dir ERROR_VARIABLE _no_native GET "${_mod}" nativeDir)
        if(NOT _no_native AND _native_dir AND EXISTS "${_native_dir}/CMakeLists.txt")
          list(APPEND _inputs "${_native_dir}/CMakeLists.txt")
        endif()
        foreach(_key IN ITEMS deviceTreeAuthor linkerScript toolchainFile)
          string(JSON _val ERROR_VARIABLE _no_val GET "${_mod}" "${_key}")
          if(NOT _no_val AND _val AND EXISTS "${_val}" AND NOT IS_DIRECTORY "${_val}")
            list(APPEND _inputs "${_val}")
          endif()
        endforeach()
      endforeach()
    endif()
  endif()

  list(REMOVE_DUPLICATES _outer_configure_deps)
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${_outer_configure_deps})
  list(REMOVE_DUPLICATES _inputs)

  _nuttx_sdk_resolve_csconfig_tools()

  set(_sync_stamp "${CMAKE_CURRENT_BINARY_DIR}/${F_NAME}-inputs.stamp")
  add_custom_target("${F_NAME}-sync"
    COMMAND "${CSCONFIG_CLI_EXE}" --host "${CSCONFIG_HOST_PLUGIN}" sync-build
            --workspace "${_csconfig_dir}" --stamp "${_sync_stamp}" ${F_SYNC_ARGS}
    BYPRODUCTS "${_sync_stamp}"
    COMMENT "Synchronizing CSConfig software header and DeviceTree artifacts"
    VERBATIM)

  set(_cmake_args
    "-DCMAKE_EXPORT_COMPILE_COMMANDS:BOOL=ON"
    "-DNUTTX_APPS_DIR:PATH=${_apps_root}"
    "-DNUTTX_CSCONFIG_DIR:PATH=${_csconfig_dir}")
  if(NOT _is_module_backed)
    list(APPEND _cmake_args "-DBOARD_CONFIG:STRING=sim:${_board_profile}")
  else()
    list(APPEND _cmake_args
      "-DNUTTX_WORKSPACE_INPUTS:FILEPATH=${_inputs_json}"
      "-DNUTTX_SELECTED_GENERATED_DIR:PATH=${_generated_dir}")
    if(_toolchain)
      list(APPEND _cmake_args "-DCMAKE_TOOLCHAIN_FILE:FILEPATH=${_toolchain}")
    endif()
  endif()
  if(_app_dir)
    list(APPEND _cmake_args "-DEXTERNAL_NUTTX_APPS_DIR:PATH=${_app_dir}")
    if(EXISTS "${_app_dir}/CMakeLists.txt")
      list(APPEND _inputs "${_app_dir}/CMakeLists.txt")
    endif()
  endif()
  if(_sources)
    string(REPLACE ";" "|" _sources_joined "${_sources}")
    list(APPEND _cmake_args "-DNUTTX_SELECTED_SOURCES:STRING=${_sources_joined}")
  endif()

  ExternalProject_Add("${F_NAME}"
    PREFIX "${CMAKE_CURRENT_BINARY_DIR}/${F_NAME}-external"
    SOURCE_DIR "${_core}"
    BINARY_DIR "${CMAKE_CURRENT_BINARY_DIR}/kernel"
    DOWNLOAD_COMMAND "" UPDATE_COMMAND "" INSTALL_COMMAND ""
    BUILD_ALWAYS TRUE
    DEPENDS "${F_NAME}-sync"
    LIST_SEPARATOR |
    CMAKE_ARGS ${_cmake_args}
    BUILD_COMMAND "${CMAKE_COMMAND}" --build <BINARY_DIR>
    USES_TERMINAL_CONFIGURE TRUE
    USES_TERMINAL_BUILD TRUE)
  ExternalProject_Add_Step("${F_NAME}" selected_inputs
    DEPENDEES download DEPENDERS configure
    DEPENDS "${_inputs_json}" "${_sync_stamp}" ${_inputs})
endfunction()

function(nuttx_add_project_firmware)
  cmake_parse_arguments(P "" "NAME;BOARD_PROJECT;LINKER_SCRIPT;DEFAULT_CONFIG;APP_DIR" "SOURCES;SYNC_ARGS" ${ARGN})
  if(P_UNPARSED_ARGUMENTS OR P_KEYWORDS_MISSING_VALUES)
    message(FATAL_ERROR "nuttx_add_project_firmware: invalid arguments: ${P_UNPARSED_ARGUMENTS} ${P_KEYWORDS_MISSING_VALUES}")
  endif()
  if(NOT P_BOARD_PROJECT)
    message(FATAL_ERROR "nuttx_add_project_firmware: missing required BOARD_PROJECT <*.csproj>")
  endif()
  if(CMAKE_SOURCE_DIR STREQUAL CMAKE_BINARY_DIR)
    message(FATAL_ERROR "Choose a separate build directory using cmake -S . -B build")
  endif()

  get_filename_component(_board_proj_abs "${P_BOARD_PROJECT}" ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
  _nuttx_sdk_canonical(_board_csproj "${_board_proj_abs}" FILE)
  get_filename_component(_board_proj_dir "${_board_csproj}" DIRECTORY)

  set(_linker_script "")
  if(P_LINKER_SCRIPT)
    get_filename_component(_ld_abs "${P_LINKER_SCRIPT}" ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
    _nuttx_sdk_canonical(_linker_script "${_ld_abs}" FILE)
  endif()

  set(_default_config "")
  if(P_DEFAULT_CONFIG)
    get_filename_component(_cfg_abs "${P_DEFAULT_CONFIG}" ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
    _nuttx_sdk_canonical(_default_config "${_cfg_abs}" FILE)
  endif()

  set(_app_dir "")
  if(P_APP_DIR)
    get_filename_component(_app_abs "${P_APP_DIR}" ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
    _nuttx_sdk_canonical(_app_dir "${_app_abs}" DIRECTORY)
  endif()

  set(_fw_name "${P_NAME}")
  if(NOT _fw_name)
    set(_fw_name "firmware")
  endif()

  set(_board_artifacts_dir "${CMAKE_BINARY_DIR}/board-artifacts")
  set(_csconfig_dir "${CMAKE_BINARY_DIR}/csconfig")
  set(_raw_inputs_json "${_csconfig_dir}/msbuild-inputs.json")
  set(_inputs_json "${_csconfig_dir}/csconfig-inputs.json")
  set(_dtb_out_dir "${CMAKE_BINARY_DIR}/dtb")
  file(MAKE_DIRECTORY "${_csconfig_dir}")

  _nuttx_sdk_resolve_csconfig_tools()

  find_program(_dotnet dotnet REQUIRED)
  set(_dotnet_args
    build "${_board_csproj}"
    --artifacts-path "${_board_artifacts_dir}"
    -t:Build,ExportNuttxInputs
    "-p:NuttxInputsOut=${_raw_inputs_json}"
    --nologo -v:m)
  if(_linker_script)
    list(APPEND _dotnet_args "-p:NuttxLinkerScript=${_linker_script}")
  endif()
  if(_default_config)
    list(APPEND _dotnet_args "-p:NuttxDefaultConfig=${_default_config}")
  endif()
  execute_process(
    COMMAND "${_dotnet}" ${_dotnet_args}
    WORKING_DIRECTORY "${_board_proj_dir}"
    ENCODING UTF-8
    COMMAND_ERROR_IS_FATAL ANY)

  if(NOT EXISTS "${_raw_inputs_json}")
    message(FATAL_ERROR "ExportNuttxInputs did not produce ${_raw_inputs_json}")
  endif()

  file(READ "${_raw_inputs_json}" _raw_text)
  string(JSON _proj_name GET "${_raw_text}" project name)
  string(JSON _board_dll GET "${_raw_text}" project targetAssembly)
  file(TO_CMAKE_PATH "${_board_dll}" _board_dll)
  if(NOT EXISTS "${_board_dll}")
    message(FATAL_ERROR "Compiled board DeviceTree assembly not found: ${_board_dll}")
  endif()
  get_filename_component(_board_dll "${_board_dll}" REALPATH)

  set(_nuttx_root "")
  set(_apps_root "")
  set(_soc_linker_script "")
  set(_filtered_modules_json "")
  set(_filtered_count 0)

  string(JSON _mod_len LENGTH "${_raw_text}" modules)
  if(_mod_len GREATER 0)
    math(EXPR _mod_last "${_mod_len} - 1")
    foreach(_i RANGE 0 ${_mod_last})
      string(JSON _mod GET "${_raw_text}" modules ${_i})
      string(JSON _kind GET "${_mod}" kind)
      string(JSON _root GET "${_mod}" root)
      file(TO_CMAKE_PATH "${_root}" _root_cmake)
      if(_kind STREQUAL "kernel")
        set(_nuttx_root "${_root_cmake}")
        continue()
      elseif(_kind STREQUAL "apps")
        set(_apps_root "${_root_cmake}")
        continue()
      endif()
      if(_kind STREQUAL "soc")
        string(JSON _soc_ld ERROR_VARIABLE _no_sld GET "${_mod}" linkerScript)
        if(NOT _no_sld AND _soc_ld)
          file(TO_CMAKE_PATH "${_soc_ld}" _soc_linker_script)
        endif()
      endif()
      if(_filtered_count GREATER 0)
        string(APPEND _filtered_modules_json ",\n")
      endif()
      string(APPEND _filtered_modules_json "    ${_mod}")
      math(EXPR _filtered_count "${_filtered_count} + 1")
    endforeach()
  endif()

  if(NOT _nuttx_root OR NOT EXISTS "${_nuttx_root}/CMakeLists.txt")
    message(FATAL_ERROR "nuttx_add_project_firmware: NuttX.kernel package root not found in ${_board_csproj}")
  endif()
  if(NOT _apps_root OR NOT IS_DIRECTORY "${_apps_root}")
    message(FATAL_ERROR "nuttx_add_project_firmware: NuttX.apps package root not found in ${_board_csproj}")
  endif()
  get_filename_component(_nuttx_root "${_nuttx_root}" REALPATH)
  get_filename_component(_apps_root "${_apps_root}" REALPATH)

  set(_effective_baseline "${_default_config}")
  if(NOT _effective_baseline)
    set(_effective_baseline "${_csconfig_dir}/empty-baseline.csconfig")
    if(NOT EXISTS "${_effective_baseline}")
      file(WRITE "${_effective_baseline}" "{\n  \"kind\": \"baseline\",\n  \"values\": {}\n}\n")
    endif()
  endif()

  set(_effective_ld "${_linker_script}")
  if(NOT _effective_ld AND _soc_linker_script)
    set(_effective_ld "${_soc_linker_script}")
  endif()

  _nuttx_sdk_json_escape(_nuttx_root_esc "${_nuttx_root}")
  _nuttx_sdk_json_escape(_apps_root_esc "${_apps_root}")
  _nuttx_sdk_json_escape(_board_dll_esc "${_board_dll}")
  _nuttx_sdk_json_escape(_proj_name_esc "${_proj_name}")
  _nuttx_sdk_json_escape(_baseline_esc "${_effective_baseline}")

  set(_ld_field "")
  if(_effective_ld)
    _nuttx_sdk_json_escape(_ld_esc "${_effective_ld}")
    set(_ld_field ",\n    \"linkerScript\": \"${_ld_esc}\"")
  endif()

  set(_normalized_json
"{
  \"project\": null,
  \"nuttxRoot\": \"${_nuttx_root_esc}\",
  \"appsRoot\": \"${_apps_root_esc}\",
  \"boardDll\": \"${_board_dll_esc}\",
  \"board\": {
    \"id\": \"${_proj_name_esc}\",
    \"profile\": \"default\",
    \"baseline\": \"${_baseline_esc}\",
    \"module\": null${_ld_field}
  },
  \"modules\": [
${_filtered_modules_json}
  ]
}
")

  set(_write_inputs TRUE)
  if(EXISTS "${_inputs_json}")
    file(READ "${_inputs_json}" _prev_inputs)
    if(_prev_inputs STREQUAL _normalized_json)
      set(_write_inputs FALSE)
    endif()
  endif()
  if(_write_inputs)
    file(WRITE "${_inputs_json}" "${_normalized_json}")
  endif()

  file(WRITE "${_csconfig_dir}/csconfig-host.txt" "${CSCONFIG_CLI_EXE}\n")

  execute_process(
    COMMAND "${CSCONFIG_CLI_EXE}" --host "${CSCONFIG_HOST_PLUGIN}" configure-selected
            --workspace "${_csconfig_dir}"
            --inputs "${_inputs_json}"
            --board-dll "${_board_dll}"
    ENCODING UTF-8
    COMMAND_ERROR_IS_FATAL ANY)

  set(_cfg_deps "${_board_csproj}" "${_board_dll}" "${_effective_baseline}")
  if(_effective_ld)
    list(APPEND _cfg_deps "${_effective_ld}")
  endif()
  file(GLOB_RECURSE _board_cs_files CONFIGURE_DEPENDS "${_board_proj_dir}/*.cs")
  list(FILTER _board_cs_files EXCLUDE REGEX "(/|\\\\)(obj|bin|build[^/\\\\]*)(/|\\\\)")
  list(APPEND _cfg_deps ${_board_cs_files})
  if(EXISTS "${_csconfig_dir}/catalog/software-inputs.txt")
    file(STRINGS "${_csconfig_dir}/catalog/software-inputs.txt" _sw_inputs ENCODING UTF-8)
    list(APPEND _cfg_deps ${_sw_inputs})
  endif()
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${_cfg_deps})

  if(WIN32 AND DEFINED CSCONFIG_WPF_EXE AND NOT "${CSCONFIG_WPF_EXE}" STREQUAL "")
    add_custom_target(menuconfig
      COMMAND "${CSCONFIG_WPF_EXE}" --host "${CSCONFIG_HOST_PLUGIN}" --workspace "${_csconfig_dir}"
      USES_TERMINAL VERBATIM)
  endif()
  add_custom_target(config-header
    COMMAND "${CSCONFIG_CLI_EXE}" --host "${CSCONFIG_HOST_PLUGIN}" export-header --workspace "${_csconfig_dir}"
    USES_TERMINAL VERBATIM)
  add_custom_target(dtb
    COMMAND "${CSCONFIG_CLI_EXE}" --host "${CSCONFIG_HOST_PLUGIN}" export-devicetree
            --workspace "${_csconfig_dir}" --dtb-out "${_dtb_out_dir}"
    USES_TERMINAL VERBATIM)
  add_custom_target(devicetree DEPENDS dtb)

  set(_sync_args ${P_SYNC_ARGS} --dtb-out "${_dtb_out_dir}")
  set(_fw_args
    NAME "${_fw_name}"
    INPUTS "${_inputs_json}"
    CSCONFIG_DIR "${_csconfig_dir}"
    GENERATED_DIR "${_csconfig_dir}/generated/typed"
    SYNC_ARGS ${_sync_args})
  if(_app_dir)
    list(APPEND _fw_args APP_DIR "${_app_dir}")
  endif()
  if(P_SOURCES)
    list(APPEND _fw_args SOURCES ${P_SOURCES})
  endif()
  nuttx_add_firmware(${_fw_args})
endfunction()

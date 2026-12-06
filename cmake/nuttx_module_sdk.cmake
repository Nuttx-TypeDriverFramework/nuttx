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

function(nuttx_add_firmware)
  cmake_parse_arguments(F "" "NAME;INPUTS;CSCONFIG_DIR;GENERATED_DIR" "SOURCES;SYNC_ARGS" ${ARGN})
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

  file(READ "${_inputs_json}" _inputs_text)
  string(JSON _core GET "${_inputs_text}" nuttxRoot)
  string(JSON _apps_root GET "${_inputs_text}" appsRoot)
  string(JSON _board_id GET "${_inputs_text}" board id)
  string(JSON _board_profile GET "${_inputs_text}" board profile)
  string(JSON _baseline GET "${_inputs_text}" board baseline)
  string(JSON _board_mod_type TYPE "${_inputs_text}" board module)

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

  if(NOT _board_mod_type STREQUAL "NULL")
    string(JSON _tc_type ERROR_VARIABLE _no_tc TYPE "${_inputs_text}" board toolchainFile)
    if(NOT _no_tc AND _tc_type STREQUAL "STRING")
      string(JSON _tc_val GET "${_inputs_text}" board toolchainFile)
      if(_tc_val)
        _nuttx_sdk_canonical(_toolchain "${_tc_val}" FILE)
        list(APPEND _inputs "${_toolchain}")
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

  if(NOT CSCONFIG_CLI_EXE)
    include("${_core}/tools/CSConfig/ensure-host.cmake")
    csconfig_ensure_host()
  endif()

  set(_sync_stamp "${CMAKE_CURRENT_BINARY_DIR}/${F_NAME}-inputs.stamp")
  add_custom_target("${F_NAME}-sync"
    COMMAND "${CSCONFIG_CLI_EXE}" --host nuttx sync-build
            --workspace "${_csconfig_dir}" --stamp "${_sync_stamp}" ${F_SYNC_ARGS}
    BYPRODUCTS "${_sync_stamp}"
    COMMENT "Synchronizing CSConfig software header and DeviceTree artifacts"
    VERBATIM)

  set(_cmake_args
    "-DNUTTX_APPS_DIR:PATH=${_apps_root}"
    "-DNUTTX_CSCONFIG_DIR:PATH=${_csconfig_dir}")
  if(_board_mod_type STREQUAL "NULL")
    list(APPEND _cmake_args "-DBOARD_CONFIG:STRING=sim:${_board_profile}")
  else()
    list(APPEND _cmake_args
      "-DNUTTX_WORKSPACE_INPUTS:FILEPATH=${_inputs_json}"
      "-DNUTTX_SELECTED_GENERATED_DIR:PATH=${_generated_dir}")
    if(_toolchain)
      list(APPEND _cmake_args "-DCMAKE_TOOLCHAIN_FILE:FILEPATH=${_toolchain}")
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
    BUILD_COMMAND "${CMAKE_COMMAND}" --build <BINARY_DIR>)
  ExternalProject_Add_Step("${F_NAME}" selected_inputs
    DEPENDEES download DEPENDERS configure
    DEPENDS "${_inputs_json}" "${_sync_stamp}" ${_inputs})
endfunction()

function(_nuttx_csconfig_project nuttx_root)
  cmake_parse_arguments(P "" "FIRMWARE" "SOURCES;SYNC_ARGS" ${ARGN})
  if(P_UNPARSED_ARGUMENTS OR P_KEYWORDS_MISSING_VALUES)
    message(FATAL_ERROR "csconfig_project: invalid arguments: ${P_UNPARSED_ARGUMENTS} ${P_KEYWORDS_MISSING_VALUES}")
  endif()
  if(CMAKE_SOURCE_DIR STREQUAL CMAKE_BINARY_DIR)
    message(FATAL_ERROR "Choose a separate build directory using cmake -S . -B build")
  endif()
  find_package(Python3 REQUIRED COMPONENTS Interpreter)
  set(CSCONFIG_PROJECT_INPUTS "${CMAKE_CURRENT_BINARY_DIR}/csconfig-inputs.json")
  execute_process(
    COMMAND "${Python3_EXECUTABLE}" -B "${nuttx_root}/tools/CSConfig/ProjectInit/project.py"
            resolve "${CMAKE_CURRENT_SOURCE_DIR}" --output "${CSCONFIG_PROJECT_INPUTS}"
            --bootstrap-nuttx "${nuttx_root}"
    ENCODING UTF-8 COMMAND_ERROR_IS_FATAL ANY)
  include("${nuttx_root}/tools/CSConfig/workspace.cmake")
  set(_fw_name "${P_FIRMWARE}")
  if(NOT _fw_name)
    set(_fw_name "firmware")
  endif()
  set(_sync_args ${P_SYNC_ARGS})
  if(DEFINED CSCONFIG_BOARD_MANIFEST)
    list(APPEND _sync_args --dtb-out "${CMAKE_CURRENT_BINARY_DIR}/dtb")
  endif()
  set(_fw_args
    NAME "${_fw_name}"
    INPUTS "${CSCONFIG_PROJECT_INPUTS}"
    CSCONFIG_DIR "${CMAKE_CURRENT_BINARY_DIR}"
    GENERATED_DIR "${CMAKE_CURRENT_BINARY_DIR}/generated/typed")
  if(P_SOURCES)
    list(APPEND _fw_args SOURCES ${P_SOURCES})
  endif()
  if(_sync_args)
    list(APPEND _fw_args SYNC_ARGS ${_sync_args})
  endif()
  nuttx_add_firmware(${_fw_args})
endfunction()

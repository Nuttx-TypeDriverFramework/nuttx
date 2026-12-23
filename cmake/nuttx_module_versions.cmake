include_guard(GLOBAL)

function(_nuttx_versions_c_escape out_var raw_val)
  string(REPLACE "\\" "\\\\" _esc "${raw_val}")
  string(REPLACE "\"" "\\\"" _esc "${_esc}")
  string(REPLACE "\r" "" _esc "${_esc}")
  string(REPLACE "\n" " " _esc "${_esc}")
  set(${out_var} "${_esc}" PARENT_SCOPE)
endfunction()

function(_nuttx_versions_probe_dir out_var dir_path fallback_ver)
  set(_resolved "")
  if(dir_path AND IS_DIRECTORY "${dir_path}")
    find_program(_git_exe git)
    if(_git_exe)
      execute_process(
        COMMAND "${_git_exe}" -C "${dir_path}" describe --tags --always --dirty
        RESULT_VARIABLE _git_rc
        OUTPUT_VARIABLE _git_out
        ERROR_QUIET
        OUTPUT_STRIP_TRAILING_WHITESPACE)
      if(_git_rc EQUAL 0 AND NOT _git_out STREQUAL "")
        set(_resolved "${_git_out}")
      endif()
    endif()
    if(_resolved STREQUAL "" AND EXISTS "${dir_path}/module.icsmod")
      file(READ "${dir_path}/module.icsmod" _mj)
      string(JSON _mj_ver ERROR_VARIABLE _mj_err GET "${_mj}" version)
      if(NOT _mj_err AND NOT _mj_ver STREQUAL "")
        set(_resolved "${_mj_ver}")
      endif()
    endif()
  endif()
  if(_resolved STREQUAL "")
    if(fallback_ver)
      set(_resolved "${fallback_ver}")
    else()
      set(_resolved "unknown")
    endif()
  endif()
  set(${out_var} "${_resolved}" PARENT_SCOPE)
endfunction()

function(nuttx_module_generate_versions)
  if(NOT NUTTX_WORKSPACE_INPUTS OR NOT EXISTS "${NUTTX_WORKSPACE_INPUTS}")
    return()
  endif()

  if(CMAKE_C_COMPILER_ID AND CMAKE_C_COMPILER_VERSION)
    set(_compiler_ver "${CMAKE_C_COMPILER_ID} ${CMAKE_C_COMPILER_VERSION}")
  elseif(CMAKE_C_COMPILER_ID)
    set(_compiler_ver "${CMAKE_C_COMPILER_ID}")
  else()
    set(_compiler_ver "unknown")
  endif()
  _nuttx_versions_c_escape(_compiler_ver_esc "${_compiler_ver}")

  file(READ "${NUTTX_WORKSPACE_INPUTS}" _inputs_json)
  string(JSON _nuttx_root ERROR_VARIABLE _no_nr GET "${_inputs_json}" nuttxRoot)
  string(JSON _apps_root ERROR_VARIABLE _no_ar GET "${_inputs_json}" appsRoot)
  set(_board_dll "")
  string(JSON _board_dll_type ERROR_VARIABLE _no_bdll_type TYPE "${_inputs_json}" boardDll)
  if(NOT _no_bdll_type AND _board_dll_type STREQUAL "STRING")
    string(JSON _board_dll GET "${_inputs_json}" boardDll)
  endif()
  set(_filter_active_mods FALSE)
  if(_board_dll AND DEFINED NUTTX_HARDWARE_ACTIVE_MODULES)
    set(_filter_active_mods TRUE)
  endif()

  set(_entry_lines "")
  set(_entry_count 0)
  set(_seen_ids "")

  if(NOT _no_nr AND _nuttx_root)
    file(TO_CMAKE_PATH "${_nuttx_root}" _nuttx_root)
    _nuttx_versions_probe_dir(_nr_ver "${_nuttx_root}" "1.0.0")
    _nuttx_versions_c_escape(_nr_ver_esc "${_nr_ver}")
    string(APPEND _entry_lines "  { \"NuttX.kernel\", \"${_nr_ver_esc}\" },\n")
    math(EXPR _entry_count "${_entry_count} + 1")
    list(APPEND _seen_ids "NuttX.kernel")
  endif()

  set(_include_apps TRUE)
  if(_filter_active_mods AND NUTTX_HARDWARE_HAS_DECLARED_MODULES AND NOT "NuttX.apps" IN_LIST NUTTX_HARDWARE_ACTIVE_MODULES)
    set(_include_apps FALSE)
  endif()
  if(_include_apps AND NOT _no_ar AND _apps_root AND IS_DIRECTORY "${_apps_root}")
    file(TO_CMAKE_PATH "${_apps_root}" _apps_root)
    _nuttx_versions_probe_dir(_ar_ver "${_apps_root}" "1.0.0")
    _nuttx_versions_c_escape(_ar_ver_esc "${_ar_ver}")
    string(APPEND _entry_lines "  { \"NuttX.apps\", \"${_ar_ver_esc}\" },\n")
    math(EXPR _entry_count "${_entry_count} + 1")
    list(APPEND _seen_ids "NuttX.apps")
  endif()

  string(JSON _mod_count ERROR_VARIABLE _no_mods LENGTH "${_inputs_json}" modules)
  if(NOT _no_mods AND _mod_count GREATER 0)
    math(EXPR _last "${_mod_count} - 1")
    foreach(_i RANGE 0 ${_last})
      string(JSON _mod GET "${_inputs_json}" modules ${_i})
      string(JSON _id GET "${_mod}" id)
      string(JSON _kind GET "${_mod}" kind)
      if(_kind STREQUAL "kernel" OR _kind STREQUAL "apps" OR _id IN_LIST _seen_ids)
        continue()
      endif()
      if(_filter_active_mods AND NOT _kind STREQUAL "soc" AND NOT _kind STREQUAL "board")
        if(NOT _id IN_LIST NUTTX_HARDWARE_ACTIVE_MODULES)
          continue()
        endif()
      endif()
      string(JSON _root ERROR_VARIABLE _no_root GET "${_mod}" root)
      string(JSON _ver ERROR_VARIABLE _no_ver GET "${_mod}" version)
      if(_no_root)
        set(_root "")
      else()
        file(TO_CMAKE_PATH "${_root}" _root)
      endif()
      if(_no_ver)
        set(_ver "unknown")
      endif()
      _nuttx_versions_probe_dir(_resolved_ver "${_root}" "${_ver}")
      _nuttx_versions_c_escape(_id_esc "${_id}")
      _nuttx_versions_c_escape(_ver_esc "${_resolved_ver}")
      string(APPEND _entry_lines "  { \"${_id_esc}\", \"${_ver_esc}\" },\n")
      math(EXPR _entry_count "${_entry_count} + 1")
      list(APPEND _seen_ids "${_id}")
    endforeach()
  endif()

  if(_entry_count EQUAL 0)
    set(_entry_lines "  { \"NuttX.kernel\", \"unknown\" },\n")
    set(_entry_count 1)
  endif()

  set(_header_content
"/* Auto-generated by nuttx_module_versions.cmake. Do not edit. */
#ifndef __NUTTX_GENERATED_TYPED_SDK_VERSIONS_H
#define __NUTTX_GENERATED_TYPED_SDK_VERSIONS_H

#define NUTTX_SDK_COMPILER_VERSION \"${_compiler_ver_esc}\"
#define NUTTX_SDK_MODULE_VERSION_COUNT ${_entry_count}U

#if defined(__GNUC__) || defined(__clang__)
__attribute__((unused))
#endif
static const struct
{
  const char *id;
  const char *version;
} g_nuttx_sdk_versions[] =
{
${_entry_lines}};

#endif /* __NUTTX_GENERATED_TYPED_SDK_VERSIONS_H */
")

  set(_out_header "${CMAKE_BINARY_DIR}/include/generated/typed/sdk_versions.h")
  file(MAKE_DIRECTORY "${CMAKE_BINARY_DIR}/include/generated/typed")
  set(_need_write TRUE)
  if(EXISTS "${_out_header}")
    file(READ "${_out_header}" _existing_content)
    if(_existing_content STREQUAL _header_content)
      set(_need_write FALSE)
    endif()
  endif()
  if(_need_write)
    file(WRITE "${_out_header}" "${_header_content}")
  endif()
endfunction()

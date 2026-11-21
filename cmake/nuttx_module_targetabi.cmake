# Target C layout facts for the selected module generation.  This is a
# configure-time producer: Host P0/P6 must see the extracted section first.
include_guard(GLOBAL)

function(nuttx_module_manual_interface_produce)
  if(NUTTX_SELECTED_PLATFORM OR NUTTX_SELECTED_PROFILE OR
     NOT IS_ABSOLUTE "${NUTTX_SELECTED_MANUAL_CONFIG}" OR
     NOT IS_DIRECTORY "${NUTTX_SELECTED_MANUAL_CONFIG}")
    message(FATAL_ERROR "NuttxSDK manual C mode requires one pinned bundle")
  endif()
  math(EXPR _last "${NUTTX_SELECTED_COUNT}-1")
  foreach(_i RANGE 0 ${_last})
    set(_kind "${NUTTX_SELECTED_${_i}_KIND}")
    if(_kind STREQUAL "DRIVER")
      message(FATAL_ERROR "NuttxSDK manual C mode has no selected DRIVER package")
    endif()
  endforeach()
  find_package(Python3 REQUIRED COMPONENTS Interpreter QUIET)
  set(_producer "${NUTTX_DIR}/tools/ModuleSdk/produce_source_projection.py")
  set(_schema "${NUTTX_DIR}/tools/PlatformConfigSchema/schema/abi.schema.json")
  set(_core_interfaces "${NUTTX_DIR}/generated/typed/core_interface_templates.json")
  set(_out "${CMAKE_BINARY_DIR}/generated/typed")
  foreach(_input IN ITEMS "${_producer}" "${_schema}" "${_core_interfaces}")
    if(NOT EXISTS "${_input}")
      message(FATAL_ERROR "NuttxSDK manual C core interface input missing: ${_input}")
    endif()
  endforeach()
  execute_process(
    COMMAND "${Python3_EXECUTABLE}" "${_producer}"
      --core-schema "${_schema}"
      --core-interfaces "${_core_interfaces}"
      --out-dir "${_out}"
    RESULT_VARIABLE _result ERROR_VARIABLE _error)
  if(NOT _result EQUAL 0)
    message(FATAL_ERROR "NuttxSDK manual C interface producer failed: ${_error}")
  endif()
  foreach(_name IN ITEMS product_source_extension.h
                          product_source_extension.c
                          product_interface_templates.json)
    if(NOT EXISTS "${_out}/${_name}")
      message(FATAL_ERROR "NuttxSDK manual C interface output missing: ${_name}")
    endif()
  endforeach()
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    "${_producer}" "${_schema}" "${_core_interfaces}")
endfunction()

function(nuttx_module_targetabi_produce)
  if(NOT NUTTX_SELECTED_MODULES_FILE)
    message(FATAL_ERROR "TargetAbi requires a pinned selected module manifest")
  endif()
  if(NOT CMAKE_C_COMPILER OR NOT CMAKE_OBJCOPY)
    message(FATAL_ERROR "TargetAbi requires selected C compiler and objcopy")
  endif()
  if(CMAKE_CONFIGURATION_TYPES AND NOT CMAKE_BUILD_TYPE)
    message(FATAL_ERROR
      "TargetAbi pre-P6 probe needs one selected C build configuration")
  endif()
  set(_config "${CMAKE_BINARY_DIR}/.config")
  set(_config_h "${CMAKE_BINARY_DIR}/include/nuttx/config.h")
  foreach(_input IN ITEMS "${_config}" "${_config_h}")
    if(NOT EXISTS "${_input}")
      message(FATAL_ERROR "TargetAbi resolved configuration input missing: ${_input}")
    endif()
  endforeach()

  find_package(Python3 REQUIRED COMPONENTS Interpreter QUIET)
  set(_registry "${NUTTX_DIR}/tools/ModuleSdk/targetabi/target-abi-v1.json")
  set(_producer "${NUTTX_DIR}/tools/ModuleSdk/targetabi/produce.py")
  set(_arguments
    "--registry=${_registry}"
    "--selected-manifest=${NUTTX_SELECTED_MODULES_FILE}"
    "--core=${NUTTX_DIR}"
    "--build-dir=${CMAKE_BINARY_DIR}"
    "--compiler=${CMAKE_C_COMPILER}"
    "--objcopy=${CMAKE_OBJCOPY}"
    "--resolved-config=${_config}"
    "--config-header=${_config_h}"
    "--include=${CMAKE_BINARY_DIR}/include"
    "--include=${NUTTX_DIR}/include")

  separate_arguments(_c_flags NATIVE_COMMAND "${CMAKE_C_FLAGS}")
  if(CMAKE_BUILD_TYPE)
    string(TOUPPER "${CMAKE_BUILD_TYPE}" _build_type)
    set(_config_flags_name "CMAKE_C_FLAGS_${_build_type}")
    if(DEFINED ${_config_flags_name})
      separate_arguments(_config_flags NATIVE_COMMAND
                         "${${_config_flags_name}}")
      list(APPEND _c_flags ${_config_flags})
    endif()
  endif()
  get_directory_property(_directory_options COMPILE_OPTIONS)
  foreach(_option IN LISTS _directory_options)
    if(_option MATCHES "^\\$<\\$<COMPILE_LANGUAGE:C>:(.*)>$")
      list(APPEND _c_flags "${CMAKE_MATCH_1}")
    elseif(_option MATCHES "^\\$<\\$<COMPILE_LANGUAGE:ASM>:")
      continue()
    elseif(_option MATCHES "\\$<")
      message(FATAL_ERROR
        "TargetAbi cannot evaluate a selected C directory option: ${_option}")
    else()
      list(APPEND _c_flags "${_option}")
    endif()
  endforeach()
  get_directory_property(_definitions COMPILE_DEFINITIONS)
  foreach(_definition IN LISTS _definitions)
    if(_definition MATCHES "\\$<")
      message(FATAL_ERROR
        "TargetAbi cannot evaluate a selected C definition: ${_definition}")
    endif()
    list(APPEND _c_flags "-D${_definition}")
  endforeach()
  if(CMAKE_C_COMPILER_ARG1)
    separate_arguments(_compiler_arg1 NATIVE_COMMAND "${CMAKE_C_COMPILER_ARG1}")
    list(PREPEND _c_flags ${_compiler_arg1})
  endif()
  if(CMAKE_C_COMPILER_TARGET AND CMAKE_C_COMPILER_ID MATCHES "^(Clang|AppleClang)$")
    list(APPEND _c_flags "--target=${CMAKE_C_COMPILER_TARGET}")
  endif()
  foreach(_flag IN LISTS _c_flags)
    list(APPEND _arguments "--cc-arg=${_flag}")
  endforeach()

  execute_process(
    COMMAND "${Python3_EXECUTABLE}" "${_producer}" ${_arguments}
    WORKING_DIRECTORY "${CMAKE_BINARY_DIR}"
    RESULT_VARIABLE _result OUTPUT_VARIABLE _output ERROR_VARIABLE _error
    OUTPUT_STRIP_TRAILING_WHITESPACE)
  if(NOT _result EQUAL 0)
    message(FATAL_ERROR "NuttxSDK TargetAbi producer failed before Host P0:\n${_error}")
  endif()
  set(_output_dir "${CMAKE_BINARY_DIR}/targetabi")
  set(_layout "${_output_dir}/target-abi.layout")
  set(_sidecar "${_output_dir}/target-abi.provenance.json")
  set(_expected "${_output_dir}/target-abi.expected.json")
  set(_closure "${_output_dir}/dependencies.txt")
  foreach(_artifact IN ITEMS "${_layout}" "${_sidecar}" "${_expected}"
                             "${_closure}")
    if(NOT EXISTS "${_artifact}")
      message(FATAL_ERROR "TargetAbi producer omitted ${_artifact}")
    endif()
  endforeach()
  file(STRINGS "${_closure}" _dependencies)
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    "${_producer}" ${_dependencies})
  set(NUTTX_TARGET_ABI_LAYOUT "${_layout}" PARENT_SCOPE)
  set(NUTTX_TARGET_ABI_PROVENANCE "${_sidecar}" PARENT_SCOPE)
  set(NUTTX_TARGET_ABI_EXPECTED "${_expected}" PARENT_SCOPE)
  message(STATUS "NuttxSDK TargetAbi extracted ${_layout}")
endfunction()

function(nuttx_module_targetabi_stage)
  foreach(_input IN ITEMS "${NUTTX_TARGET_ABI_LAYOUT}"
                          "${NUTTX_TARGET_ABI_PROVENANCE}"
                          "${NUTTX_TARGET_ABI_EXPECTED}"
                          "${NUTTX_SELECTED_PLATFORM}"
                          "${NUTTX_SELECTED_PROFILE}")
    if(NOT IS_ABSOLUTE "${_input}" OR NOT EXISTS "${_input}")
      message(FATAL_ERROR "NuttxSDK Host Stage input is missing: ${_input}")
    endif()
  endforeach()
  if(NOT IS_ABSOLUTE "${NUTTX_PLATFORM_OUTPUT_ROOT}")
    message(FATAL_ERROR "NuttxSDK Host Stage output root must be absolute")
  endif()
  find_package(Python3 REQUIRED COMPONENTS Interpreter QUIET)
  set(_interface_producer "${NUTTX_DIR}/tools/ModuleSdk/produce_source_projection.py")
  set(_interface_schema "${NUTTX_DIR}/tools/PlatformConfigSchema/schema/abi.schema.json")
  set(_core_interface_manifest "${NUTTX_DIR}/generated/typed/core_interface_templates.json")
  set(_interface_out "${CMAKE_BINARY_DIR}/generated/typed")
  set(_product_interface_manifest "${_interface_out}/product_interface_templates.json")
  if(NOT EXISTS "${_core_interface_manifest}")
    message(FATAL_ERROR "NuttxSDK controlled core interface templates missing: ${_core_interface_manifest}")
  endif()
  set(_interface_inputs
    "${_interface_producer}" "${_interface_schema}"
    "${NUTTX_DIR}/tools/ModuleSdk/module_metadata.py"
    "${_core_interface_manifest}" "${NUTTX_SELECTED_MODULES_FILE}"
    "${NUTTX_DIR}/include/nuttx/typed/diagnostics.h"
    "${NUTTX_DIR}/include/nuttx/typed/device.h"
    "${NUTTX_DIR}/include/nuttx/typed/types.h")
  math(EXPR _selected_last "${NUTTX_SELECTED_COUNT}-1")
  set(_driver_count 0)
  foreach(_i RANGE 0 ${_selected_last})
    set(_prefix "NUTTX_SELECTED_${_i}_")
    if("${${_prefix}KIND}" STREQUAL "DRIVER")
      math(EXPR _driver_count "${_driver_count}+1")
      set(_schema_dir "${${_prefix}SCHEMA_DIR}")
      if(NOT IS_ABSOLUTE "${_schema_dir}" OR
         NOT IS_DIRECTORY "${_schema_dir}")
        message(FATAL_ERROR
          "NuttxSDK selected DRIVER schemaDir is invalid: ${_schema_dir}")
      endif()
      file(GLOB _options_headers CONFIGURE_DEPENDS
        "${_schema_dir}/*_options.h")
      list(LENGTH _options_headers _options_count)
      if(NOT _options_count EQUAL 1)
        message(FATAL_ERROR
          "NuttxSDK selected DRIVER must have one options header: ${_schema_dir}")
      endif()
      list(APPEND _interface_inputs "${_options_headers}")
    endif()
  endforeach()
  if(_driver_count GREATER 1)
    message(FATAL_ERROR "NuttxSDK selected interface producer supports one DRIVER")
  endif()
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    ${_interface_inputs})
  execute_process(
    COMMAND "${Python3_EXECUTABLE}" "${_interface_producer}"
      --core-schema "${_interface_schema}"
      --selected-manifest "${NUTTX_SELECTED_MODULES_FILE}"
      --out-dir "${_interface_out}"
    WORKING_DIRECTORY "${CMAKE_BINARY_DIR}"
    RESULT_VARIABLE _interface_result ERROR_VARIABLE _interface_error)
  if(NOT _interface_result EQUAL 0 OR
     NOT EXISTS "${_product_interface_manifest}")
    message(FATAL_ERROR
      "NuttxSDK selected interface producer failed before Host Stage:\n${_interface_error}")
  endif()
  file(READ "${NUTTX_TARGET_ABI_PROVENANCE}" _targetabi_sidecar)
  string(JSON _target_compiler ERROR_VARIABLE _json_error
         GET "${_targetabi_sidecar}" compiler path)
  if(_json_error OR NOT IS_ABSOLUTE "${_target_compiler}")
    message(FATAL_ERROR "NuttxSDK TargetAbi compiler pin is invalid")
  endif()
  string(JSON _target_objcopy ERROR_VARIABLE _json_error
         GET "${_targetabi_sidecar}" objcopy path)
  if(_json_error OR NOT IS_ABSOLUTE "${_target_objcopy}")
    message(FATAL_ERROR "NuttxSDK TargetAbi objcopy pin is invalid")
  endif()

  find_program(_dotnet_executable dotnet REQUIRED)
  if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    set(_host_configuration Debug)
  else()
    set(_host_configuration Release)
  endif()
  execute_process(
    COMMAND "${_dotnet_executable}" run --project
      "${NUTTX_DIR}/tools/platform-config/platform-config.csproj"
      --configuration "${_host_configuration}" -- stage
      --configuration "${_host_configuration}"
      --source "${NUTTX_SELECTED_PLATFORM}"
      --profile "${NUTTX_SELECTED_PROFILE}"
      --output "${NUTTX_PLATFORM_OUTPUT_ROOT}"
      --selected-manifest "${NUTTX_SELECTED_MODULES_FILE}"
      --product-interface-manifest "${_product_interface_manifest}"
      --resolved-config "${CMAKE_BINARY_DIR}/.config"
      --target-abi-layout "${NUTTX_TARGET_ABI_LAYOUT}"
      --target-abi-provenance "${NUTTX_TARGET_ABI_PROVENANCE}"
      --target-abi-expected "${NUTTX_TARGET_ABI_EXPECTED}"
      --target-abi-registry
        "${NUTTX_DIR}/tools/ModuleSdk/targetabi/target-abi-v1.json"
      --target-compiler "${_target_compiler}"
      --target-objcopy "${_target_objcopy}"
    WORKING_DIRECTORY "${CMAKE_BINARY_DIR}"
    RESULT_VARIABLE _stage_result OUTPUT_VARIABLE _stage_output
    ERROR_VARIABLE _stage_error)
  if(NOT _stage_result EQUAL 0)
    message(FATAL_ERROR "NuttxSDK Host Stage failed before native build:\n${_stage_error}")
  endif()
  string(REGEX MATCHALL "(^|\n)STAGED [^\r\n]+" _stage_lines
         "${_stage_output}")
  list(LENGTH _stage_lines _stage_count)
  if(NOT _stage_count EQUAL 1)
    message(FATAL_ERROR "NuttxSDK Host Stage did not return one generation directory")
  endif()
  list(GET _stage_lines 0 _stage_line)
  string(REGEX REPLACE "^\n?STAGED " "" _stage_dir "${_stage_line}")
  string(STRIP "${_stage_dir}" _stage_dir)
  if(NOT IS_ABSOLUTE "${_stage_dir}" OR
     NOT EXISTS "${_stage_dir}/generation-receipt.json")
    message(FATAL_ERROR "NuttxSDK Host Stage returned an invalid generation: ${_stage_dir}")
  endif()
  set(NUTTX_PLATFORM_STAGE_DIR "${_stage_dir}" PARENT_SCOPE)
endfunction()

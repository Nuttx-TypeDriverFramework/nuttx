function(nuttx_module_native_setup)
  add_library(nuttx_build_config INTERFACE)
  add_library(NuttxBuild::Config ALIAS nuttx_build_config)
  target_include_directories(nuttx_build_config INTERFACE
    "${CMAKE_BINARY_DIR}/include" "${NUTTX_DIR}/include")
  target_compile_definitions(nuttx_build_config INTERFACE __NuttX__)
  target_link_libraries(nuttx PRIVATE nuttx_build_config)
endfunction()

function(_nuttx_module_target_sources out out_unknown target)
  set(_stack ${ARGN})
  if(target IN_LIST _stack)
    message(FATAL_ERROR "NuttxSDK recursive target SOURCES expansion at ${target}")
  endif()
  list(APPEND _stack "${target}")
  get_target_property(_items "${target}" SOURCES)
  get_target_property(_base "${target}" SOURCE_DIR)
  set(_resolved "")
  set(_unknown "")
  if(_items AND NOT _items STREQUAL "_items-NOTFOUND")
    foreach(_item IN LISTS _items)
      if(_item MATCHES "^\\$<TARGET_PROPERTY:([^,>]+),SOURCES>$")
        set(_referenced "${CMAKE_MATCH_1}")
        if(NOT TARGET "${_referenced}")
          message(FATAL_ERROR "NuttxSDK target SOURCES refers to missing ${_referenced}")
        endif()
        _nuttx_module_target_sources(_nested _nested_unknown "${_referenced}" ${_stack})
        list(APPEND _resolved ${_nested})
        list(APPEND _unknown ${_nested_unknown})
        continue()
      elseif(_item MATCHES "\\$<")
        list(APPEND _unknown "${target}:${_item}")
        continue()
      elseif(IS_ABSOLUTE "${_item}")
        set(_path "${_item}")
      else()
        get_filename_component(_path "${_item}" ABSOLUTE BASE_DIR "${_base}")
      endif()
      if(EXISTS "${_path}")
        get_filename_component(_path "${_path}" REALPATH)
      endif()
      list(APPEND _resolved "${_path}")
    endforeach()
  endif()
  set(${out} "${_resolved}" PARENT_SCOPE)
  set(${out_unknown} "${_unknown}" PARENT_SCOPE)
endfunction()

function(nuttx_module_load_native)
  set(_loaded_sources "${NUTTX_MODULE_SOC_SOURCE_ROOT}" "${NUTTX_MODULE_BOARD_DIR}")
  set(_selected_native_sources "")
  set(_selected_native_targets "")
  set(_selected_driver_schema_dirs "")
  set(_unknown_source_owners "")
  math(EXPR _last "${NUTTX_SELECTED_COUNT}-1")
  foreach(_i RANGE 0 ${_last})
    set(_prefix "NUTTX_SELECTED_${_i}_")
    set(_config "${${_prefix}PACKAGE_CONFIG}")
    if(NOT EXISTS "${_config}")
      message(FATAL_ERROR "NuttxSDK selected package Config missing: ${_config}")
    endif()
    # Real Config package identity was captured while the outer find_package ran.
    set(_package "${${_prefix}PACKAGE_NAME}")
    set(_version "${${_prefix}VERSION}")
    get_filename_component(_config_dir "${_config}" DIRECTORY)
    find_package(${_package} ${_version} EXACT CONFIG REQUIRED
                 PATHS "${_config_dir}" NO_DEFAULT_PATH)
    set(_module "${${_prefix}TARGET}")
    if(NOT TARGET "${_module}")
      message(FATAL_ERROR "NuttxSDK selected Config did not register ${_module}: ${_config}")
    endif()
    foreach(_field KIND VERSION PACKAGE_NAME PACKAGE_CONFIG METADATA SDK_ABI SCHEMA_ABI SOURCE_DIR NATIVE_TARGET DEPENDS DEPENDENCY_PACKAGES DEPENDENCY_VERSIONS HOST_PROJECT SCHEMA_DIR KCONFIG DEVICE_TREE_AUTHOR SOC_SELECTION_KCONFIG SOC_ALIAS_KCONFIG SOC_SELECTION_SYMBOL SILICON_SELECTION_SYMBOL SOC_SOURCE_ROOT SOC_INCLUDE_ROOT ARCH_ID CHIP_ID BOARD_CONFIG_ROOT LINKER_DIR LINKER_SCRIPT BOOT_OPS_REGISTER_HEADER BOOT_OPS_REGISTER_SYMBOL HEAP_ADMIT_HEADER HEAP_ADMIT_PRECHECK_SYMBOL HEAP_ADMIT_APPLY_SYMBOL HEAP_ADMIT_POSTCHECK_SYMBOL INTERNAL_USAGE_HEADER INTERNAL_OCCUPIED_SYMBOL TOOLCHAIN_FILE)
      get_target_property(_actual "${_module}" "NUTTX_MODULE_${_field}")
      if(_actual STREQUAL "_actual-NOTFOUND")
        set(_actual "")
      endif()
      if(NOT "${_actual}" STREQUAL "${${_prefix}${_field}}")
        message(FATAL_ERROR "NuttxSDK selected package changed ${_module} ${_field}")
      endif()
    endforeach()
    set(_source "${${_prefix}SOURCE_DIR}")
    if("${${_prefix}KIND}" STREQUAL "DRIVER")
      list(APPEND _selected_driver_schema_dirs "${${_prefix}SCHEMA_DIR}")
    endif()
    if(NOT _source IN_LIST _loaded_sources)
      if(NOT EXISTS "${_source}/CMakeLists.txt")
        message(FATAL_ERROR "NuttxSDK native CMakeLists.txt missing: ${_source}")
      endif()
      add_subdirectory("${_source}" "${CMAKE_BINARY_DIR}/selected-module-${_i}")
      list(APPEND _loaded_sources "${_source}")
    endif()
    set(_native "${${_prefix}NATIVE_TARGET}")
    if(NOT TARGET "${_native}")
      if(_source STREQUAL NUTTX_MODULE_SOC_SOURCE_ROOT OR
         _source STREQUAL NUTTX_MODULE_BOARD_DIR)
        message(FATAL_ERROR
          "NuttxSDK ${_native} is absent after the core consumed ${_source}; "
          "the package needs one source entry and an actual native target")
      endif()
      message(FATAL_ERROR "NuttxSDK selected native target missing: ${_native}")
    endif()
    get_target_property(_alias "${_native}" ALIASED_TARGET)
    if(_alias AND NOT _alias STREQUAL "_alias-NOTFOUND")
      set(_native "${_alias}")
    endif()
    get_target_property(_imported "${_native}" IMPORTED)
    get_target_property(_type "${_native}" TYPE)
    if(_imported OR NOT _type STREQUAL "STATIC_LIBRARY")
      message(FATAL_ERROR "NuttxSDK native target must resolve to a local STATIC library: ${_native}")
    endif()
    _nuttx_module_target_sources(_native_sources _native_unknown "${_native}")
    if(NOT _native_sources AND NOT _native_unknown)
      message(FATAL_ERROR "NuttxSDK selected native target has no sources: ${_native}")
    endif()
    list(APPEND _selected_native_targets "${_native}")
    list(APPEND _unknown_source_owners ${_native_unknown})
    get_property(_kernel_libs GLOBAL PROPERTY NUTTX_KERNEL_LIBRARIES)
    get_property(_system_libs GLOBAL PROPERTY NUTTX_SYSTEM_LIBRARIES)
    get_property(_extra_libs GLOBAL PROPERTY NUTTX_EXTRA_LIBRARIES)
    set(_linked_libs ${_kernel_libs} ${_system_libs} ${_extra_libs})
    foreach(_owner IN LISTS _linked_libs)
      if(TARGET "${_owner}" AND NOT _owner STREQUAL _native)
        _nuttx_module_target_sources(_owner_sources _owner_unknown "${_owner}")
        list(APPEND _unknown_source_owners ${_owner_unknown})
        foreach(_unit IN LISTS _native_sources)
          if(_unit IN_LIST _owner_sources)
            message(FATAL_ERROR
              "NuttxSDK duplicate compilation unit ${_unit}: ${_owner} and ${_native}")
          endif()
        endforeach()
      endif()
    endforeach()
    foreach(_unit IN LISTS _native_sources)
      if(_unit IN_LIST _selected_native_sources)
        message(FATAL_ERROR "NuttxSDK selected modules compile ${_unit} more than once")
      endif()
      list(APPEND _selected_native_sources "${_unit}")
    endforeach()
    if(NOT _native IN_LIST _linked_libs)
      nuttx_add_external_library("${_native}" MODE KERNEL)
    endif()
  endforeach()

  # Generator-evaluated source lists settle expressions beyond TARGET_PROPERTY.
  list(REMOVE_DUPLICATES _selected_native_targets)
  list(REMOVE_DUPLICATES _linked_libs)
  set(_owner_targets ${_selected_native_targets} ${_linked_libs})
  list(REMOVE_DUPLICATES _owner_targets)
  set(_owner_files "")
  set(_owner_index 0)
  foreach(_owner IN LISTS _owner_targets)
    if(NOT TARGET "${_owner}")
      continue()
    endif()
    get_target_property(_owner_base "${_owner}" SOURCE_DIR)
    if(_owner IN_LIST _selected_native_targets)
      set(_owner_kind SELECTED)
    else()
      set(_owner_kind CORE)
    endif()
    set(_owner_file "${CMAKE_BINARY_DIR}/nuttx-owner-${_owner_index}-$<CONFIG>.txt")
    file(GENERATE OUTPUT "${_owner_file}"
      CONTENT "${_owner_kind}\n${_owner}\n${_owner_base}\n$<JOIN:$<TARGET_GENEX_EVAL:${_owner},$<TARGET_PROPERTY:${_owner},SOURCES>>,\n>"
      TARGET "${_owner}")
    list(APPEND _owner_files "${_owner_file}")
    math(EXPR _owner_index "${_owner_index}+1")
  endforeach()
  set(_verify_script "${CMAKE_BINARY_DIR}/nuttx-owner-verify-$<CONFIG>.cmake")
  file(GENERATE OUTPUT "${_verify_script}"
    CONTENT "set(NUTTX_OWNER_FILES [==[${_owner_files}]==])\ninclude(\"${CMAKE_CURRENT_FUNCTION_LIST_DIR}/nuttx_module_verify_sources.cmake\")\n")
  add_custom_target(nuttx_module_source_owner_check
    COMMAND "${CMAKE_COMMAND}" -P "${_verify_script}"
    DEPENDS ${_owner_files}
    COMMENT "Checking selected module compilation-unit ownership")
  add_dependencies(nuttx nuttx_module_source_owner_check)
  foreach(_native IN LISTS _selected_native_targets)
    add_dependencies("${_native}" nuttx_module_source_owner_check)
  endforeach()

  foreach(_source IN LISTS NUTTX_SELECTED_SOURCES)
    if(NOT EXISTS "${_source}")
      message(FATAL_ERROR "NuttxSDK application source missing: ${_source}")
    endif()
    target_sources(nuttx PRIVATE "${_source}")
  endforeach()

  if(NUTTX_SELECTED_MANUAL_CONFIG)
    if(NUTTX_SELECTED_PLATFORM OR NUTTX_SELECTED_PROFILE OR
       NOT IS_ABSOLUTE "${NUTTX_SELECTED_MANUAL_CONFIG}" OR
       NOT IS_DIRECTORY "${NUTTX_SELECTED_MANUAL_CONFIG}")
      message(FATAL_ERROR "NuttxSDK manual C bundle is not pinned")
    endif()
    get_filename_component(_manual "${NUTTX_SELECTED_MANUAL_CONFIG}" REALPATH)
    set(_manual_description "${_manual}/platform-description.c")
    set(_manual_bindings "${_manual}/platform-bsp-bindings.c")
    set(_manual_profile "${_manual}/generated/typed/product_profile.c")
    set(_manual_header "${_manual}/generated/typed/product_profile.h")
    set(_typed_projection
        "${NUTTX_DIR}/generated/typed/typed_source_projection.c")
    set(_typed_header
        "${NUTTX_DIR}/generated/typed/typed_source_projection.h")
    set(_extension
        "${CMAKE_BINARY_DIR}/generated/typed/product_source_extension.c")
    set(_extension_header
        "${CMAKE_BINARY_DIR}/generated/typed/product_source_extension.h")
    foreach(_required IN ITEMS "${_manual_description}" "${_manual_bindings}"
        "${_manual_profile}" "${_manual_header}" "${_typed_projection}"
        "${_typed_header}" "${_extension}" "${_extension_header}")
      if(NOT EXISTS "${_required}")
        message(FATAL_ERROR "NuttxSDK manual C source is missing: ${_required}")
      endif()
    endforeach()
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
      "${_manual_description}" "${_manual_bindings}"
      "${_manual_profile}" "${_manual_header}"
      "${_typed_projection}" "${_typed_header}"
      "${_extension}" "${_extension_header}")
    target_include_directories(nuttx_build_config INTERFACE
      "${CMAKE_BINARY_DIR}" "${_manual}" "${NUTTX_DIR}"
      "${NUTTX_MODULE_BOARD_DIR}/native/include"
      "${NUTTX_MODULE_SOC_INCLUDE_ROOT}"
      "${NUTTX_DIR}/drivers/typed/platform")
    foreach(_compiled_owner IN ITEMS arch board drivers nuttx)
      if(TARGET "${_compiled_owner}")
        target_include_directories("${_compiled_owner}" PRIVATE
          "${CMAKE_BINARY_DIR}" "${_manual}" "${NUTTX_DIR}"
          "${NUTTX_MODULE_BOARD_DIR}/native/include"
          "${NUTTX_MODULE_SOC_INCLUDE_ROOT}"
          "${NUTTX_DIR}/drivers/typed/platform")
      endif()
    endforeach()
    foreach(_compiled_owner IN LISTS _selected_native_targets)
      target_include_directories("${_compiled_owner}" PRIVATE
        "${CMAKE_BINARY_DIR}" "${_manual}" "${NUTTX_DIR}"
        "${NUTTX_MODULE_BOARD_DIR}/native/include"
        "${NUTTX_MODULE_SOC_INCLUDE_ROOT}"
        "${NUTTX_DIR}/drivers/typed/platform")
    endforeach()
    target_include_directories(drivers PRIVATE "${NUTTX_DIR}/fs")
    target_include_directories(fs PRIVATE "${_manual}")
    target_compile_definitions(nuttx PRIVATE OS_TYPED_CORE_UART_ONLY=1)
    target_sources(nuttx PRIVATE "${_manual_description}" "${_manual_bindings}"
      "${_manual_profile}" "${_typed_projection}" "${_extension}")
    return()
  endif()

  # The final map must be checked before CURRENT is committed.  This configure
  # consumes only the immutable Stage receipt from this selected invocation.
  if(NOT IS_ABSOLUTE "${NUTTX_PLATFORM_STAGE_DIR}" OR
     NOT IS_DIRECTORY "${NUTTX_PLATFORM_STAGE_DIR}")
    message(FATAL_ERROR
      "NuttxSDK selected modules require a Host Stage absolute generation directory")
  endif()
  get_filename_component(NUTTX_PLATFORM_GENERATION_DIR
                         "${NUTTX_PLATFORM_STAGE_DIR}" REALPATH)
  set(_receipt "${NUTTX_PLATFORM_GENERATION_DIR}/generation-receipt.json")
  if(NOT EXISTS "${_receipt}")
    message(FATAL_ERROR "NuttxSDK Host Stage receipt is missing: ${_receipt}")
  endif()
  file(READ "${_receipt}" _receipt_json)
  string(JSON _receipt_version ERROR_VARIABLE _receipt_error
         GET "${_receipt_json}" formatVersion)
  if(_receipt_error OR NOT _receipt_version EQUAL 1)
    message(FATAL_ERROR "NuttxSDK Host Stage receipt format is invalid")
  endif()
  string(JSON _receipt_dir ERROR_VARIABLE _receipt_error
         GET "${_receipt_json}" absoluteGenerationDir)
  if(_receipt_error OR NOT IS_ABSOLUTE "${_receipt_dir}")
    message(FATAL_ERROR "NuttxSDK Host Stage receipt directory is invalid")
  endif()
  get_filename_component(_receipt_dir "${_receipt_dir}" REALPATH)
  if(NOT _receipt_dir STREQUAL NUTTX_PLATFORM_GENERATION_DIR)
    message(FATAL_ERROR "NuttxSDK Host Stage receipt differs from selected generation")
  endif()
  set(_registration "${NUTTX_PLATFORM_GENERATION_DIR}/platform-bsp-bindings.c")
  set(_description "${NUTTX_PLATFORM_GENERATION_DIR}/platform-description.c")
  set(_profile_source
      "${NUTTX_PLATFORM_GENERATION_DIR}/generated/typed/product_profile.c")
  set(_profile_header
      "${NUTTX_PLATFORM_GENERATION_DIR}/generated/typed/product_profile.h")
  set(_typed_projection
      "${NUTTX_DIR}/generated/typed/typed_source_projection.c")
  set(_typed_projection_header
      "${NUTTX_DIR}/generated/typed/typed_source_projection.h")
  set(_product_extension
      "${CMAKE_BINARY_DIR}/generated/typed/product_source_extension.c")
  set(_product_extension_header
      "${CMAKE_BINARY_DIR}/generated/typed/product_source_extension.h")
  set(_product_interfaces
      "${CMAKE_BINARY_DIR}/generated/typed/product_interface_templates.json")
  set(_dtb "${NUTTX_PLATFORM_GENERATION_DIR}/platform.dtb")
  set(_source_map "${NUTTX_PLATFORM_GENERATION_DIR}/source-map.json")
  set(_capability_reference
      "${NUTTX_PLATFORM_GENERATION_DIR}/capability-reference.json")
  set(_manifest "${NUTTX_PLATFORM_GENERATION_DIR}/configuration-manifest.json")
  if(NOT EXISTS "${_registration}" OR NOT EXISTS "${_description}" OR
     NOT EXISTS "${_profile_source}" OR NOT EXISTS "${_profile_header}" OR
     NOT EXISTS "${_product_extension}" OR
     NOT EXISTS "${_product_extension_header}" OR
     NOT EXISTS "${_product_interfaces}" OR
     NOT EXISTS "${_dtb}" OR NOT EXISTS "${_source_map}" OR
     NOT EXISTS "${_capability_reference}" OR NOT EXISTS "${_manifest}")
    message(FATAL_ERROR "NuttxSDK CURRENT generation lacks Host P6 bindings, C description, or manifest: ${NUTTX_PLATFORM_GENERATION_DIR}")
  endif()
  if(NOT EXISTS "${_typed_projection}" OR
     NOT EXISTS "${_typed_projection_header}")
    message(FATAL_ERROR
      "NuttxSDK controlled ABI source projection is missing from ${NUTTX_DIR}/generated/typed")
  endif()
  file(READ "${_product_interfaces}" _product_interface_json)
  string(JSON _selected_package_count ERROR_VARIABLE _product_interface_error
         GET "${_product_interface_json}" selectedPackageCount)
  if(_product_interface_error OR
     NOT _selected_package_count MATCHES "^[01]$")
    message(FATAL_ERROR "NuttxSDK selected package interface count is invalid")
  endif()
  if(_selected_package_count EQUAL 1)
    list(LENGTH _selected_driver_schema_dirs _selected_driver_count)
    if(NOT _selected_driver_count EQUAL 1)
      message(FATAL_ERROR
        "NuttxSDK selected external interface needs one DRIVER schemaDir")
    endif()
    list(GET _selected_driver_schema_dirs 0 _selected_driver_schema_dir)
    if(NOT IS_ABSOLUTE "${_selected_driver_schema_dir}" OR
       NOT IS_DIRECTORY "${_selected_driver_schema_dir}")
      message(FATAL_ERROR
        "NuttxSDK selected DRIVER schemaDir is invalid: ${_selected_driver_schema_dir}")
    endif()
    target_include_directories(nuttx PRIVATE "${_selected_driver_schema_dir}")
  endif()
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    "${_receipt}" "${_registration}" "${_description}"
    "${_profile_source}" "${_profile_header}" "${_dtb}"
    "${_source_map}" "${_capability_reference}" "${_manifest}"
    "${_typed_projection}" "${_typed_projection_header}")
  target_include_directories(nuttx_build_config INTERFACE
    "${CMAKE_BINARY_DIR}"
    "${NUTTX_PLATFORM_GENERATION_DIR}"
    "${NUTTX_DIR}"
    "${NUTTX_DIR}/drivers/typed/platform")
  foreach(_compiled_owner IN ITEMS arch board drivers nuttx)
    if(TARGET "${_compiled_owner}")
      target_include_directories("${_compiled_owner}" PRIVATE
        "${CMAKE_BINARY_DIR}"
        "${NUTTX_PLATFORM_GENERATION_DIR}"
        "${NUTTX_DIR}"
        "${NUTTX_DIR}/drivers/typed/platform")
    endif()
  endforeach()
  foreach(_compiled_owner IN LISTS _selected_native_targets)
    target_include_directories("${_compiled_owner}" PRIVATE
      "${CMAKE_BINARY_DIR}"
      "${NUTTX_PLATFORM_GENERATION_DIR}"
      "${NUTTX_DIR}"
      "${NUTTX_DIR}/drivers/typed/platform")
  endforeach()
  set_source_files_properties("${_registration}" "${_description}"
    "${_profile_source}" "${_product_extension}"
    PROPERTIES OBJECT_DEPENDS "${_manifest}")
  target_sources(nuttx PRIVATE "${_registration}" "${_description}"
    "${_profile_source}" "${_typed_projection}" "${_product_extension}")
endfunction()

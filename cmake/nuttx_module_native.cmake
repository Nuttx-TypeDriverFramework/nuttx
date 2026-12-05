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
    foreach(_field KIND VERSION PACKAGE_NAME PACKAGE_CONFIG METADATA SDK_ABI SOURCE_DIR NATIVE_TARGET DEPENDS DEPENDENCY_PACKAGES DEPENDENCY_VERSIONS HOST_PROJECT DEVICE_TREE_AUTHOR SOC_SOURCE_ROOT SOC_INCLUDE_ROOT DEVICE_TREE_ROOT ARCH_ID CHIP_ID BOARD_CONFIG_ROOT LINKER_SCRIPT TOOLCHAIN_FILE)
      get_target_property(_actual "${_module}" "NUTTX_MODULE_${_field}")
      if(_actual STREQUAL "_actual-NOTFOUND")
        set(_actual "")
      endif()
      if(NOT "${_actual}" STREQUAL "${${_prefix}${_field}}")
        message(FATAL_ERROR "NuttxSDK selected package changed ${_module} ${_field}")
      endif()
    endforeach()
    set(_source "${${_prefix}SOURCE_DIR}")
    if(NOT _source IN_LIST _loaded_sources)
      if(NOT EXISTS "${_source}/CMakeLists.txt")
        message(FATAL_ERROR "NuttxSDK native CMakeLists.txt missing: ${_source}")
      endif()
      add_subdirectory("${_source}" "${CMAKE_BINARY_DIR}/selected-module-${_i}")
      list(APPEND _loaded_sources "${_source}")
    endif()
    set(_native "${${_prefix}NATIVE_TARGET}")
    if(NOT TARGET "${_native}")
      if("${${_prefix}KIND}" STREQUAL "DRIVER")
        continue()
      endif()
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
    elseif("${${_prefix}KIND}" STREQUAL "BOARD" AND
           NOT CONFIG_ARCH_SIM AND
           NOT CONFIG_ARCH_TOOLCHAIN_TASKING)
      get_filename_component(_board_root "${NUTTX_MODULE_BOARD_DIR}" REALPATH)
      set(_has_custom_board_sources FALSE)
      foreach(_unit IN LISTS _native_sources)
        cmake_path(IS_PREFIX _board_root "${_unit}" NORMALIZE _is_board_unit)
        if(_is_board_unit)
          set(_has_custom_board_sources TRUE)
          break()
        endif()
      endforeach()
      if(_has_custom_board_sources)
        target_link_libraries(nuttx PRIVATE
          "-Wl,--whole-archive" "${_native}" "-Wl,--no-whole-archive")
      endif()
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
    set_source_files_properties("${_source}" TARGET_DIRECTORY nuttx PROPERTIES
      COMPILE_OPTIONS "-Wall;-Wextra;-Werror")
  endforeach()

  if(NOT IS_ABSOLUTE "${NUTTX_SELECTED_GENERATED_DIR}" OR
     NOT IS_DIRECTORY "${NUTTX_SELECTED_GENERATED_DIR}")
    message(FATAL_ERROR "NuttxSDK GENERATED_DIR is not pinned")
  endif()
  get_filename_component(_generated "${NUTTX_SELECTED_GENERATED_DIR}" REALPATH)
  set(_typed_firmware "${_generated}/typed_firmware.c")
  set(_devices_header "${_generated}/devices.h")
  set(_fingerprint_header "${_generated}/firmware_fingerprint.h")
  set(_firmware_layout "${_generated}/firmware_layout.ld")
  set(_board_dtb "${_generated}/board.dtb")
  set(_onchip_heap_spec "${_generated}/onchip_heap_spec.json")
  foreach(_required IN ITEMS "${_typed_firmware}" "${_devices_header}" "${_fingerprint_header}" "${_firmware_layout}" "${_board_dtb}" "${_onchip_heap_spec}")
    if(NOT EXISTS "${_required}")
      message(FATAL_ERROR "NuttxSDK generated typed artifact is missing: ${_required}")
    endif()
  endforeach()
  file(GLOB _all_generated_headers "${_generated}/*.h")
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    "${_typed_firmware}" "${_devices_header}" "${_fingerprint_header}" "${_firmware_layout}" "${_board_dtb}" "${_onchip_heap_spec}" ${_all_generated_headers})

  if(NUTTX_HARDWARE_CMSIS_PART_DEFINE)
    if(TARGET arch)
      target_compile_definitions(arch PRIVATE "${NUTTX_HARDWARE_CMSIS_PART_DEFINE}")
    endif()
    foreach(_native IN LISTS _selected_native_targets)
      target_compile_definitions("${_native}" PRIVATE "${NUTTX_HARDWARE_CMSIS_PART_DEFINE}")
    endforeach()
  endif()

  # Gate 4 Enforcement: out-of-tree modules and generated platform tables
  # receive ONLY public NuttX/Typed SDK headers and authorized chip/board/driver
  # public headers — never private ${NUTTX_DIR}, drivers/, or fs/!
  set(_extra_driver_includes "")
  math(EXPR _inc_last "${NUTTX_SELECTED_COUNT}-1")
  foreach(_i RANGE 0 ${_inc_last})
    foreach(_cand_inc "${NUTTX_SELECTED_${_i}_SOURCE_DIR}/native/include"
                      "${NUTTX_SELECTED_${_i}_SOURCE_DIR}/include")
      if(IS_DIRECTORY "${_cand_inc}")
        list(APPEND _extra_driver_includes "${_cand_inc}")
      endif()
    endforeach()
  endforeach()
  list(REMOVE_DUPLICATES _extra_driver_includes)

  target_include_directories(nuttx_build_config INTERFACE
    "${NUTTX_MODULE_BOARD_DIR}/native/include"
    "${NUTTX_MODULE_SOC_INCLUDE_ROOT}"
    ${_extra_driver_includes})
  set(_public_module_includes
    "${CMAKE_BINARY_DIR}/include"
    "${NUTTX_DIR}/include"
    "${NUTTX_MODULE_BOARD_DIR}/native/include"
    "${NUTTX_MODULE_SOC_INCLUDE_ROOT}"
    ${_extra_driver_includes})
  foreach(_compiled_owner IN ITEMS arch board nuttx ${_selected_native_targets})
    if(TARGET "${_compiled_owner}")
      target_include_directories("${_compiled_owner}" PRIVATE ${_public_module_includes})
    endif()
  endforeach()
  if(TARGET drivers)
    target_include_directories(drivers PRIVATE
      "${CMAKE_BINARY_DIR}/include"
      "${NUTTX_DIR}/include")
  endif()
  if(TARGET arch)
    target_sources(arch PRIVATE "${_typed_firmware}")
    set_source_files_properties("${_typed_firmware}" TARGET_DIRECTORY arch PROPERTIES
      COMPILE_OPTIONS "-Wall;-Wextra;-Werror")
  endif()

  # Force static-archive extraction of g_os_platform_boot_desc and
  # g_os_onchip_heaps from typed_firmware.c, and expose generated
  # firmware_layout.ld to the board linker script.
  target_link_options(nuttx PRIVATE
    "-L${CMAKE_BINARY_DIR}/include/generated/typed"
    "-Wl,-u,g_os_platform_boot_desc"
    "-Wl,-u,g_os_onchip_heaps")

  # Relink & re-patch nuttx whenever the heap spec or post-link patcher changes.
  set_property(TARGET nuttx APPEND PROPERTY LINK_DEPENDS
    "${_onchip_heap_spec}"
    "${NUTTX_DIR}/tools/patch_onchip_heaps.py")

  # Patch g_os_onchip_heaps in-place right after linking nuttx and strictly
  # before nuttx_generate_outputs() produces nuttx.hex / nuttx.bin / nuttx.elf.
  add_custom_command(
    TARGET nuttx POST_BUILD
    COMMAND "${Python3_EXECUTABLE}"
            "${NUTTX_DIR}/tools/patch_onchip_heaps.py"
            --elf "$<TARGET_FILE:nuttx>"
            --spec "${_onchip_heap_spec}"
            --unlink-on-error
    COMMENT "Deriving post-link on-chip free RAM heaps from ELF SHF_ALLOC sections"
    VERBATIM)
endfunction()

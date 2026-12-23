include(CMakeParseArguments)

function(nuttx_module_native_setup)
  # Public arch-neutral interface for external kind=="driver" / "service" modules:
  # ONLY public NuttX headers + arch-neutral flags; ZERO SoC defines, ZERO SoC/board include roots!
  add_library(nuttx_driver_public INTERFACE)
  add_library(NuttxBuild::DriverPublic ALIAS nuttx_driver_public)
  target_include_directories(nuttx_driver_public INTERFACE
    "${CMAKE_BINARY_DIR}/include"
    "${NUTTX_DIR}/include")
  target_compile_definitions(nuttx_driver_public INTERFACE __NuttX__)
  target_compile_options(nuttx_driver_public INTERFACE
    -ffunction-sections -fdata-sections)

  # Internal SoC/Board interface: inherits DriverPublic + SoC compile defines + SoC/board include roots.
  add_library(nuttx_soc_internal INTERFACE)
  add_library(NuttxBuild::SocInternal ALIAS nuttx_soc_internal)
  target_link_libraries(nuttx_soc_internal INTERFACE nuttx_driver_public)
  if(NUTTX_HARDWARE_SOC_DEFINES)
    target_compile_definitions(nuttx_soc_internal INTERFACE ${NUTTX_HARDWARE_SOC_DEFINES})
  endif()
  target_include_directories(nuttx_soc_internal INTERFACE
    "${NUTTX_MODULE_SOC_INCLUDE_ROOT}")
  if(NUTTX_MODULE_BOARD_INCLUDE_ROOT AND IS_DIRECTORY "${NUTTX_MODULE_BOARD_INCLUDE_ROOT}")
    target_include_directories(nuttx_soc_internal INTERFACE
      "${NUTTX_MODULE_BOARD_INCLUDE_ROOT}")
  endif()

  target_link_libraries(nuttx PRIVATE nuttx_driver_public)

  # Generate sdk_versions.h once project() has resolved CMAKE_C_COMPILER_ID/VERSION.
  include(nuttx_module_versions)
  nuttx_module_generate_versions()
endfunction()

# Declarative helper for out-of-tree driver/service modules (3-line root CMakeLists.txt).
function(nuttx_add_driver)
  if(NOT CONFIG_TYPED_DRIVER_FRAMEWORK)
    return()
  endif()
  cmake_parse_arguments(D "" "" "SOURCES;INCLUDE_DIRS" ${ARGN})
  if(D_UNPARSED_ARGUMENTS OR D_KEYWORDS_MISSING_VALUES OR NOT D_SOURCES)
    message(FATAL_ERROR "nuttx_add_driver requires SOURCES <file...>")
  endif()
  if(NOT _NUTTX_LOADING_MODULE_ID OR NOT _NUTTX_LOADING_MODULE_TARGET)
    message(FATAL_ERROR "nuttx_add_driver must be invoked from a module loaded by nuttx_module_load_native()")
  endif()

  string(REPLACE "." "__" _lib_name "${_NUTTX_LOADING_MODULE_ID}")
  set(_resolved_sources "")
  foreach(_src IN LISTS D_SOURCES)
    if(IS_ABSOLUTE "${_src}")
      list(APPEND _resolved_sources "${_src}")
    else()
      list(APPEND _resolved_sources "${CMAKE_CURRENT_SOURCE_DIR}/${_src}")
    endif()
  endforeach()

  add_library("${_lib_name}" STATIC ${_resolved_sources})
  if(_NUTTX_LOADING_MODULE_INCLUDE_DIR AND IS_DIRECTORY "${_NUTTX_LOADING_MODULE_INCLUDE_DIR}")
    target_include_directories("${_lib_name}" PUBLIC "${_NUTTX_LOADING_MODULE_INCLUDE_DIR}")
  endif()
  if(D_INCLUDE_DIRS)
    target_include_directories("${_lib_name}" PUBLIC ${D_INCLUDE_DIRS})
  endif()
  target_link_libraries("${_lib_name}" PRIVATE NuttxBuild::DriverPublic)
  target_compile_options("${_lib_name}" PRIVATE
    -Wall -Wextra -Werror)
  add_library("${_NUTTX_LOADING_MODULE_TARGET}" ALIAS "${_lib_name}")
endfunction()

function(_nuttx_module_target_sources out out_unknown target)
  set(_stack ${ARGN})
  if(target IN_LIST _stack)
    message(FATAL_ERROR "Recursive target SOURCES expansion at ${target}")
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
          message(FATAL_ERROR "Target SOURCES refers to missing ${_referenced}")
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
  file(READ "${NUTTX_WORKSPACE_INPUTS}" _inputs_json)
  set(_board_dll "")
  string(JSON _board_dll_type ERROR_VARIABLE _no_board_dll TYPE "${_inputs_json}" boardDll)
  if(NOT _no_board_dll AND _board_dll_type STREQUAL "STRING")
    string(JSON _board_dll GET "${_inputs_json}" boardDll)
  endif()
  string(JSON _mod_count LENGTH "${_inputs_json}" modules)
  if(NOT _board_dll AND _mod_count LESS 2)
    message(FATAL_ERROR "NUTTX_WORKSPACE_INPUTS must contain at least one board and one soc module")
  elseif(_board_dll AND _mod_count LESS 1)
    message(FATAL_ERROR "NUTTX_WORKSPACE_INPUTS must contain at least one soc module")
  endif()

  set(_selected_native_sources "")
  set(_selected_native_targets "")
  set(_extra_module_includes "")

  math(EXPR _last "${_mod_count} - 1")
  foreach(_i RANGE 0 ${_last})
    string(JSON _mod GET "${_inputs_json}" modules ${_i})
    string(JSON _id GET "${_mod}" id)
    string(JSON _kind GET "${_mod}" kind)
    string(JSON _cmake_target GET "${_mod}" cmakeTarget)

    if(_kind STREQUAL "kernel" OR _kind STREQUAL "apps")
      continue()
    endif()

    set(_include_dir "")
    string(JSON _inc_val ERROR_VARIABLE _no_inc GET "${_mod}" includeDir)
    if(NOT _no_inc AND _inc_val)
      file(TO_CMAKE_PATH "${_inc_val}" _include_dir)
    endif()

    set(_native_dir "")
    string(JSON _nat_val ERROR_VARIABLE _no_nat GET "${_mod}" nativeDir)
    if(NOT _no_nat AND _nat_val)
      file(TO_CMAKE_PATH "${_nat_val}" _native_dir)
    endif()

    if(_kind STREQUAL "soc")
      set(_native "arch")
    elseif(_kind STREQUAL "board")
      set(_native "board")
    else()
      # D26: In boardDll mode, only compile and expose headers for driver/service modules instantiated via `new` in board.cs.
      if(_board_dll AND DEFINED NUTTX_HARDWARE_ACTIVE_MODULES AND NOT _id IN_LIST NUTTX_HARDWARE_ACTIVE_MODULES)
        continue()
      endif()
      if(_include_dir AND IS_DIRECTORY "${_include_dir}")
        list(APPEND _extra_module_includes "${_include_dir}")
      endif()
      if(_native_dir)
        if(NOT EXISTS "${_native_dir}/CMakeLists.txt")
          string(JSON _mod_root ERROR_VARIABLE _no_mroot GET "${_mod}" root)
          if(NOT _no_mroot AND _mod_root)
            file(TO_CMAKE_PATH "${_mod_root}" _mod_root)
            if(EXISTS "${_mod_root}/CMakeLists.txt")
              set(_native_dir "${_mod_root}")
            endif()
          endif()
        endif()
        if(NOT EXISTS "${_native_dir}/CMakeLists.txt")
          message(FATAL_ERROR "Module ${_id} native CMakeLists.txt missing: ${_native_dir}")
        endif()
        set(_NUTTX_LOADING_MODULE_ID "${_id}")
        set(_NUTTX_LOADING_MODULE_TARGET "${_cmake_target}")
        set(_NUTTX_LOADING_MODULE_INCLUDE_DIR "${_include_dir}")
        add_subdirectory("${_native_dir}" "${CMAKE_BINARY_DIR}/selected-module-${_i}")
        unset(_NUTTX_LOADING_MODULE_ID)
        unset(_NUTTX_LOADING_MODULE_TARGET)
        unset(_NUTTX_LOADING_MODULE_INCLUDE_DIR)
      endif()
      set(_native "${_cmake_target}")
      if(NOT TARGET "${_native}")
        continue()
      endif()
      get_target_property(_ext_alias "${_native}" ALIASED_TARGET)
      if(_ext_alias AND NOT _ext_alias STREQUAL "_ext_alias-NOTFOUND")
        set(_ext_real "${_ext_alias}")
      else()
        set(_ext_real "${_native}")
      endif()
      target_link_libraries("${_ext_real}" PRIVATE NuttxBuild::DriverPublic)
    endif()

    if(NOT TARGET "${_native}")
      message(FATAL_ERROR "Selected native target missing for ${_id}: ${_native}")
    endif()
    get_target_property(_alias "${_native}" ALIASED_TARGET)
    if(_alias AND NOT _alias STREQUAL "_alias-NOTFOUND")
      set(_native "${_alias}")
    endif()
    get_target_property(_imported "${_native}" IMPORTED)
    get_target_property(_type "${_native}" TYPE)
    if(_imported OR NOT _type STREQUAL "STATIC_LIBRARY")
      message(FATAL_ERROR "Module native target must resolve to a local STATIC library: ${_native}")
    endif()

    _nuttx_module_target_sources(_native_sources _native_unknown "${_native}")
    if(NOT _native_sources AND NOT _native_unknown)
      message(FATAL_ERROR "Selected native target has no sources: ${_native}")
    endif()
    list(APPEND _selected_native_targets "${_native}")

    get_property(_kernel_libs GLOBAL PROPERTY NUTTX_KERNEL_LIBRARIES)
    get_property(_system_libs GLOBAL PROPERTY NUTTX_SYSTEM_LIBRARIES)
    get_property(_extra_libs GLOBAL PROPERTY NUTTX_EXTRA_LIBRARIES)
    set(_linked_libs ${_kernel_libs} ${_system_libs} ${_extra_libs})
    foreach(_owner IN LISTS _linked_libs)
      if(TARGET "${_owner}" AND NOT _owner STREQUAL _native)
        _nuttx_module_target_sources(_owner_sources _owner_unknown "${_owner}")
        foreach(_unit IN LISTS _native_sources)
          if(_unit IN_LIST _owner_sources)
            message(FATAL_ERROR
              "Duplicate compilation unit ${_unit}: ${_owner} and ${_native}")
          endif()
        endforeach()
      endif()
    endforeach()
    foreach(_unit IN LISTS _native_sources)
      if(_unit IN_LIST _selected_native_sources)
        message(FATAL_ERROR "Selected modules compile ${_unit} more than once")
      endif()
      list(APPEND _selected_native_sources "${_unit}")
    endforeach()

    if(NOT _native IN_LIST _linked_libs)
      nuttx_add_external_library("${_native}" MODE KERNEL)
    elseif(_kind STREQUAL "board" AND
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

  if(NOT CONFIG_ARCH_SIM)
    # Strip upstream -Wl,--entry=__start ONLY when the selected SoC explicitly specifies
    # a different linker entry symbol (e.g. "start" on ARM Cortex-M), preserving RISC-V "__start".
    if(NUTTX_HARDWARE_LINKER_ENTRY_SYMBOL AND NOT NUTTX_HARDWARE_LINKER_ENTRY_SYMBOL STREQUAL "__start")
      get_target_property(_nuttx_link_opts nuttx LINK_OPTIONS)
      if(_nuttx_link_opts AND NOT _nuttx_link_opts STREQUAL "_nuttx_link_opts-NOTFOUND")
        list(REMOVE_ITEM _nuttx_link_opts "-Wl,--entry=__start")
        set_property(TARGET nuttx PROPERTY LINK_OPTIONS "${_nuttx_link_opts}")
      endif()
    endif()
    # Apply default SoC/board linker script only if a custom board CMakeLists.txt did not override it.
    get_property(_existing_ld GLOBAL PROPERTY LD_SCRIPT)
    if(NOT _existing_ld)
      if(NOT IS_ABSOLUTE "${NUTTX_MODULE_LINKER_SCRIPT}" OR NOT EXISTS "${NUTTX_MODULE_LINKER_SCRIPT}")
        message(FATAL_ERROR "Selected linker script is missing: ${NUTTX_MODULE_LINKER_SCRIPT}")
      endif()
      set_property(GLOBAL PROPERTY LD_SCRIPT "${NUTTX_MODULE_LINKER_SCRIPT}")
    endif()
  endif()

  # Generator-evaluated source lists settle expressions beyond TARGET_PROPERTY.
  get_property(_kernel_libs GLOBAL PROPERTY NUTTX_KERNEL_LIBRARIES)
  get_property(_system_libs GLOBAL PROPERTY NUTTX_SYSTEM_LIBRARIES)
  get_property(_extra_libs GLOBAL PROPERTY NUTTX_EXTRA_LIBRARIES)
  set(_linked_libs ${_kernel_libs} ${_system_libs} ${_extra_libs})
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
    math(EXPR _owner_index "${_owner_index} + 1")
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
      message(FATAL_ERROR "Application source missing: ${_source}")
    endif()
    target_sources(nuttx PRIVATE "${_source}")
    set_source_files_properties("${_source}" TARGET_DIRECTORY nuttx PROPERTIES
      COMPILE_OPTIONS "-Wall;-Wextra;-Werror")
  endforeach()

  if(NOT IS_ABSOLUTE "${NUTTX_SELECTED_GENERATED_DIR}" OR
     NOT IS_DIRECTORY "${NUTTX_SELECTED_GENERATED_DIR}")
    message(FATAL_ERROR "GENERATED_DIR is not pinned")
  endif()
  get_filename_component(_generated "${NUTTX_SELECTED_GENERATED_DIR}" REALPATH)
  set(_typed_firmware "${_generated}/typed_firmware.c")
  set(_default_dtb_c "${_generated}/default_dtb.c")
  set(_devices_header "${_generated}/devices.h")
  set(_fingerprint_header "${_generated}/firmware_fingerprint.h")
  set(_firmware_memory "${_generated}/firmware_memory.ld")
  set(_firmware_layout "${_generated}/firmware_layout.ld")
  set(_board_dtb "${_generated}/board.dtb")
  set(_onchip_heap_spec "${_generated}/onchip_heap_spec.json")
  foreach(_required IN ITEMS "${_typed_firmware}" "${_default_dtb_c}" "${_devices_header}" "${_fingerprint_header}" "${_firmware_memory}" "${_firmware_layout}" "${_board_dtb}" "${_onchip_heap_spec}")
    if(NOT EXISTS "${_required}")
      message(FATAL_ERROR "Generated typed artifact is missing: ${_required}")
    endif()
  endforeach()
  file(GLOB _all_generated_headers "${_generated}/*.h")
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    "${_typed_firmware}" "${_default_dtb_c}" "${_devices_header}" "${_fingerprint_header}" "${_firmware_memory}" "${_firmware_layout}" "${_board_dtb}" "${_onchip_heap_spec}" ${_all_generated_headers})

  # Strict C-Header & Macro Isolation:
  #   - External kind=="driver"/"service" targets receive ONLY NuttxBuild::DriverPublic (no SoC defines, no SoC/board include roots).
  #   - kind=="soc" (arch) and kind=="board" (board) receive NuttxBuild::SocInternal + external driver public include dirs.
  #   - nuttx receives NuttxBuild::DriverPublic + external driver public include dirs.
  list(REMOVE_DUPLICATES _extra_module_includes)
  foreach(_soc_owner IN ITEMS arch board)
    if(TARGET "${_soc_owner}")
      target_link_libraries("${_soc_owner}" PRIVATE NuttxBuild::SocInternal)
      if(_extra_module_includes)
        target_include_directories("${_soc_owner}" PRIVATE ${_extra_module_includes})
      endif()
    endif()
  endforeach()
  if(TARGET nuttx AND _extra_module_includes)
    target_include_directories(nuttx PRIVATE ${_extra_module_includes})
  endif()
  if(TARGET drivers)
    target_include_directories(drivers PRIVATE
      "${CMAKE_BINARY_DIR}/include"
      "${NUTTX_DIR}/include")
  endif()
  # Unconditional CONFIGURE_DEPENDS glob so 0 -> 1 and 1 -> 0 derived-board
  # constant assertion transitions automatically trigger CMake reconfiguration.
  file(GLOB _derived_check_files CONFIGURE_DEPENDS
    "${_generated}/derived_constants_check.c")

  if(TARGET arch)
    target_sources(arch PRIVATE "${_typed_firmware}" "${_default_dtb_c}")
    set_source_files_properties(
      "${_typed_firmware}" "${_default_dtb_c}"
      TARGET_DIRECTORY arch
      PROPERTIES COMPILE_OPTIONS "-Wall;-Wextra;-Werror")
    if(_derived_check_files)
      target_sources(arch PRIVATE ${_derived_check_files})
      set_source_files_properties(
        ${_derived_check_files}
        TARGET_DIRECTORY arch
        PROPERTIES COMPILE_OPTIONS "-Wall;-Wextra;-Werror")
    endif()
  endif()

  # Force static-archive extraction of g_os_platform_boot_desc and
  # g_os_onchip_heaps from typed_firmware.c, and expose generated
  # firmware_memory.ld / firmware_layout.ld to the linker script.
  target_link_options(nuttx PRIVATE
    "-L${CMAKE_BINARY_DIR}/include/generated/typed"
    "-Wl,-u,g_os_platform_boot_desc"
    "-Wl,-u,g_os_onchip_heaps")

  # Relink & re-patch nuttx whenever linker fragments, heap spec, or post-link patcher change.
  set_property(TARGET nuttx APPEND PROPERTY LINK_DEPENDS
    "${_firmware_memory}"
    "${_firmware_layout}"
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

  # Defer companion nuttx.icself rule until after nuttx_generate_outputs(nuttx)
  # has declared nuttx.elf, nuttx-elf, and nuttx.manifest in root CMakeLists.txt.
  if(NOT CONFIG_ARCH_SIM AND NUTTX_CSCONFIG_DIR)
    cmake_language(DEFER CALL _nuttx_module_register_icself)
  endif()
endfunction()

function(_nuttx_module_register_icself)
  if(CONFIG_ARCH_SIM OR NOT NUTTX_CSCONFIG_DIR)
    return()
  endif()

  set(_elf_metadata_staging "${NUTTX_CSCONFIG_DIR}/elf-metadata.staging.json")
  add_custom_command(
    OUTPUT "${CMAKE_BINARY_DIR}/nuttx.icself"
    DEPENDS "${CMAKE_BINARY_DIR}/nuttx.elf"
            "${_elf_metadata_staging}"
    COMMAND "${CMAKE_COMMAND}" -E copy
            "${_elf_metadata_staging}"
            "${CMAKE_BINARY_DIR}/nuttx.icself"
    COMMENT "Publishing nuttx.icself build manifest"
    VERBATIM)
  add_custom_target(nuttx-icself ALL DEPENDS "${CMAKE_BINARY_DIR}/nuttx.icself")
  if(TARGET nuttx-elf)
    add_dependencies(nuttx-icself nuttx-elf)
  endif()
  if(TARGET nuttx_post)
    add_dependencies(nuttx_post nuttx-icself)
  endif()
  file(APPEND "${CMAKE_BINARY_DIR}/nuttx.manifest" "nuttx.icself\n")
endfunction()

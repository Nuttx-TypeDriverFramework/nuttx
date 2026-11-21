# The selected manifest is the sole source for module-mode board and SoC paths.
if(NOT IS_ABSOLUTE "${NUTTX_SELECTED_MODULES_FILE}" OR
   NOT EXISTS "${NUTTX_SELECTED_MODULES_FILE}")
  message(FATAL_ERROR "NUTTX_SELECTED_MODULES_FILE must name an existing absolute manifest")
endif()
include("${NUTTX_SELECTED_MODULES_FILE}")
if(NOT NUTTX_SELECTED_SDK_ABI STREQUAL "1" OR
   NOT NUTTX_SELECTED_SCHEMA_ABI STREQUAL "1" OR
   NOT NUTTX_SELECTED_COUNT GREATER 1)
  message(FATAL_ERROR "NuttxSDK selected manifest has unsupported ABI or no BOARD/SOC")
endif()
set(CMAKE_FIND_USE_PACKAGE_REGISTRY FALSE)
set(CMAKE_FIND_USE_SYSTEM_PACKAGE_REGISTRY FALSE)
set(_selected_packages "")
math(EXPR _pin_last "${NUTTX_SELECTED_COUNT}-1")
foreach(_i RANGE 0 ${_pin_last})
  set(_prefix "NUTTX_SELECTED_${_i}_")
  set(_package "${${_prefix}PACKAGE_NAME}")
  set(_config "${${_prefix}PACKAGE_CONFIG}")
  if(NOT _package MATCHES "^[A-Za-z][A-Za-z0-9_.-]*$" OR
     NOT IS_ABSOLUTE "${_config}" OR NOT EXISTS "${_config}")
    message(FATAL_ERROR "NuttxSDK selected package identity or Config is invalid: ${_package} ${_config}")
  endif()
  get_filename_component(_config_dir "${_config}" DIRECTORY)
  if(_package IN_LIST _selected_packages)
    if(NOT "${${_package}_DIR}" STREQUAL "${_config_dir}")
      message(FATAL_ERROR "NuttxSDK selected package ${_package} has conflicting Config directories")
    endif()
  else()
    list(APPEND _selected_packages "${_package}")
    set("${_package}_DIR" "${_config_dir}" CACHE PATH
        "Pinned NuttxSDK selected package" FORCE)
  endif()
endforeach()
if(NOT NUTTX_SDK_CONFIG_DIR OR NOT IS_DIRECTORY "${NUTTX_SDK_CONFIG_DIR}")
  message(FATAL_ERROR "NuttxSDK module mode requires the pinned NUTTX_SDK_CONFIG_DIR")
endif()
find_package(NuttxSDK 1 CONFIG REQUIRED PATHS "${NUTTX_SDK_CONFIG_DIR}"
             NO_DEFAULT_PATH)
if(NOT NuttxSDK_VERSION STREQUAL NUTTX_SELECTED_SDK_VERSION OR
   NOT NuttxSDK_ABI STREQUAL NUTTX_SELECTED_SDK_ABI OR
   NOT NuttxSDK_SCHEMA_ABI STREQUAL NUTTX_SELECTED_SCHEMA_ABI)
  message(FATAL_ERROR "NuttxSDK child version/ABI differs from selected manifest")
endif()
if(NOT NuttxSDK_CORE_SOURCE STREQUAL NUTTX_SELECTED_CORE_SOURCE OR
   NOT NuttxSDK_CORE_SOURCE STREQUAL NUTTX_DIR)
  message(FATAL_ERROR "NuttxSDK child source component differs from selected manifest")
endif()

set(_module_board_count 0)
set(_module_soc_count 0)
set(_module_kconfigs "")
set(NUTTX_MODULE_METADATA_FILES "")
math(EXPR _module_last "${NUTTX_SELECTED_COUNT}-1")
foreach(_i RANGE 0 ${_module_last})
  set(_prefix "NUTTX_SELECTED_${_i}_")
  set(_kind "${${_prefix}KIND}")
  foreach(_field PACKAGE_CONFIG METADATA SOURCE_DIR)
    set(_path "${${_prefix}${_field}}")
    if(NOT IS_ABSOLUTE "${_path}" OR NOT EXISTS "${_path}")
      message(FATAL_ERROR "NuttxSDK selected ${${_prefix}TARGET} ${_field} is missing: ${_path}")
    endif()
  endforeach()
  list(APPEND NUTTX_MODULE_METADATA_FILES "${${_prefix}METADATA}")
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
               "${${_prefix}METADATA}")
  if(_kind STREQUAL "BOARD")
    math(EXPR _module_board_count "${_module_board_count}+1")
    set(_module_board "${${_prefix}TARGET}")
    set(_module_board_config_root "${${_prefix}BOARD_CONFIG_ROOT}")
    set(_module_board_kconfig "${${_prefix}KCONFIG}")
    set(_module_board_toolchain "${${_prefix}TOOLCHAIN_FILE}")
    set(_module_board_deps "${${_prefix}DEPENDS}")
    set(NUTTX_MODULE_LINKER_DIR "${${_prefix}LINKER_DIR}")
    set(NUTTX_MODULE_LINKER_SCRIPT "${${_prefix}LINKER_SCRIPT}")
    set(NUTTX_MODULE_BOOT_OPS_REGISTER_HEADER
        "${${_prefix}BOOT_OPS_REGISTER_HEADER}")
    set(NUTTX_MODULE_BOOT_OPS_REGISTER_SYMBOL
        "${${_prefix}BOOT_OPS_REGISTER_SYMBOL}")
    set(NUTTX_MODULE_HEAP_ADMIT_HEADER "${${_prefix}HEAP_ADMIT_HEADER}")
    set(NUTTX_MODULE_HEAP_ADMIT_PRECHECK_SYMBOL
        "${${_prefix}HEAP_ADMIT_PRECHECK_SYMBOL}")
    set(NUTTX_MODULE_HEAP_ADMIT_APPLY_SYMBOL
        "${${_prefix}HEAP_ADMIT_APPLY_SYMBOL}")
    set(NUTTX_MODULE_HEAP_ADMIT_POSTCHECK_SYMBOL
        "${${_prefix}HEAP_ADMIT_POSTCHECK_SYMBOL}")
    set(NUTTX_MODULE_INTERNAL_USAGE_HEADER "${${_prefix}INTERNAL_USAGE_HEADER}")
    set(NUTTX_MODULE_INTERNAL_OCCUPIED_SYMBOL
        "${${_prefix}INTERNAL_OCCUPIED_SYMBOL}")
  elseif(_kind STREQUAL "SOC")
    math(EXPR _module_soc_count "${_module_soc_count}+1")
    set(_module_soc "${${_prefix}TARGET}")
    set(NUTTX_MODULE_SOC_SOURCE_ROOT "${${_prefix}SOC_SOURCE_ROOT}")
    set(NUTTX_MODULE_SOC_INCLUDE_ROOT "${${_prefix}SOC_INCLUDE_ROOT}")
    set(NUTTX_MODULE_ARCH_ID "${${_prefix}ARCH_ID}")
    set(NUTTX_MODULE_CHIP_ID "${${_prefix}CHIP_ID}")
    set(_module_soc_kconfig "${${_prefix}KCONFIG}")
    set(_module_soc_selection_kconfig "${${_prefix}SOC_SELECTION_KCONFIG}")
    set(_module_soc_alias_kconfig "${${_prefix}SOC_ALIAS_KCONFIG}")
    set(NUTTX_MODULE_SOC_SELECTION_SYMBOL "${${_prefix}SOC_SELECTION_SYMBOL}")
    set(NUTTX_MODULE_SILICON_SELECTION_SYMBOL
        "${${_prefix}SILICON_SELECTION_SYMBOL}")
  elseif(${_prefix}KCONFIG)
    list(APPEND _module_kconfigs "${${_prefix}KCONFIG}")
  endif()
endforeach()
if(NOT _module_board_count EQUAL 1 OR NOT _module_soc_count EQUAL 1 OR
   NOT _module_board STREQUAL NUTTX_SELECTED_BOARD OR
   NOT _module_board_deps STREQUAL _module_soc)
  message(FATAL_ERROR "NuttxSDK selected manifest must contain one BOARD depending on one SOC")
endif()
if(NOT NUTTX_MODULE_ARCH_ID MATCHES "^[A-Za-z0-9_-]+$" OR
   NOT NUTTX_MODULE_CHIP_ID MATCHES "^[A-Za-z0-9_-]+$")
  message(FATAL_ERROR "NuttxSDK selected ARCH_ID/CHIP_ID is invalid")
endif()
if(NOT NUTTX_MODULE_ARCH_ID STREQUAL "arm")
  message(FATAL_ERROR "NuttxSDK selected architecture has no registered four-slot module Kconfig projection: ${NUTTX_MODULE_ARCH_ID}")
endif()
set(_public_arch_kconfig "${NUTTX_DIR}/arch/${NUTTX_MODULE_ARCH_ID}/Kconfig")
if(NOT EXISTS "${_public_arch_kconfig}" OR
   NOT EXISTS "${NUTTX_DIR}/arch/${NUTTX_MODULE_ARCH_ID}/src/CMakeLists.txt")
  message(FATAL_ERROR "NuttxSDK selected architecture has no public Kconfig/CMake entry: ${NUTTX_MODULE_ARCH_ID}")
endif()
if(NUTTX_MODULE_SOC_SOURCE_ROOT STREQUAL
   "${NUTTX_DIR}/arch/${NUTTX_MODULE_ARCH_ID}/src/${NUTTX_MODULE_CHIP_ID}")
  message(FATAL_ERROR "NuttxSDK selected SOC_SOURCE_ROOT still points at the core chip implementation")
endif()
if(NUTTX_SELECTED_HARDWARE_FACTS)
  find_package(Python3 REQUIRED COMPONENTS Interpreter)
  get_filename_component(_board_dir "${_module_board_config_root}" DIRECTORY)
  get_filename_component(_board_id "${_board_dir}" NAME)
  set(_hardware_dir "${CMAKE_BINARY_DIR}/selected-kconfig/hardware")
  set(_projector "${NUTTX_DIR}/tools/ModuleSdk/hardware_facts_to_kconfig.py")
  execute_process(COMMAND "${Python3_EXECUTABLE}" "${_projector}"
    --facts "${NUTTX_SELECTED_HARDWARE_FACTS}" --out-dir "${_hardware_dir}"
    --chip-id "${NUTTX_MODULE_CHIP_ID}" --board-id "${_board_id}"
    COMMAND_ERROR_IS_FATAL ANY)
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    "${_projector}" "${NUTTX_SELECTED_HARDWARE_FACTS}")
  file(READ "${NUTTX_SELECTED_HARDWARE_FACTS}" _facts)
  string(JSON _part GET "${_facts}" part)
  string(TOUPPER "${NUTTX_MODULE_CHIP_ID}" _chip)
  set(NUTTX_MODULE_SOC_SELECTION_SYMBOL "ARCH_CHIP_${_chip}")
  set(NUTTX_MODULE_SILICON_SELECTION_SYMBOL "ARCH_CHIP_${_part}")
  set(_module_soc_selection_kconfig "${_hardware_dir}/selection.Kconfig")
  set(_module_soc_alias_kconfig "${_hardware_dir}/aliases.Kconfig")
  set(_module_soc_kconfig "${_hardware_dir}/options.Kconfig")
  set(_module_board_kconfig "${_hardware_dir}/board.Kconfig")
  get_filename_component(_tree_output "${NUTTX_SELECTED_HARDWARE_FACTS}" DIRECTORY)
  configure_file("${_tree_output}/generated/typed/ics_h723_uart_selected.h"
                 "${CMAKE_BINARY_DIR}/include/generated/typed/ics_h723_uart_selected.h" COPYONLY)
endif()
foreach(_path _module_board_config_root _module_board_kconfig
              _module_board_toolchain NUTTX_MODULE_LINKER_DIR
              NUTTX_MODULE_LINKER_SCRIPT
              NUTTX_MODULE_BOOT_OPS_REGISTER_HEADER
              NUTTX_MODULE_SOC_SOURCE_ROOT NUTTX_MODULE_SOC_INCLUDE_ROOT
              _module_soc_kconfig _module_soc_selection_kconfig
              _module_soc_alias_kconfig)
  if(NOT IS_ABSOLUTE "${${_path}}" OR NOT EXISTS "${${_path}}")
    message(FATAL_ERROR "NuttxSDK selected ${_path} missing: ${${_path}}")
  endif()
endforeach()
foreach(_path NUTTX_MODULE_HEAP_ADMIT_HEADER NUTTX_MODULE_INTERNAL_USAGE_HEADER)
  if(NOT "${${_path}}" STREQUAL "" AND
     (NOT IS_ABSOLUTE "${${_path}}" OR NOT EXISTS "${${_path}}"))
    message(FATAL_ERROR "NuttxSDK selected ${_path} missing: ${${_path}}")
  endif()
endforeach()
if(IS_DIRECTORY "${NUTTX_MODULE_LINKER_SCRIPT}")
  message(FATAL_ERROR "NuttxSDK selected linker script is a directory: ${NUTTX_MODULE_LINKER_SCRIPT}")
endif()
foreach(_symbol NUTTX_MODULE_BOOT_OPS_REGISTER_SYMBOL
                NUTTX_MODULE_HEAP_ADMIT_PRECHECK_SYMBOL
                NUTTX_MODULE_HEAP_ADMIT_APPLY_SYMBOL
                NUTTX_MODULE_HEAP_ADMIT_POSTCHECK_SYMBOL
                NUTTX_MODULE_INTERNAL_OCCUPIED_SYMBOL)
  if(NOT "${${_symbol}}" STREQUAL "" AND
     NOT "${${_symbol}}" MATCHES "^[A-Za-z_][A-Za-z0-9_]*$")
    message(FATAL_ERROR "NuttxSDK selected Board ${_symbol} is invalid")
  endif()
endforeach()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
             "${NUTTX_MODULE_LINKER_SCRIPT}")
get_filename_component(NUTTX_MODULE_BOARD_DIR "${_module_board_config_root}" DIRECTORY)
set(NUTTX_MODULE_CONFIG_DIR "${_module_board_config_root}/${NUTTX_SELECTED_CONFIG}")
set(NUTTX_MODULE_DEFCONFIG "${NUTTX_MODULE_CONFIG_DIR}/defconfig")
if(NOT EXISTS "${NUTTX_MODULE_DEFCONFIG}")
  message(FATAL_ERROR "NuttxSDK selected board config missing: ${NUTTX_MODULE_DEFCONFIG}")
endif()
if(DEFINED BOARD_CONFIG AND NOT BOARD_CONFIG STREQUAL NUTTX_MODULE_CONFIG_DIR)
  message(FATAL_ERROR "BOARD_CONFIG disagrees with selected board manifest")
endif()
set(BOARD_CONFIG "${NUTTX_MODULE_CONFIG_DIR}")
set(NUTTX_MODULE_TOOLCHAIN_FILE "${_module_board_toolchain}")

if(NOT NUTTX_MODULE_SOC_SELECTION_SYMBOL MATCHES "^[A-Za-z_][A-Za-z0-9_]*$" OR
   NUTTX_MODULE_SOC_SELECTION_SYMBOL MATCHES "^CONFIG_")
  message(FATAL_ERROR "NuttxSDK selected SOC_SELECTION_SYMBOL is invalid")
endif()
if(NOT NUTTX_MODULE_SILICON_SELECTION_SYMBOL MATCHES "^[A-Za-z_][A-Za-z0-9_]*$" OR
   NUTTX_MODULE_SILICON_SELECTION_SYMBOL MATCHES "^CONFIG_")
  message(FATAL_ERROR "NuttxSDK selected SILICON_SELECTION_SYMBOL is invalid")
endif()
file(READ "${_module_soc_selection_kconfig}" _selection_kconfig)
file(READ "${_module_soc_alias_kconfig}" _alias_kconfig)
file(READ "${_module_soc_kconfig}" _options_kconfig)
string(REPLACE "\r\n" "\n" _selection_kconfig "${_selection_kconfig}")
string(REPLACE "\r\n" "\n" _alias_kconfig "${_alias_kconfig}")
string(REPLACE "\r\n" "\n" _options_kconfig "${_options_kconfig}")
string(REGEX MATCHALL "(^|\n)[ \t]*(menu)?config[ \t]+[A-Za-z_][A-Za-z0-9_]*"
       _selection_definitions "${_selection_kconfig}")
list(LENGTH _selection_definitions _selection_count)
if(NOT _selection_count EQUAL 1)
  message(FATAL_ERROR "NuttxSDK SOC selection file must define exactly one choice symbol")
endif()
list(GET _selection_definitions 0 _selection_definition)
string(REGEX MATCH "(menu)?config[ \t]+([A-Za-z_][A-Za-z0-9_]*)"
       _selection_match "${_selection_definition}")
if(NOT CMAKE_MATCH_2 STREQUAL NUTTX_MODULE_SOC_SELECTION_SYMBOL OR
   _selection_kconfig MATCHES "(^|\n)[ \t]*(choice|endchoice|source)[ \t\n]")
  message(FATAL_ERROR "NuttxSDK SOC selection file must contain only its declared choice member")
endif()
foreach(_content IN ITEMS "${_alias_kconfig}" "${_options_kconfig}")
  if(_content MATCHES "(^|\n)[ \t]*(menu)?config[ \t]+${NUTTX_MODULE_SOC_SELECTION_SYMBOL}([ \t\n]|$)")
    message(FATAL_ERROR "NuttxSDK alias/options file redefines the SOC selection symbol")
  endif()
endforeach()

function(_nuttx_module_replace_slot out out_old content slot replacement)
  set(_begin "# NUTTX_MODULE_SOC_${slot}_BEGIN")
  set(_end "# NUTTX_MODULE_SOC_${slot}_END")
  string(REGEX MATCHALL "${_begin}" _begins "${content}")
  string(REGEX MATCHALL "${_end}" _ends "${content}")
  list(LENGTH _begins _begin_count)
  list(LENGTH _ends _end_count)
  if(NOT _begin_count EQUAL 1 OR NOT _end_count EQUAL 1)
    message(FATAL_ERROR "NuttxSDK ARM Kconfig ${slot} slot must occur exactly once")
  endif()
  string(FIND "${content}" "${_begin}" _begin_at)
  string(FIND "${content}" "${_end}" _end_at)
  string(LENGTH "${_begin}" _begin_length)
  math(EXPR _old_start "${_begin_at}+${_begin_length}")
  math(EXPR _old_length "${_end_at}-${_old_start}")
  if(_old_length LESS 0)
    message(FATAL_ERROR "NuttxSDK ARM Kconfig ${slot} slot is reversed")
  endif()
  string(SUBSTRING "${content}" 0 ${_begin_at} _before)
  string(SUBSTRING "${content}" ${_old_start} ${_old_length} _old)
  string(SUBSTRING "${content}" ${_end_at} -1 _after)
  set(${out_old} "${_old}" PARENT_SCOPE)
  set(${out} "${_before}${_begin}\n${replacement}\n${_after}" PARENT_SCOPE)
endfunction()

# Kconfiglib accepts an explicit root; generated source maps leave the legacy
# source Kconfig files untouched for Make and ordinary CMake builds.
set(_module_kconfig_dir "${CMAKE_BINARY_DIR}/selected-kconfig")
file(MAKE_DIRECTORY "${_module_kconfig_dir}")
file(READ "${_public_arch_kconfig}" _selected_arch_kconfig)
string(REPLACE "\r\n" "\n" _selected_arch_kconfig "${_selected_arch_kconfig}")
set(_slot_previous -1)
foreach(_slot SELECTION ALIASES CHIP_DEFAULTS OPTIONS)
  string(FIND "${_selected_arch_kconfig}"
         "# NUTTX_MODULE_SOC_${_slot}_BEGIN" _slot_begin)
  string(FIND "${_selected_arch_kconfig}"
         "# NUTTX_MODULE_SOC_${_slot}_END" _slot_end)
  if(_slot_begin LESS _slot_previous OR _slot_end LESS _slot_begin)
    message(FATAL_ERROR "NuttxSDK ARM Kconfig module slots are missing or out of order")
  endif()
  set(_slot_previous ${_slot_end})
endforeach()
string(FIND "${_selected_arch_kconfig}" "prompt \"ARM MCU selection\"" _choice_prompt)
string(FIND "${_selected_arch_kconfig}" "endchoice # ARM MCU selection" _choice_end)
string(REGEX MATCH "(^|\n)config ARCH_CHIP[ \t]*\n[ \t]*string"
       _chip_header "${_selected_arch_kconfig}")
string(FIND "${_selected_arch_kconfig}" "${_chip_header}" _chip_config)
string(FIND "${_selected_arch_kconfig}" "config ARM_THUMB" _after_chip)
string(FIND "${_selected_arch_kconfig}" "source \"arch/arm/src/arm/Kconfig\"" _cpu_last_source)
string(FIND "${_selected_arch_kconfig}" "endif # ARCH_ARM" _arm_end)
if(_choice_prompt LESS 0 OR _choice_end LESS 0 OR
   NOT _chip_header OR
   _chip_config LESS 0 OR _after_chip LESS 0 OR
   _cpu_last_source LESS 0 OR _arm_end LESS 0)
  message(FATAL_ERROR "NuttxSDK ARM public Kconfig structure no longer matches its four slots")
endif()
string(FIND "${_selected_arch_kconfig}" "# NUTTX_MODULE_SOC_SELECTION_BEGIN" _choice_slot)
string(FIND "${_selected_arch_kconfig}" "# NUTTX_MODULE_SOC_ALIASES_BEGIN" _alias_slot)
string(FIND "${_selected_arch_kconfig}" "# NUTTX_MODULE_SOC_CHIP_DEFAULTS_BEGIN" _default_slot)
string(FIND "${_selected_arch_kconfig}" "# NUTTX_MODULE_SOC_OPTIONS_BEGIN" _options_slot)
if(NOT (_choice_prompt LESS _choice_slot AND _choice_slot LESS _choice_end AND
        _choice_end LESS _alias_slot AND _alias_slot LESS _chip_config AND
        _chip_config LESS _default_slot AND _default_slot LESS _after_chip AND
        _cpu_last_source LESS _options_slot AND _options_slot LESS _arm_end))
  message(FATAL_ERROR "NuttxSDK ARM module slots are outside their required grammar positions")
endif()

string(REPLACE "\\" "\\\\" _chip_kconfig_string "${NUTTX_MODULE_CHIP_ID}")
string(REPLACE "\"" "\\\"" _chip_kconfig_string "${_chip_kconfig_string}")
_nuttx_module_replace_slot(_selected_arch_kconfig _old_choice
  "${_selected_arch_kconfig}" SELECTION
  "source \"${_module_soc_selection_kconfig}\"")
_nuttx_module_replace_slot(_selected_arch_kconfig _old_aliases
  "${_selected_arch_kconfig}" ALIASES
  "source \"${_module_soc_alias_kconfig}\"")
_nuttx_module_replace_slot(_selected_arch_kconfig _old_defaults
  "${_selected_arch_kconfig}" CHIP_DEFAULTS
  "\tdefault \"${_chip_kconfig_string}\" if ${NUTTX_MODULE_SOC_SELECTION_SYMBOL}")
_nuttx_module_replace_slot(_selected_arch_kconfig _old_options
  "${_selected_arch_kconfig}" OPTIONS
  "source \"${_module_soc_kconfig}\"")

string(REGEX MATCHALL "(^|\n)[ \t]*config[ \t]+[A-Za-z_][A-Za-z0-9_]*"
       _old_choice_definitions "${_old_choice}")
set(NUTTX_MODULE_OLD_CHOICE_SYMBOLS "")
foreach(_definition IN LISTS _old_choice_definitions)
  string(REGEX MATCH "config[ \t]+([A-Za-z_][A-Za-z0-9_]*)" _match "${_definition}")
  if(NOT CMAKE_MATCH_1 STREQUAL NUTTX_MODULE_SOC_SELECTION_SYMBOL)
    list(APPEND NUTTX_MODULE_OLD_CHOICE_SYMBOLS "${CMAKE_MATCH_1}")
  endif()
endforeach()
string(REGEX MATCHALL "(^|\n)[ \t]*select[ \t]+[A-Za-z_][A-Za-z0-9_]*"
       _selection_selects "${_selection_kconfig}")
foreach(_selection_select IN LISTS _selection_selects)
  string(REGEX MATCH "select[ \t]+([A-Za-z_][A-Za-z0-9_]*)"
         _select_match "${_selection_select}")
  if(CMAKE_MATCH_1 IN_LIST NUTTX_MODULE_OLD_CHOICE_SYMBOLS)
    message(FATAL_ERROR "NuttxSDK SOC selection file selects a second ARM MCU choice member: ${CMAKE_MATCH_1}")
  endif()
endforeach()

string(FIND "${_selected_arch_kconfig}" "# NUTTX_MODULE_SOC_OPTIONS_BEGIN"
       _projected_options_begin)
string(FIND "${_selected_arch_kconfig}" "# NUTTX_MODULE_SOC_OPTIONS_END"
       _projected_options_end)
set(_cpu_source_statement "source \"arch/arm/src/arm/Kconfig\"")
string(LENGTH "${_cpu_source_statement}" _cpu_source_length)
string(FIND "${_selected_arch_kconfig}" "${_cpu_source_statement}"
       _projected_cpu_source)
math(EXPR _before_options_start "${_projected_cpu_source}+${_cpu_source_length}")
math(EXPR _before_options_length "${_projected_options_begin}-${_before_options_start}")
string(SUBSTRING "${_selected_arch_kconfig}" ${_before_options_start}
       ${_before_options_length} _before_options)
string(FIND "${_selected_arch_kconfig}" "endif # ARCH_ARM"
       _projected_arm_end)
math(EXPR _after_options_length "${_projected_arm_end}-${_projected_options_end}")
string(SUBSTRING "${_selected_arch_kconfig}" ${_projected_options_end}
       ${_after_options_length} _after_options)
if(_before_options MATCHES "source[ \t]+\"arch/arm/src/[^\"]+/Kconfig\"" OR
   _after_options MATCHES "source[ \t]+\"arch/arm/src/[^\"]+/Kconfig\"")
  message(FATAL_ERROR "NuttxSDK ARM projection retains a vendor source outside the options slot")
endif()

string(FIND "${_selected_arch_kconfig}" "config ARCH_CHIP\n" _projected_chip_start)
string(FIND "${_selected_arch_kconfig}" "config ARM_THUMB" _projected_chip_end)
math(EXPR _chip_length "${_projected_chip_end}-${_projected_chip_start}")
string(SUBSTRING "${_selected_arch_kconfig}" ${_projected_chip_start}
       ${_chip_length} _projected_chip_body)
string(REGEX MATCHALL "(^|\n)[ \t]*default[ \t]+" _chip_defaults
       "${_projected_chip_body}")
list(LENGTH _chip_defaults _chip_default_count)
if(NOT _chip_default_count EQUAL 1)
  message(FATAL_ERROR "NuttxSDK ARCH_CHIP must have exactly the selected SoC default")
endif()

if(_selected_arch_kconfig MATCHES "(^|\n)[ \t]*config[ \t]+ARCH_CHIP_[A-Za-z0-9_]+")
  message(FATAL_ERROR "NuttxSDK ARM projection retains a vendor selector outside its module slots")
endif()
foreach(_path _module_soc_selection_kconfig _module_soc_alias_kconfig
              _module_soc_kconfig)
  set(_source_statement "source \"${${_path}}\"")
  string(FIND "${_selected_arch_kconfig}" "${_source_statement}" _first_source)
  if(_first_source LESS 0)
    message(FATAL_ERROR "NuttxSDK selected Kconfig source is absent: ${${_path}}")
  endif()
  string(LENGTH "${_source_statement}" _source_length)
  math(EXPR _after_first "${_first_source}+${_source_length}")
  string(SUBSTRING "${_selected_arch_kconfig}" ${_after_first} -1 _source_tail)
  string(FIND "${_source_tail}" "${_source_statement}" _second_source)
  if(NOT _second_source EQUAL -1)
    message(FATAL_ERROR "NuttxSDK selected Kconfig source occurs more than once: ${${_path}}")
  endif()
endforeach()
set(_generated_arch_kconfig "${_module_kconfig_dir}/selected-arch.Kconfig")
file(WRITE "${_generated_arch_kconfig}" "${_selected_arch_kconfig}")

file(READ "${NUTTX_DIR}/arch/Kconfig" _arch_kconfig)
set(_old_arch_source "source \"arch/${NUTTX_MODULE_ARCH_ID}/Kconfig\"")
string(FIND "${_arch_kconfig}" "${_old_arch_source}" _old_arm_index)
if(_old_arm_index EQUAL -1)
  message(FATAL_ERROR "NuttxSDK cannot locate public architecture Kconfig source: ${_old_arch_source}")
endif()
string(REPLACE "${_old_arch_source}"
       "source \"${_generated_arch_kconfig}\""
       _arch_kconfig "${_arch_kconfig}")
file(WRITE "${_module_kconfig_dir}/arch.Kconfig" "${_arch_kconfig}")

file(READ "${NUTTX_DIR}/Kconfig" _root_kconfig)
string(FIND "${_root_kconfig}" "source \"arch/Kconfig\"" _old_arch_index)
if(_old_arch_index EQUAL -1)
  message(FATAL_ERROR "NuttxSDK cannot locate the root Kconfig source mapping")
endif()
string(REPLACE "source \"arch/Kconfig\""
       "source \"${_module_kconfig_dir}/arch.Kconfig\""
       _root_kconfig "${_root_kconfig}")
set(NUTTX_MODULE_KCONFIG_ROOT "${_module_kconfig_dir}/Kconfig")
file(WRITE "${NUTTX_MODULE_KCONFIG_ROOT}" "${_root_kconfig}")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
  "${NUTTX_DIR}/Kconfig" "${NUTTX_DIR}/arch/Kconfig"
  "${_public_arch_kconfig}" "${_module_soc_kconfig}"
  "${_module_soc_selection_kconfig}" "${_module_soc_alias_kconfig}")

set(NUTTX_MODULE_DRIVERS_KCONFIG "${CMAKE_BINARY_DIR}/nuttx-selected-drivers.Kconfig")
file(WRITE "${NUTTX_MODULE_DRIVERS_KCONFIG}" "")
foreach(_kconfig IN LISTS _module_kconfigs)
  if(NOT IS_ABSOLUTE "${_kconfig}" OR NOT EXISTS "${_kconfig}")
    message(FATAL_ERROR "NuttxSDK selected driver Kconfig missing: ${_kconfig}")
  endif()
  file(APPEND "${NUTTX_MODULE_DRIVERS_KCONFIG}" "source \"${_kconfig}\"\n")
endforeach()

cmake_minimum_required(VERSION 3.20)
project(typed_host_tests LANGUAGES C)

enable_testing()

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

get_filename_component(NUTTX_DIR "${CMAKE_CURRENT_LIST_DIR}/../../.." REALPATH)
get_filename_component(REPO_ROOT "${NUTTX_DIR}/.." REALPATH)

option(TYPED_HOST_ENABLE_ASAN "Enable AddressSanitizer for Host C tests" OFF)
option(TYPED_HOST_ENABLE_FUZZER "Enable libFuzzer targets (with ASan)" OFF)

add_library(typed_host_base INTERFACE)
target_compile_options(typed_host_base INTERFACE
  -Wall
  -Wextra
  -Werror
  -idirafter "${NUTTX_DIR}/include"
)
target_include_directories(typed_host_base INTERFACE
  "${CMAKE_CURRENT_SOURCE_DIR}/host_include"
  "${NUTTX_DIR}"
)

set(TYPED_ASAN_RUNTIME_DIR "")
if(TYPED_HOST_ENABLE_ASAN OR TYPED_HOST_ENABLE_FUZZER)
  target_compile_options(typed_host_base INTERFACE -fsanitize=address)
  target_link_options(typed_host_base INTERFACE -fsanitize=address)
  if(WIN32)
    execute_process(
      COMMAND "${CMAKE_C_COMPILER}" -print-runtime-dir
      OUTPUT_VARIABLE _clang_rt_dir
      OUTPUT_STRIP_TRAILING_WHITESPACE
      ERROR_QUIET
    )
    foreach(_cand_dir IN ITEMS "${_clang_rt_dir}" "${_clang_rt_dir}/../windows")
      if(EXISTS "${_cand_dir}/clang_rt.asan_dynamic-x86_64.dll")
        get_filename_component(TYPED_ASAN_RUNTIME_DIR "${_cand_dir}" REALPATH)
        file(COPY_FILE
          "${TYPED_ASAN_RUNTIME_DIR}/clang_rt.asan_dynamic-x86_64.dll"
          "${CMAKE_CURRENT_BINARY_DIR}/clang_rt.asan_dynamic-x86_64.dll"
          ONLY_IF_DIFFERENT
        )
        file(TO_NATIVE_PATH "${TYPED_ASAN_RUNTIME_DIR}" TYPED_ASAN_RUNTIME_DIR)
        break()
      endif()
    endforeach()
  endif()
endif()

add_library(typed_host_runtime STATIC
  host_runtime.c
)
target_link_libraries(typed_host_runtime PUBLIC typed_host_base)

add_library(typed_host_time_stub STATIC
  host_time_stub.c
)
target_link_libraries(typed_host_time_stub PUBLIC typed_host_runtime)

add_library(typed_firmware_core STATIC
  "${NUTTX_DIR}/drivers/typed/core/core.c"
  "${NUTTX_DIR}/drivers/typed/platform/dtb_decode.c"
  "${NUTTX_DIR}/drivers/typed/platform/boot.c"
  "${NUTTX_DIR}/drivers/typed/platform/dma.c"
  "${NUTTX_DIR}/drivers/typed/uart/uart.c"
  "${NUTTX_DIR}/drivers/typed/gpio/gpio.c"
  "${NUTTX_DIR}/drivers/typed/pwm/pwm.c"
  "${NUTTX_DIR}/drivers/typed/adc/adc.c"
  "${NUTTX_DIR}/drivers/typed/adc/adc_stream.c"
  "${NUTTX_DIR}/drivers/typed/spi/spi.c"
  "${NUTTX_DIR}/drivers/typed/i2c/i2c.c"
  "${NUTTX_DIR}/drivers/typed/can/can.c"
  "${NUTTX_DIR}/drivers/typed/mtd/mtd.c"
  "${NUTTX_DIR}/drivers/typed/block/block.c"
  "${NUTTX_DIR}/drivers/typed/block/block_vfs.c"
  "${NUTTX_DIR}/drivers/typed/block/block_automount.c"
  "${NUTTX_DIR}/drivers/typed/sdmmc/sdmmc_core.c"
  "${NUTTX_DIR}/drivers/typed/sdmmc/sdmmc_sd.c"
  "${NUTTX_DIR}/drivers/typed/sdmmc/sdmmc_mmc.c"
  "${NUTTX_DIR}/drivers/typed/usb/usb_dev.c"
  "${NUTTX_DIR}/drivers/typed/usb/usb_ep0.c"
  "${NUTTX_DIR}/drivers/typed/usb/usb_serial.c"
  "${NUTTX_DIR}/drivers/typed/usb/usb_bulk.c"
  "${NUTTX_DIR}/drivers/typed/usb/usb_msc.c"
  "${NUTTX_DIR}/drivers/typed/usb/usb_net.c"
  "${NUTTX_DIR}/drivers/typed/net/netdev_bridge.c"
  "${NUTTX_DIR}/drivers/typed/net/eth.c"
  "${NUTTX_DIR}/drivers/typed/display/display.c"
)
target_compile_definitions(typed_firmware_core PUBLIC OS_NETDEV_BRIDGE_HOST_TEST=1)
target_link_libraries(typed_firmware_core PUBLIC typed_host_base)
if(TYPED_HOST_ENABLE_FUZZER)
  target_compile_options(typed_firmware_core PRIVATE -fsanitize=fuzzer-no-link)
endif()

function(typed_add_host_test)
  cmake_parse_arguments(ARG "NO_TIME_STUB" "NAME" "SOURCES;LIBS" ${ARGN})
  if(NOT ARG_NAME)
    message(FATAL_ERROR "typed_add_host_test requires NAME")
  endif()
  if(NOT ARG_SOURCES)
    message(FATAL_ERROR "typed_add_host_test requires SOURCES")
  endif()

  add_executable(${ARG_NAME} ${ARG_SOURCES})
  target_link_libraries(${ARG_NAME} PRIVATE typed_host_base typed_host_runtime)
  if(NOT ARG_NO_TIME_STUB)
    target_link_libraries(${ARG_NAME} PRIVATE typed_host_time_stub)
  endif()
  if(ARG_LIBS)
    target_link_libraries(${ARG_NAME} PRIVATE ${ARG_LIBS})
  endif()

  add_test(NAME ${ARG_NAME} COMMAND ${ARG_NAME})
  if(TYPED_ASAN_RUNTIME_DIR)
    set_tests_properties(${ARG_NAME} PROPERTIES
      ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:${TYPED_ASAN_RUNTIME_DIR}"
    )
  endif()
endfunction()

function(typed_add_host_fuzzer)
  cmake_parse_arguments(ARG "NO_TIME_STUB" "NAME" "SOURCES;LIBS" ${ARGN})
  if(NOT TYPED_HOST_ENABLE_FUZZER)
    return()
  endif()
  if(NOT ARG_NAME)
    message(FATAL_ERROR "typed_add_host_fuzzer requires NAME")
  endif()
  if(NOT ARG_SOURCES)
    message(FATAL_ERROR "typed_add_host_fuzzer requires SOURCES")
  endif()

  add_executable(${ARG_NAME} ${ARG_SOURCES})
  target_compile_options(${ARG_NAME} PRIVATE -fsanitize=fuzzer,address)
  target_link_options(${ARG_NAME} PRIVATE -fsanitize=fuzzer,address)
  target_link_libraries(${ARG_NAME} PRIVATE typed_host_base typed_host_runtime)
  if(NOT ARG_NO_TIME_STUB)
    target_link_libraries(${ARG_NAME} PRIVATE typed_host_time_stub)
  endif()
  if(ARG_LIBS)
    target_link_libraries(${ARG_NAME} PRIVATE ${ARG_LIBS})
  endif()
endfunction()

typed_add_host_test(
  NAME typed_smoke
  SOURCES test_smoke.c
)

typed_add_host_test(
  NAME typed_host_runtime_test
  SOURCES test_host_runtime.c
  NO_TIME_STUB
)

typed_add_host_test(
  NAME typed_dtb_roundtrip
  SOURCES test_dtb_roundtrip.c
  NO_TIME_STUB
)

typed_add_host_test(
  NAME typed_dtb_robustness
  SOURCES test_dtb_robustness.c
  LIBS typed_firmware_core
)

typed_add_host_test(
  NAME typed_dma_canary
  SOURCES test_dma_canary.c
  LIBS typed_firmware_core
)

typed_add_host_test(
  NAME typed_uart_family
  SOURCES test_uart_family.c
  LIBS typed_firmware_core
)

typed_add_host_test(
  NAME typed_gpio_family
  SOURCES test_gpio_family.c
  LIBS typed_firmware_core
)

typed_add_host_test(
  NAME typed_pwm_family
  SOURCES test_pwm_family.c
  LIBS typed_firmware_core
)

typed_add_host_test(
  NAME typed_adc_family
  SOURCES test_adc_family.c
  LIBS typed_firmware_core
)

typed_add_host_test(
  NAME typed_spi_family
  SOURCES
    test_spi_family.c
    "${REPO_ROOT}/modules/Winbond/devices/w25qxx/native/w25qxx.c"
  LIBS typed_firmware_core
)
target_include_directories(typed_spi_family PRIVATE
  "${REPO_ROOT}/modules/Winbond/devices/w25qxx/native/include"
)

typed_add_host_test(
  NAME typed_mtd_xip
  SOURCES test_mtd_xip.c
  LIBS typed_firmware_core
)

typed_add_host_test(
  NAME typed_i2c_family
  SOURCES test_i2c_family.c
  LIBS typed_firmware_core
)

typed_add_host_test(
  NAME typed_can_family
  SOURCES test_can_family.c
  LIBS typed_firmware_core
)

typed_add_host_test(
  NAME typed_block_family
  SOURCES test_block_family.c
  LIBS typed_firmware_core
)

typed_add_host_test(
  NAME typed_sdmmc_family
  SOURCES test_sdmmc_family.c
  LIBS typed_firmware_core
)

typed_add_host_test(
  NAME test_usb_dev_core
  SOURCES test_usb_dev_core.c
  LIBS typed_firmware_core
)

typed_add_host_test(
  NAME test_usb_serial_bulk
  SOURCES test_usb_serial_bulk.c
  LIBS typed_firmware_core
)

typed_add_host_test(
  NAME test_usb_msc
  SOURCES test_usb_msc.c
  LIBS typed_firmware_core
)

typed_add_host_test(
  NAME test_usb_net_ncm
  SOURCES test_usb_net_ncm.c
  LIBS typed_firmware_core
)

typed_add_host_test(
  NAME test_eth_family
  SOURCES test_eth_family.c
  LIBS typed_firmware_core
)

typed_add_host_test(
  NAME typed_display_family
  SOURCES test_display_family.c
  LIBS typed_firmware_core
)

typed_add_host_test(
  NAME typed_block_automount
  SOURCES
    test_block_automount.c
    "${NUTTX_DIR}/drivers/typed/core/core.c"
    "${NUTTX_DIR}/drivers/typed/platform/dtb_decode.c"
    "${NUTTX_DIR}/drivers/typed/platform/boot.c"
    "${NUTTX_DIR}/drivers/typed/platform/dma.c"
    "${NUTTX_DIR}/drivers/typed/uart/uart.c"
    "${NUTTX_DIR}/drivers/typed/gpio/gpio.c"
    "${NUTTX_DIR}/drivers/typed/pwm/pwm.c"
  "${NUTTX_DIR}/drivers/typed/adc/adc.c"
  "${NUTTX_DIR}/drivers/typed/adc/adc_stream.c"
    "${NUTTX_DIR}/drivers/typed/spi/spi.c"
  "${NUTTX_DIR}/drivers/typed/i2c/i2c.c"
    "${NUTTX_DIR}/drivers/typed/can/can.c"
    "${NUTTX_DIR}/drivers/typed/mtd/mtd.c"
    "${NUTTX_DIR}/drivers/typed/block/block.c"
    "${NUTTX_DIR}/drivers/typed/block/block_vfs.c"
    "${NUTTX_DIR}/drivers/typed/block/block_automount.c"
    "${NUTTX_DIR}/drivers/typed/sdmmc/sdmmc_core.c"
    "${NUTTX_DIR}/drivers/typed/sdmmc/sdmmc_sd.c"
    "${NUTTX_DIR}/drivers/typed/sdmmc/sdmmc_mmc.c"
    "${NUTTX_DIR}/drivers/typed/usb/usb_dev.c"
    "${NUTTX_DIR}/drivers/typed/usb/usb_ep0.c"
    "${NUTTX_DIR}/drivers/typed/usb/usb_serial.c"
    "${NUTTX_DIR}/drivers/typed/usb/usb_bulk.c"
    "${NUTTX_DIR}/drivers/typed/usb/usb_msc.c"
    "${NUTTX_DIR}/drivers/typed/usb/usb_net.c"
    "${NUTTX_DIR}/drivers/typed/net/netdev_bridge.c"
    "${NUTTX_DIR}/drivers/typed/net/eth.c"
    "${NUTTX_DIR}/drivers/typed/display/display.c"
)
target_compile_definitions(typed_block_automount PRIVATE
  CONFIG_OS_BLOCK_AUTOMOUNT=1
  OS_BLOCK_AUTOMOUNT_HOST_TEST=1
  OS_NETDEV_BRIDGE_HOST_TEST=1
)

typed_add_host_fuzzer(
  NAME fuzz_dtb_boot
  SOURCES fuzz_dtb_boot.c
  LIBS typed_firmware_core
)

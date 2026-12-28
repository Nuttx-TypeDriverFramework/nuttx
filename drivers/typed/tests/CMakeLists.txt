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

set(CONFIG_OS_ADC ON)
set(CONFIG_OS_ADC_STREAM ON)
set(CONFIG_OS_BLOCK ON)
set(CONFIG_OS_CAN ON)
set(CONFIG_OS_CRC ON)
set(CONFIG_OS_DAC ON)
set(CONFIG_OS_DISPLAY ON)
set(CONFIG_OS_ETH ON)
set(CONFIG_OS_GFX2D ON)
set(CONFIG_OS_GPIO ON)
set(CONFIG_OS_I2C ON)
set(CONFIG_OS_INPUT ON)
set(CONFIG_OS_JPEG ON)
set(CONFIG_OS_MTD ON)
set(CONFIG_OS_PWM ON)
set(CONFIG_OS_RNG ON)
set(CONFIG_OS_RTC ON)
set(CONFIG_OS_SDMMC ON)
set(CONFIG_OS_SPI ON)
set(CONFIG_OS_TIMER ON)
set(CONFIG_OS_UART ON)
set(CONFIG_OS_USB_DEV ON)
set(CONFIG_OS_USB_SERIAL ON)
set(CONFIG_OS_USB_BULK ON)
set(CONFIG_OS_USB_MSC ON)
set(CONFIG_OS_USB_NET ON)
set(CONFIG_OS_WDT ON)

set(TYPED_NEED_SURFACE OFF)
set(TYPED_NEED_MULTI_SESSION OFF)
set(TYPED_NEED_SHARED_BUS OFF)

set(TYPED_FAMILY_SRCS
  "${NUTTX_DIR}/drivers/typed/core/core.c"
  "${NUTTX_DIR}/drivers/typed/core/fifo_gate.c"
  "${NUTTX_DIR}/drivers/typed/core/listener_watcher.c"
  "${NUTTX_DIR}/drivers/typed/core/waitset.c"
  "${NUTTX_DIR}/drivers/typed/platform/dtb_decode.c"
  "${NUTTX_DIR}/drivers/typed/platform/boot.c"
  "${NUTTX_DIR}/drivers/typed/platform/resolve_checked.c"
  "${NUTTX_DIR}/drivers/typed/arch/none/chainload.c"
  "${NUTTX_DIR}/drivers/typed/platform/dma_topology.c"
  "${NUTTX_DIR}/drivers/typed/platform/dma_heap.c"
  "${NUTTX_DIR}/drivers/typed/platform/dma_map.c"
)
file(GLOB _typed_family_manifests CONFIGURE_DEPENDS "${NUTTX_DIR}/drivers/typed/*/family.cmake")
list(SORT _typed_family_manifests)
foreach(_fam_cmake IN LISTS _typed_family_manifests)
  include("${_fam_cmake}")
endforeach()

if(TYPED_NEED_SURFACE)
  list(APPEND TYPED_FAMILY_SRCS "${NUTTX_DIR}/drivers/typed/platform/surface.c")
endif()
if(TYPED_NEED_MULTI_SESSION)
  list(APPEND TYPED_FAMILY_SRCS "${NUTTX_DIR}/drivers/typed/core/multi_session.c")
endif()
if(TYPED_NEED_SHARED_BUS)
  list(APPEND TYPED_FAMILY_SRCS "${NUTTX_DIR}/drivers/typed/core/shared_bus.c")
endif()

list(REMOVE_ITEM TYPED_FAMILY_SRCS "${NUTTX_DIR}/drivers/typed/net/netdev_bridge.c")
list(APPEND TYPED_FAMILY_SRCS "${CMAKE_CURRENT_LIST_DIR}/host_netdev_bridge.c")
list(APPEND TYPED_FAMILY_SRCS "${CMAKE_CURRENT_LIST_DIR}/host_dma_backend.c")
list(APPEND TYPED_FAMILY_SRCS "${CMAKE_CURRENT_LIST_DIR}/host_wqueue.c")

add_library(typed_firmware_core STATIC ${TYPED_FAMILY_SRCS})
target_link_libraries(typed_firmware_core PUBLIC typed_host_base)
target_include_directories(typed_firmware_core PRIVATE
  "${CMAKE_CURRENT_SOURCE_DIR}/wqueue_host_include"
)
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
  NAME typed_core_gravity
  SOURCES test_core_gravity.c
  LIBS typed_firmware_core
)

typed_add_host_test(
  NAME typed_core_primitives_v2
  SOURCES test_core_primitives_v2.c
  LIBS typed_firmware_core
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
  NAME typed_dtb_overlay
  SOURCES test_dtb_overlay.c
  LIBS typed_firmware_core
)

typed_add_host_test(
  NAME typed_chainload
  SOURCES test_chainload.c
  LIBS typed_firmware_core
)

file(READ "${CMAKE_CURRENT_SOURCE_DIR}/host_include/nuttx/config.h" _typed_host_cfg_h)
string(REPLACE "#define CONFIG_OS_DMA 1" "/* #undef CONFIG_OS_DMA */" _typed_nodma_cfg_h "${_typed_host_cfg_h}")
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/nodma_include/nuttx/config.h" "${_typed_nodma_cfg_h}")

typed_add_host_test(
  NAME typed_dtb_overlay_nodma
  SOURCES
    test_dtb_overlay.c
    "${NUTTX_DIR}/drivers/typed/core/core.c"
    "${NUTTX_DIR}/drivers/typed/core/fifo_gate.c"
    "${NUTTX_DIR}/drivers/typed/core/listener_watcher.c"
    "${NUTTX_DIR}/drivers/typed/platform/dtb_decode.c"
    "${NUTTX_DIR}/drivers/typed/platform/boot.c"
    "${NUTTX_DIR}/drivers/typed/platform/resolve_checked.c"
    "${NUTTX_DIR}/drivers/typed/arch/none/chainload.c"
)
target_include_directories(typed_dtb_overlay_nodma BEFORE PRIVATE
  "${CMAKE_CURRENT_BINARY_DIR}/nodma_include"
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
  NAME typed_adc_stream_family
  SOURCES test_adc_stream_family.c
  LIBS typed_firmware_core
)

typed_add_host_test(
  NAME typed_spi_family
  SOURCES
    test_spi_family.c
    "${REPO_ROOT}/modules/Memory/devices/w25qxx/native/w25qxx.c"
  LIBS typed_firmware_core
)
target_include_directories(typed_spi_family PRIVATE
  "${REPO_ROOT}/modules/Memory/devices/w25qxx/native/include"
)

typed_add_host_test(
  NAME typed_mtd_xip
  SOURCES test_mtd_xip.c
  LIBS typed_firmware_core
)

typed_add_host_test(
  NAME typed_qspi_dual_geom
  SOURCES test_qspi_dual_geom.c
  NO_TIME_STUB
)
target_include_directories(typed_qspi_dual_geom PRIVATE
  "${REPO_ROOT}/modules/ST/soc/stm32/h7/native/chip/typed"
)

typed_add_host_test(
  NAME typed_internal_flash_geom
  SOURCES test_internal_flash_geom.c
  NO_TIME_STUB
)
target_include_directories(typed_internal_flash_geom PRIVATE
  "${REPO_ROOT}/modules/ST/soc/stm32/h7/native/chip/typed"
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
  SOURCES
    test_sdmmc_family.c
    sdmmc_host_block_tu.c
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
  NAME typed_netdev_bridge_real
  SOURCES
    test_netdev_bridge_real.c
    "${NUTTX_DIR}/drivers/typed/net/netdev_bridge.c"
    "${NUTTX_DIR}/drivers/typed/core/core.c"
    "${NUTTX_DIR}/drivers/typed/core/fifo_gate.c"
    "${NUTTX_DIR}/drivers/typed/core/listener_watcher.c"
)
target_include_directories(typed_netdev_bridge_real BEFORE PRIVATE
  "${CMAKE_CURRENT_SOURCE_DIR}/netdev_bridge_host_include"
)
target_compile_definitions(typed_netdev_bridge_real PRIVATE
  CONFIG_NET=1
  CONFIG_NET_ETHERNET=1
  CONFIG_MM_IOB=1
  CONFIG_SCHED_HPWORK=1
  CONFIG_SCHED_LPWORK=1
  CONFIG_NET_MCASTGROUP=1
)

typed_add_host_test(
  NAME typed_surface
  SOURCES test_surface.c
  LIBS typed_firmware_core
)

typed_add_host_test(
  NAME typed_display_family
  SOURCES test_display_family.c
  LIBS typed_firmware_core
)

typed_add_host_test(
  NAME typed_gfx2d_family
  SOURCES test_gfx2d_family.c
  LIBS typed_firmware_core
)

typed_add_host_test(
  NAME typed_jpeg_family
  SOURCES test_jpeg_family.c
  LIBS typed_firmware_core
)

typed_add_host_test(
  NAME typed_input_family
  SOURCES test_input_family.c
  LIBS typed_firmware_core
)

typed_add_host_test(
  NAME typed_crc_family
  SOURCES test_crc_family.c
  LIBS typed_firmware_core
)

typed_add_host_test(
  NAME typed_wdt_family
  SOURCES test_wdt_family.c
  LIBS typed_firmware_core
)
target_include_directories(typed_wdt_family PRIVATE
  "${REPO_ROOT}/modules/ST/soc/stm32/h7/native/include"
)

typed_add_host_test(
  NAME typed_rtc_family
  SOURCES test_rtc_family.c
  LIBS typed_firmware_core
)

typed_add_host_test(
  NAME typed_rng_family
  SOURCES test_rng_family.c
  LIBS typed_firmware_core
)

typed_add_host_test(
  NAME typed_dac_family
  SOURCES test_dac_family.c
  LIBS typed_firmware_core
)

typed_add_host_test(
  NAME typed_timer_family
  SOURCES test_timer_family.c
  LIBS typed_firmware_core
)

typed_add_host_test(
  NAME typed_waitset
  SOURCES test_waitset.c
  LIBS typed_firmware_core
)

typed_add_host_test(
  NAME typed_waitset_link_iso
  SOURCES
    test_waitset_link_iso.c
    "${NUTTX_DIR}/drivers/typed/core/core.c"
    "${NUTTX_DIR}/drivers/typed/core/fifo_gate.c"
    "${NUTTX_DIR}/drivers/typed/core/listener_watcher.c"
    "${NUTTX_DIR}/drivers/typed/core/waitset.c"
    "${NUTTX_DIR}/drivers/typed/platform/dtb_decode.c"
    "${NUTTX_DIR}/drivers/typed/platform/boot.c"
    "${NUTTX_DIR}/drivers/typed/platform/resolve_checked.c"
    "${NUTTX_DIR}/drivers/typed/arch/none/chainload.c"
    "${NUTTX_DIR}/drivers/typed/platform/dma_topology.c"
    "${NUTTX_DIR}/drivers/typed/platform/dma_heap.c"
    "${NUTTX_DIR}/drivers/typed/platform/dma_map.c"
    "${CMAKE_CURRENT_LIST_DIR}/host_dma_backend.c"
    "${NUTTX_DIR}/drivers/typed/uart/uart.c"
    "${NUTTX_DIR}/drivers/typed/timer/timer.c"
)

typed_add_host_test(
  NAME typed_at24cxx
  SOURCES
    "${REPO_ROOT}/modules/Memory/devices/at24cxx/tests/test_at24cxx.c"
    "${REPO_ROOT}/modules/Memory/devices/at24cxx/native/at24cxx.c"
    "${NUTTX_DIR}/drivers/typed/mtd/mtd.c"
    "${NUTTX_DIR}/drivers/typed/platform/resolve_checked.c"
    "${NUTTX_DIR}/drivers/typed/core/core.c"
    "${NUTTX_DIR}/drivers/typed/core/fifo_gate.c"
    "${NUTTX_DIR}/drivers/typed/core/listener_watcher.c"
  NO_TIME_STUB
)
target_include_directories(typed_at24cxx PRIVATE
  "${REPO_ROOT}/modules/Memory/devices/at24cxx/native/include"
)

add_library(typed_at24cxx_no_gpio_check OBJECT
  "${REPO_ROOT}/modules/Memory/devices/at24cxx/native/at24cxx.c"
)
target_link_libraries(typed_at24cxx_no_gpio_check PRIVATE typed_host_base)
target_include_directories(typed_at24cxx_no_gpio_check PRIVATE
  "${REPO_ROOT}/modules/Memory/devices/at24cxx/native/include"
)
target_compile_definitions(typed_at24cxx_no_gpio_check PRIVATE
  AT24CXX_FORCE_NO_GPIO=1
)

typed_add_host_test(
  NAME typed_ft5446u
  SOURCES
    "${REPO_ROOT}/modules/Panels/devices/ft5446u/tests/test_ft5446u.c"
    "${REPO_ROOT}/modules/Panels/devices/ft5446u/native/ft5446u.c"
    "${NUTTX_DIR}/drivers/typed/input/input.c"
    "${NUTTX_DIR}/drivers/typed/platform/resolve_checked.c"
    "${NUTTX_DIR}/drivers/typed/core/core.c"
    "${NUTTX_DIR}/drivers/typed/core/fifo_gate.c"
    "${NUTTX_DIR}/drivers/typed/core/listener_watcher.c"
)
target_include_directories(typed_ft5446u PRIVATE
  "${REPO_ROOT}/modules/Panels/devices/ft5446u/native/include"
)
target_compile_definitions(typed_ft5446u PRIVATE
  OS_INPUT_HOST_TEST=1
)

add_library(typed_ft5446u_no_gpio_check OBJECT
  "${REPO_ROOT}/modules/Panels/devices/ft5446u/native/ft5446u.c"
)
target_link_libraries(typed_ft5446u_no_gpio_check PRIVATE typed_host_base)
target_include_directories(typed_ft5446u_no_gpio_check PRIVATE
  "${REPO_ROOT}/modules/Panels/devices/ft5446u/native/include"
)
target_compile_definitions(typed_ft5446u_no_gpio_check PRIVATE
  OS_INPUT_HOST_TEST=1
  FT5446U_FORCE_NO_GPIO=1
)

typed_add_host_test(
  NAME typed_gt9xx
  SOURCES
    "${REPO_ROOT}/modules/Panels/devices/gt9xx/tests/test_gt9xx.c"
    "${REPO_ROOT}/modules/Panels/devices/gt9xx/native/gt9xx.c"
    "${NUTTX_DIR}/drivers/typed/input/input.c"
    "${NUTTX_DIR}/drivers/typed/platform/resolve_checked.c"
    "${NUTTX_DIR}/drivers/typed/core/core.c"
    "${NUTTX_DIR}/drivers/typed/core/fifo_gate.c"
    "${NUTTX_DIR}/drivers/typed/core/listener_watcher.c"
)
target_include_directories(typed_gt9xx PRIVATE
  "${REPO_ROOT}/modules/Panels/devices/gt9xx/native/include"
)
target_compile_definitions(typed_gt9xx PRIVATE
  OS_INPUT_HOST_TEST=1
)

add_library(typed_gt9xx_no_gpio_check OBJECT
  "${REPO_ROOT}/modules/Panels/devices/gt9xx/native/gt9xx.c"
)
target_link_libraries(typed_gt9xx_no_gpio_check PRIVATE typed_host_base)
target_include_directories(typed_gt9xx_no_gpio_check PRIVATE
  "${REPO_ROOT}/modules/Panels/devices/gt9xx/native/include"
)
target_compile_definitions(typed_gt9xx_no_gpio_check PRIVATE
  OS_INPUT_HOST_TEST=1
  GT9XX_FORCE_NO_GPIO=1
)

typed_add_host_test(
  NAME typed_block_automount
  SOURCES
    test_block_automount.c
    ${TYPED_FAMILY_SRCS}
)
target_include_directories(typed_block_automount PRIVATE
  "${CMAKE_CURRENT_SOURCE_DIR}/wqueue_host_include"
)
target_compile_definitions(typed_block_automount PRIVATE
  CONFIG_OS_BLOCK_AUTOMOUNT=1
)

typed_add_host_test(
  NAME typed_console_transport
  SOURCES
    test_console_transport.c
    console_host_tu.c
  LIBS typed_firmware_core
)
target_include_directories(typed_console_transport BEFORE PRIVATE
  "${CMAKE_CURRENT_SOURCE_DIR}/console_host_include"
)
target_compile_definitions(typed_console_transport PRIVATE
  CONFIG_OS_CONSOLE=1
  CONFIG_DEV_CONSOLE=1
  CONFIG_ARCH_LOWPUTC=1
  CONFIG_SYSLOG_REGISTER=1
)

typed_add_host_test(
  NAME typed_lsdev
  SOURCES
    test_lsdev.c
    "${REPO_ROOT}/apps/system/lsdev/lsdev_main.c"
)
target_compile_definitions(typed_lsdev PRIVATE
  LSDEV_HOST_TEST=1
  LSDEV_TEST_TMPDIR="${CMAKE_CURRENT_BINARY_DIR}"
)
target_compile_options(typed_lsdev PRIVATE -Wshadow)

typed_add_host_test(
  NAME typed_redteam_cancel_core_bus
  SOURCES test_redteam_cancel_core_bus.c
  LIBS typed_firmware_core
)

typed_add_host_test(
  NAME typed_redteam_cancel_families
  SOURCES test_redteam_cancel_families.c
  LIBS typed_firmware_core
)

add_library(typed_firmware_core_smp STATIC ${TYPED_FAMILY_SRCS})
target_link_libraries(typed_firmware_core_smp PUBLIC typed_host_base)
target_include_directories(typed_firmware_core_smp PRIVATE
  "${CMAKE_CURRENT_SOURCE_DIR}/wqueue_host_include"
)
target_compile_definitions(typed_firmware_core_smp PRIVATE
  CONFIG_SMP=1
)

typed_add_host_test(
  NAME typed_smp_concurrency
  SOURCES
    test_smp_concurrency.c
    console_host_tu.c
  LIBS typed_firmware_core_smp
)
target_include_directories(typed_smp_concurrency BEFORE PRIVATE
  "${CMAKE_CURRENT_SOURCE_DIR}/console_host_include"
)
target_compile_definitions(typed_smp_concurrency PRIVATE
  CONFIG_SMP=1
  CONFIG_OS_CONSOLE=1
  CONFIG_DEV_CONSOLE=1
  CONFIG_ARCH_LOWPUTC=1
  CONFIG_SYSLOG_REGISTER=1
)

set(STM32H7_TESTS_DIR "${REPO_ROOT}/modules/ST/soc/stm32/h7/tests")
set(STM32H7_NATIVE_DIR "${REPO_ROOT}/modules/ST/soc/stm32/h7/native")

if(EXISTS "${STM32H7_TESTS_DIR}/test_stm32h7_redteam_regressions.c")
  typed_add_host_test(
    NAME typed_stm32h7_redteam_regressions
    SOURCES
      "${STM32H7_TESTS_DIR}/test_stm32h7_redteam_regressions.c"
      "${STM32H7_TESTS_DIR}/h7_mock_platform.c"
      "${STM32H7_TESTS_DIR}/test_h7_fdcan.c"
      "${STM32H7_TESTS_DIR}/test_h7_mdma.c"
      "${STM32H7_TESTS_DIR}/test_h7_dma.c"
      "${STM32H7_TESTS_DIR}/test_h7_uart.c"
      "${STM32H7_TESTS_DIR}/test_h7_spi.c"
      "${STM32H7_TESTS_DIR}/test_h7_clock_h743.c"
      "${STM32H7_TESTS_DIR}/test_h7_clock_h723.c"
      "${STM32H7_TESTS_DIR}/test_h7_rng.c"
      "${STM32H7_TESTS_DIR}/test_h7_ltdc.c"
      "${STM32H7_TESTS_DIR}/test_h7_internal_flash.c"
      "${STM32H7_TESTS_DIR}/test_h7_adc.c"
      "${STM32H7_TESTS_DIR}/test_h7_dac.c"
      "${STM32H7_TESTS_DIR}/test_h7_rtc.c"
      "${STM32H7_TESTS_DIR}/test_h7_boot_core.c"
      "${STM32H7_TESTS_DIR}/test_h7_storage_dma.c"
      "${STM32H7_TESTS_DIR}/test_h7_bus_net_usb.c"
      "${STM32H7_TESTS_DIR}/test_h7_usb_device.c"
      "${STM32H7_TESTS_DIR}/test_h7_analog_tim.c"
      "${STM32H7_TESTS_DIR}/test_h7_gfx_rtc_wdt.c"
      "${NUTTX_DIR}/drivers/typed/core/core.c"
      "${NUTTX_DIR}/drivers/typed/core/fifo_gate.c"
      "${NUTTX_DIR}/drivers/typed/core/listener_watcher.c"
  )
  target_include_directories(typed_stm32h7_redteam_regressions PRIVATE
    "${STM32H7_TESTS_DIR}/mock_hal"
    "${STM32H7_NATIVE_DIR}/include"
    "${STM32H7_NATIVE_DIR}/chip"
    "${STM32H7_NATIVE_DIR}/chip/typed"
    "${STM32H7_NATIVE_DIR}/chip/stm32h743"
    "${STM32H7_NATIVE_DIR}/chip/stm32h723"
  )

  find_package(Python3 COMPONENTS Interpreter REQUIRED)
  add_test(
    NAME typed_stm32h7_invariants
    COMMAND "${Python3_EXECUTABLE}" "${STM32H7_TESTS_DIR}/check_stm32h7_invariants.py"
  )
endif()

typed_add_host_fuzzer(
  NAME fuzz_dtb_boot
  SOURCES fuzz_dtb_boot.c
  LIBS typed_firmware_core
)

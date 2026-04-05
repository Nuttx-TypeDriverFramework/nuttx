
nuttx_add_library(hal STATIC)
target_compile_definitions(hal PRIVATE 
    USE_HAL_DRIVER
    STM32H7
    STM32H723xx
    USE_PWR_LDO_SUPPLY
)
target_include_directories(hal PRIVATE
    ${NUTTX_APPS_DIR}/include
    ${NUTTX_APPS_DIR}/ics
    ${NUTTX_BOARD_DIR}/include
)

# 添加源文件
 target_sources(hal PRIVATE 
    #${CMAKE_CURRENT_LIST_DIR}/Core/Src/main.c
    #${CMAKE_CURRENT_LIST_DIR}/Core/Src/quadspi.c
    ${CMAKE_CURRENT_LIST_DIR}/Core/Src/system_stm32h7xx.c
    ${CMAKE_CURRENT_LIST_DIR}/Core/Src/hal2nuttx.c
    ${CMAKE_CURRENT_LIST_DIR}/Core/Src/hal2nuttx.gpio.c
    ${CMAKE_CURRENT_LIST_DIR}/Core/Src/hal2nuttx.fdcan.c
    ${CMAKE_CURRENT_LIST_DIR}/Core/Src/hal2nuttx.adc.c
    ${CMAKE_CURRENT_LIST_DIR}/Core/Src/hal2nuttx.tim.c
    ${CMAKE_CURRENT_LIST_DIR}/Core/Src/hal2nuttx.dma.c
    ${CMAKE_CURRENT_LIST_DIR}/Core/Src/hal2nuttx.uart.c
    ${CMAKE_CURRENT_LIST_DIR}/Core/Src/hal2nuttx.flashdriver.c
    ${CMAKE_CURRENT_LIST_DIR}/Core/Src/stm32h7_crypto_hw.c
    ${CMAKE_CURRENT_LIST_DIR}/Core/Src/fdcan.c
    #${CMAKE_CURRENT_LIST_DIR}/Core/Src/adc.c
    #${CMAKE_CURRENT_LIST_DIR}/Core/Src/dma.c
    #${CMAKE_CURRENT_LIST_DIR}/Core/Src/tim.c
    #${CMAKE_CURRENT_LIST_DIR}/Core/Src/spi.c
    ${CMAKE_CURRENT_LIST_DIR}/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_rcc.c
    ${CMAKE_CURRENT_LIST_DIR}/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_rcc_ex.c
    ${CMAKE_CURRENT_LIST_DIR}/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_gpio.c
    ${CMAKE_CURRENT_LIST_DIR}/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_cortex.c
    ${CMAKE_CURRENT_LIST_DIR}/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal.c
    ${CMAKE_CURRENT_LIST_DIR}/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_pwr_ex.c
    ${CMAKE_CURRENT_LIST_DIR}/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_pwr.c
    ${CMAKE_CURRENT_LIST_DIR}/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_fdcan.c
    ${CMAKE_CURRENT_LIST_DIR}/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_qspi.c
    ${CMAKE_CURRENT_LIST_DIR}/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_spi.c
    ${CMAKE_CURRENT_LIST_DIR}/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_spi_ex.c
    ${CMAKE_CURRENT_LIST_DIR}/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_adc.c
    ${CMAKE_CURRENT_LIST_DIR}/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_adc_ex.c
    ${CMAKE_CURRENT_LIST_DIR}/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_dma.c
    ${CMAKE_CURRENT_LIST_DIR}/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_tim.c
    ${CMAKE_CURRENT_LIST_DIR}/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_tim_ex.c
    #crc and crc_ex
    ${CMAKE_CURRENT_LIST_DIR}/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_crc.c
    ${CMAKE_CURRENT_LIST_DIR}/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_crc_ex.c
    #uart and uart_ex
    ${CMAKE_CURRENT_LIST_DIR}/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_uart.c
    ${CMAKE_CURRENT_LIST_DIR}/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_uart_ex.c
    #flash and flash_ex
    ${CMAKE_CURRENT_LIST_DIR}/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_flash.c
    ${CMAKE_CURRENT_LIST_DIR}/Drivers/STM32H7xx_HAL_Driver/Src/stm32h7xx_hal_flash_ex.c
)

# 添加 include 路径
 target_include_directories(hal PRIVATE ${CMAKE_CURRENT_LIST_DIR}/Core/Inc)
 target_include_directories(hal PRIVATE ${CMAKE_CURRENT_LIST_DIR})
 target_include_directories(hal PRIVATE ${CMAKE_CURRENT_LIST_DIR}/Drivers/STM32H7xx_HAL_Driver/Inc)
 target_include_directories(hal PRIVATE ${CMAKE_CURRENT_LIST_DIR}/Drivers/CMSIS/Device/ST/STM32H7xx/Include)
 target_include_directories(hal PRIVATE ${CMAKE_CURRENT_LIST_DIR}/Drivers/CMSIS/Include)

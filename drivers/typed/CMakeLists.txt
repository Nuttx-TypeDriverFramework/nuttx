if(CONFIG_TYPED_DRIVER_FRAMEWORK)
  set(SRCS
      core/core.c
      platform/dtb_decode.c
      platform/boot.c)

  if(CONFIG_OS_DMA)
    list(APPEND SRCS platform/dma.c)
  endif()

  if(CONFIG_OS_UART)
    list(APPEND SRCS uart/uart.c)
  endif()

  if(CONFIG_OS_GPIO)
    list(APPEND SRCS gpio/gpio.c)
  endif()

  if(CONFIG_OS_PWM)
    list(APPEND SRCS pwm/pwm.c)
  endif()

  if(CONFIG_OS_ADC)
    list(APPEND SRCS adc/adc.c)
  endif()

  if(CONFIG_OS_ADC_STREAM)
    list(APPEND SRCS adc/adc_stream.c)
  endif()

  if(CONFIG_OS_SPI)
    list(APPEND SRCS spi/spi.c)
  endif()

  if(CONFIG_OS_I2C)
    list(APPEND SRCS i2c/i2c.c)
  endif()

  if(CONFIG_OS_CAN)
    list(APPEND SRCS can/can.c)
  endif()

  if(CONFIG_OS_MTD)
    list(APPEND SRCS mtd/mtd.c)
  endif()

  if(CONFIG_OS_BLOCK)
    list(APPEND SRCS block/block.c block/block_vfs.c block/block_automount.c)
  endif()

  if(CONFIG_OS_SDMMC)
    list(APPEND SRCS
         sdmmc/sdmmc_core.c
         sdmmc/sdmmc_sd.c
         sdmmc/sdmmc_mmc.c)
  endif()

  if(CONFIG_OS_USB_DEV)
    list(APPEND SRCS
         usb/usb_dev.c
         usb/usb_ep0.c)
  endif()

  if(CONFIG_OS_USB_SERIAL)
    list(APPEND SRCS usb/usb_serial.c)
  endif()

  if(CONFIG_OS_USB_BULK)
    list(APPEND SRCS usb/usb_bulk.c)
  endif()

  if(CONFIG_OS_USB_MSC)
    list(APPEND SRCS usb/usb_msc.c)
  endif()

  if(CONFIG_OS_USB_NET OR CONFIG_OS_ETH)
    list(APPEND SRCS net/netdev_bridge.c)
  endif()

  if(CONFIG_OS_USB_NET)
    list(APPEND SRCS usb/usb_net.c)
  endif()

  if(CONFIG_OS_ETH)
    list(APPEND SRCS net/eth.c)
  endif()

  if(CONFIG_OS_DISPLAY)
    list(APPEND SRCS display/display.c)
  endif()

  if((CONFIG_OS_UART AND CONFIG_OS_CONSOLE) OR CONFIG_DEV_CONSOLE)
    list(APPEND SRCS console/console.c)
  endif()

  target_include_directories(drivers PRIVATE ${NUTTX_DIR})
  target_sources(drivers PRIVATE ${SRCS})
  set_source_files_properties(${SRCS} TARGET_DIRECTORY drivers PROPERTIES
    COMPILE_OPTIONS "-Wall;-Wextra;-Werror")
endif()

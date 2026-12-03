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

  if(CONFIG_OS_SPI)
    list(APPEND SRCS spi/spi.c)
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

  if((CONFIG_OS_UART AND CONFIG_OS_CONSOLE) OR CONFIG_DEV_CONSOLE)
    list(APPEND SRCS console/console.c)
  endif()

  target_include_directories(drivers PRIVATE ${NUTTX_DIR})
  target_sources(drivers PRIVATE ${SRCS})
  set_source_files_properties(${SRCS} TARGET_DIRECTORY drivers PROPERTIES
    COMPILE_OPTIONS "-Wall;-Wextra;-Werror")
endif()

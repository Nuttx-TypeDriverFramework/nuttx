if(CONFIG_TYPED_DRIVER_FRAMEWORK)
  set(SRCS
      core/device_registry.c
      core/namespace_enum.c
      core/request.c
      core/session.c
      core/workers.c
      platform/boot.c
      platform/vfs_mount.c
      providers/provider.c)

  if(CONFIG_OS_DMA)
    list(APPEND SRCS platform/dma.c)
  endif()

  if(CONFIG_OS_UART)
    list(APPEND SRCS
         uart/uart_core.c
         uart/uart_rx.c
         uart/uart_tx.c)
  endif()

  if((CONFIG_OS_UART AND CONFIG_OS_CONSOLE) OR CONFIG_DEV_CONSOLE)
    list(APPEND SRCS console/console.c)
  endif()

  target_include_directories(drivers PRIVATE ${NUTTX_DIR})
  target_sources(drivers PRIVATE ${SRCS})
  set_source_files_properties(${SRCS} TARGET_DIRECTORY drivers PROPERTIES
    COMPILE_OPTIONS "-Wall;-Wextra;-Werror")
endif()

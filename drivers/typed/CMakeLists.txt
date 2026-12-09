if(CONFIG_TYPED_DRIVER_FRAMEWORK)
  set(TYPED_FAMILY_SRCS
      "${CMAKE_CURRENT_LIST_DIR}/core/core.c"
      "${CMAKE_CURRENT_LIST_DIR}/core/fifo_gate.c"
      "${CMAKE_CURRENT_LIST_DIR}/core/listener_watcher.c"
      "${CMAKE_CURRENT_LIST_DIR}/core/waitset.c"
      "${CMAKE_CURRENT_LIST_DIR}/platform/dtb_decode.c"
      "${CMAKE_CURRENT_LIST_DIR}/platform/boot.c")

  if(CONFIG_OS_DMA)
    list(APPEND TYPED_FAMILY_SRCS
      "${CMAKE_CURRENT_LIST_DIR}/platform/dma_topology.c"
      "${CMAKE_CURRENT_LIST_DIR}/platform/dma_heap.c"
      "${CMAKE_CURRENT_LIST_DIR}/platform/dma_map.c")
  endif()

  if(CONFIG_OS_DISPLAY OR CONFIG_OS_GFX2D OR CONFIG_OS_JPEG OR TYPED_HOST_ALL_FAMILIES)
    list(APPEND TYPED_FAMILY_SRCS
      "${CMAKE_CURRENT_LIST_DIR}/core/surface.c")
  endif()

  if(CONFIG_OS_CRC OR CONFIG_OS_RNG OR CONFIG_OS_GFX2D OR CONFIG_OS_JPEG OR
     CONFIG_OS_RTC OR CONFIG_OS_SPI OR CONFIG_OS_I2C OR TYPED_HOST_ALL_FAMILIES)
    list(APPEND TYPED_FAMILY_SRCS
      "${CMAKE_CURRENT_LIST_DIR}/core/multi_session.c")
  endif()

  if(CONFIG_OS_SPI OR CONFIG_OS_I2C OR TYPED_HOST_ALL_FAMILIES)
    list(APPEND TYPED_FAMILY_SRCS
      "${CMAKE_CURRENT_LIST_DIR}/core/shared_bus.c")
  endif()

  file(GLOB _typed_family_manifests CONFIGURE_DEPENDS "${CMAKE_CURRENT_LIST_DIR}/*/family.cmake")
  list(SORT _typed_family_manifests)
  foreach(_fam_cmake IN LISTS _typed_family_manifests)
    include("${_fam_cmake}")
  endforeach()

  target_include_directories(drivers PRIVATE ${NUTTX_DIR})
  target_sources(drivers PRIVATE ${TYPED_FAMILY_SRCS})
  set_source_files_properties(${TYPED_FAMILY_SRCS} TARGET_DIRECTORY drivers PROPERTIES
    COMPILE_OPTIONS "-Wall;-Wextra;-Werror")
endif()

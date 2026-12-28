if(CONFIG_TYPED_DRIVER_FRAMEWORK)
  set(TYPED_FAMILY_SRCS
      "${CMAKE_CURRENT_LIST_DIR}/core/core.c"
      "${CMAKE_CURRENT_LIST_DIR}/core/fifo_gate.c"
      "${CMAKE_CURRENT_LIST_DIR}/core/listener_watcher.c"
      "${CMAKE_CURRENT_LIST_DIR}/core/waitset.c"
      "${CMAKE_CURRENT_LIST_DIR}/platform/dtb_decode.c"
      "${CMAKE_CURRENT_LIST_DIR}/platform/boot.c"
      "${CMAKE_CURRENT_LIST_DIR}/platform/resolve_checked.c")

  if(CONFIG_ARCH_ARMV7M)
    list(APPEND TYPED_FAMILY_SRCS
      "${CMAKE_CURRENT_LIST_DIR}/arch/armv7m/chainload.c")
  else()
    list(APPEND TYPED_FAMILY_SRCS
      "${CMAKE_CURRENT_LIST_DIR}/arch/none/chainload.c")
  endif()

  if(CONFIG_OS_DMA)
    list(APPEND TYPED_FAMILY_SRCS
      "${CMAKE_CURRENT_LIST_DIR}/platform/dma_topology.c"
      "${CMAKE_CURRENT_LIST_DIR}/platform/dma_heap.c"
      "${CMAKE_CURRENT_LIST_DIR}/platform/dma_map.c")
  endif()

  set(TYPED_NEED_SURFACE OFF)
  set(TYPED_NEED_MULTI_SESSION OFF)
  set(TYPED_NEED_SHARED_BUS OFF)

  file(GLOB _typed_family_manifests CONFIGURE_DEPENDS "${CMAKE_CURRENT_LIST_DIR}/*/family.cmake")
  list(SORT _typed_family_manifests)
  foreach(_fam_cmake IN LISTS _typed_family_manifests)
    include("${_fam_cmake}")
  endforeach()

  if(TYPED_NEED_SURFACE)
    list(APPEND TYPED_FAMILY_SRCS
      "${CMAKE_CURRENT_LIST_DIR}/platform/surface.c")
  endif()
  if(TYPED_NEED_MULTI_SESSION)
    list(APPEND TYPED_FAMILY_SRCS
      "${CMAKE_CURRENT_LIST_DIR}/core/multi_session.c")
  endif()
  if(TYPED_NEED_SHARED_BUS)
    list(APPEND TYPED_FAMILY_SRCS
      "${CMAKE_CURRENT_LIST_DIR}/core/shared_bus.c")
  endif()

  target_include_directories(drivers PRIVATE ${NUTTX_DIR})
  target_sources(drivers PRIVATE ${TYPED_FAMILY_SRCS})
  set_source_files_properties(${TYPED_FAMILY_SRCS} TARGET_DIRECTORY drivers PROPERTIES
    COMPILE_OPTIONS "-Wall;-Wextra;-Werror")
endif()

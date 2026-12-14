if(CONFIG_OS_BLOCK)
  list(APPEND TYPED_FAMILY_SRCS
    "${CMAKE_CURRENT_LIST_DIR}/block_core.c"
    "${CMAKE_CURRENT_LIST_DIR}/block_io.c"
    "${CMAKE_CURRENT_LIST_DIR}/block_bridge.c"
    "${CMAKE_CURRENT_LIST_DIR}/block_vfs.c"
    "${CMAKE_CURRENT_LIST_DIR}/block_automount.c")
endif()

if(CONFIG_OS_DISPLAY)
  set(TYPED_NEED_SURFACE ON)
  list(APPEND TYPED_FAMILY_SRCS
    "${CMAKE_CURRENT_LIST_DIR}/display_core.c"
    "${CMAKE_CURRENT_LIST_DIR}/display_fb.c"
    "${CMAKE_CURRENT_LIST_DIR}/display_commit.c"
  )
endif()

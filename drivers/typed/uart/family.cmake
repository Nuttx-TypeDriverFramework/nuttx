if(CONFIG_OS_UART)
  list(APPEND TYPED_FAMILY_SRCS
    "${CMAKE_CURRENT_LIST_DIR}/uart.c"
    "${CMAKE_CURRENT_LIST_DIR}/uart_console.c")
endif()

if(CONFIG_OS_TIMER)
  if(CONFIG_TIMER AND NOT CONFIG_TIMER_ARCH)
    message(FATAL_ERROR
      "OS_FAMILY_TIMER (CONFIG_OS_TIMER) cannot coexist with legacy upper-half driver CONFIG_TIMER (without CONFIG_TIMER_ARCH)")
  endif()
  foreach(_legacy_timer_owner CONFIG_ONESHOT CONFIG_CAPTURE CONFIG_SENSORS_QENCODER)
    if(${_legacy_timer_owner})
      message(FATAL_ERROR
        "OS_FAMILY_TIMER (CONFIG_OS_TIMER) cannot coexist with legacy upper-half driver ${_legacy_timer_owner}")
    endif()
  endforeach()
endif()

if(CONFIG_OS_TIMER OR TYPED_HOST_ALL_FAMILIES)
  list(APPEND TYPED_FAMILY_SRCS "${CMAKE_CURRENT_LIST_DIR}/timer.c")
endif()

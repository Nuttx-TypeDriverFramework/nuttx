if(CONFIG_OS_RNG)
  foreach(_legacy_rng_owner CONFIG_DEV_RANDOM CONFIG_DEV_URANDOM_ARCH)
    if(${_legacy_rng_owner})
      message(FATAL_ERROR
        "OS_FAMILY_RNG (CONFIG_OS_RNG) cannot coexist with legacy RNG driver ${_legacy_rng_owner}")
    endif()
  endforeach()
endif()

if(CONFIG_OS_RNG OR TYPED_HOST_ALL_FAMILIES)
  list(APPEND TYPED_FAMILY_SRCS "${CMAKE_CURRENT_LIST_DIR}/rng.c")
endif()

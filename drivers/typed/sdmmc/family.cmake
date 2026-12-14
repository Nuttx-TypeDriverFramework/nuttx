if(CONFIG_OS_SDMMC)
  list(APPEND TYPED_FAMILY_SRCS
    "${CMAKE_CURRENT_LIST_DIR}/sdmmc_core.c"
    "${CMAKE_CURRENT_LIST_DIR}/sdmmc_block.c"
    "${CMAKE_CURRENT_LIST_DIR}/sdmmc_sd.c"
    "${CMAKE_CURRENT_LIST_DIR}/sdmmc_mmc.c")
endif()

# SPDX-License-Identifier: Apache-2.0
cmake_minimum_required(VERSION 3.16)
set(NUTTX_BOARD csconfig)
set(NUTTX_CONFIG staged)
include(${CMAKE_CURRENT_LIST_DIR}/nuttx_kconfig.cmake)
include(${CMAKE_CURRENT_LIST_DIR}/nuttx_mkconfig.cmake)

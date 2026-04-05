# ##############################################################################
# cmake/FindNuttX.cmake
#
# SPDX-License-Identifier: Apache-2.0
#
# Module-mode helper for discovering one or more registered NuttX instances.
#
# Usage:
#   find_package(NuttX REQUIRED COMPONENTS nuttx_v1)
#
# Recommended config-mode usage is still:
#   find_package(nuttx_v1 REQUIRED CONFIG)
# ##############################################################################

include(FindPackageHandleStandardArgs)

set(_nuttx_components "${NuttX_FIND_COMPONENTS}")
if(NOT _nuttx_components)
  set(_nuttx_components "nuttx")
endif()

set(_nuttx_found_any FALSE)

foreach(_comp IN LISTS _nuttx_components)
  find_package(${_comp} CONFIG QUIET)
  if(${_comp}_FOUND OR DEFINED NUTTX_BASE)
    set(_nuttx_found_any TRUE)
    if(DEFINED NUTTX_BASE)
      set(NuttX_${_comp}_BASE
          "${NUTTX_BASE}"
          CACHE INTERNAL "Registered NuttX instance base path")
    endif()
  else()
    if(NuttX_FIND_REQUIRED_${_comp})
      set(NuttX_NOT_FOUND_MESSAGE
          "Required NuttX component '${_comp}' not found in CMake package registry"
      )
    endif()
  endif()
endforeach()

find_package_handle_standard_args(
  NuttX
  REQUIRED_VARS _nuttx_found_any
  HANDLE_COMPONENTS)

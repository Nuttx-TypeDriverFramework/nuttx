cmake_minimum_required(VERSION 3.20)
project(NuttxSDK VERSION 1.0.0 LANGUAGES NONE)

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

get_filename_component(NUTTX_CORE_ROOT "${CMAKE_CURRENT_LIST_DIR}/../.." REALPATH)
set(NUTTX_SDK_PACKAGE_DIR "${CMAKE_INSTALL_LIBDIR}/cmake/NuttxSDK")

add_library(nuttx_sdk_typed INTERFACE)
set_target_properties(nuttx_sdk_typed PROPERTIES EXPORT_NAME Typed)
target_include_directories(nuttx_sdk_typed INTERFACE
  "$<BUILD_INTERFACE:${NUTTX_CORE_ROOT}/include>"
  "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>")

add_library(nuttx_sdk_backend INTERFACE)
set_target_properties(nuttx_sdk_backend PROPERTIES EXPORT_NAME Backend)
target_link_libraries(nuttx_sdk_backend INTERFACE nuttx_sdk_typed)

add_library(nuttx_sdk_host_tools INTERFACE)
set_target_properties(nuttx_sdk_host_tools PROPERTIES EXPORT_NAME HostTools)

add_library(nuttx_sdk_core_source INTERFACE)
set_target_properties(nuttx_sdk_core_source PROPERTIES EXPORT_NAME CoreSource)

install(TARGETS nuttx_sdk_typed nuttx_sdk_backend nuttx_sdk_host_tools
                nuttx_sdk_core_source EXPORT NuttxSDKTargets)
install(EXPORT NuttxSDKTargets NAMESPACE NuttxSDK::
        DESTINATION "${NUTTX_SDK_PACKAGE_DIR}")
install(DIRECTORY "${NUTTX_CORE_ROOT}/include/"
        DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")
set(_nuttx_core_source_dirs
  arch audio binfmt boards cmake crypto drivers dummy fs graphics include
  libs mm net openamp pass1 sched syscall tools video wireless)
foreach(_dir IN LISTS _nuttx_core_source_dirs)
  set(_host_output_excludes "")
  if(_dir STREQUAL "tools")
    set(_host_output_excludes PATTERN "bin" EXCLUDE PATTERN "obj" EXCLUDE)
  endif()
  install(DIRECTORY "${NUTTX_CORE_ROOT}/${_dir}"
          DESTINATION "${CMAKE_INSTALL_DATADIR}/nuttx/core"
          PATTERN ".git" EXCLUDE
          PATTERN ".config*" EXCLUDE
          PATTERN "CMakeFiles" EXCLUDE
          PATTERN "CMakeCache.txt" EXCLUDE
          PATTERN "build" EXCLUDE
          PATTERN "output" EXCLUDE
          PATTERN "staging" EXCLUDE
          PATTERN "*.o" EXCLUDE
          PATTERN "*.obj" EXCLUDE
          PATTERN "*.a" EXCLUDE
          PATTERN "*.elf" EXCLUDE
          PATTERN "*.map" EXCLUDE
          PATTERN "*.su" EXCLUDE
          ${_host_output_excludes})
endforeach()
install(FILES
        "${NUTTX_CORE_ROOT}/generated/typed/typed_source_projection.h"
        "${NUTTX_CORE_ROOT}/generated/typed/typed_source_projection.c"
        DESTINATION "${CMAKE_INSTALL_DATADIR}/nuttx/core/generated/typed")
install(FILES "${NUTTX_CORE_ROOT}/CMakeLists.txt"
              "${NUTTX_CORE_ROOT}/Kconfig"
              "${NUTTX_CORE_ROOT}/Makefile"
              "${NUTTX_CORE_ROOT}/LICENSE"
              "${NUTTX_CORE_ROOT}/NOTICE"
        DESTINATION "${CMAKE_INSTALL_DATADIR}/nuttx/core")
install(FILES "${CMAKE_CURRENT_LIST_DIR}/NuttxSDKModules.cmake"
        DESTINATION "${NUTTX_SDK_PACKAGE_DIR}")

configure_package_config_file(
  "${CMAKE_CURRENT_LIST_DIR}/NuttxSDKConfig.cmake.in"
  "${CMAKE_CURRENT_BINARY_DIR}/install/NuttxSDKConfig.cmake"
  INSTALL_DESTINATION "${NUTTX_SDK_PACKAGE_DIR}")
write_basic_package_version_file(
  "${CMAKE_CURRENT_BINARY_DIR}/NuttxSDKConfigVersion.cmake"
  VERSION "${PROJECT_VERSION}" COMPATIBILITY SameMajorVersion)
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/install/NuttxSDKConfig.cmake"
              "${CMAKE_CURRENT_BINARY_DIR}/NuttxSDKConfigVersion.cmake"
        DESTINATION "${NUTTX_SDK_PACKAGE_DIR}")

export(EXPORT NuttxSDKTargets NAMESPACE NuttxSDK::
       FILE "${CMAKE_CURRENT_BINARY_DIR}/NuttxSDKTargets.cmake")
configure_file("${CMAKE_CURRENT_LIST_DIR}/NuttxSDKBuildConfig.cmake.in"
               "${CMAKE_CURRENT_BINARY_DIR}/NuttxSDKConfig.cmake" @ONLY)
configure_file("${CMAKE_CURRENT_LIST_DIR}/NuttxSDKModules.cmake"
               "${CMAKE_CURRENT_BINARY_DIR}/NuttxSDKModules.cmake" COPYONLY)

# An explicit export(PACKAGE) by the caller is the only registry write path.

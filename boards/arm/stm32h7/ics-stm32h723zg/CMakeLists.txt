# ##############################################################################
# boards/arm/stm32h7/ics_stm32h723zg/CMakeLists.txt
#
# SPDX-License-Identifier: Apache-2.0
#
# Licensed to the Apache Software Foundation (ASF) under one or more contributor
# license agreements.  See the NOTICE file distributed with this work for
# additional information regarding copyright ownership.  The ASF licenses this
# file to you under the Apache License, Version 2.0 (the "License"); you may not
# use this file except in compliance with the License.  You may obtain a copy of
# the License at
#
# http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS, WITHOUT
# WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.  See the
# License for the specific language governing permissions and limitations under
# the License.
#
# ##############################################################################

add_subdirectory(src)


if(NOT CONFIG_ICS_BOOT)

  # Post-build target to generate custom firmware format
  add_custom_target(
  ics_nuttx_post_build
  DEPENDS nuttx
  WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
  COMMENT "Running board-specific post-build actions")

  # Run board-specific post actions when building nuttx_post
  add_dependencies(nuttx_post ics_nuttx_post_build)

 #设置CSX文件名为DEFAULT.csx
    set(CSX_FILE ${CMAKE_CURRENT_SOURCE_DIR}/PackResource/app_pack_config.csx)

  # Generate PackV13 S19 format from SREC
  add_custom_command(
    TARGET ics_nuttx_post_build
    POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E echo "Generating PackV13 S19 format..."
    COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/PackResource/BinMake.exe GenerateS19V13 
            -i ${CMAKE_BINARY_DIR}/nuttx.srec 
            -c ${CSX_FILE}
            -k ${CMAKE_CURRENT_SOURCE_DIR}/PackResource/Rsa2048Key.brkey
            -f 16 -b 0xff -a 16 
            -o ${CMAKE_BINARY_DIR}/ics_nuttx_aot_runtime.s19
    COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/PackResource/BinMake.exe S19ToBin 
            -i ${CMAKE_BINARY_DIR}/ics_nuttx_aot_runtime.s19 
            -o ${CMAKE_BINARY_DIR}/ics_nuttx_aot_runtime.bin
            -b 0xff
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
    COMMENT "Generating custom firmware format (PackV13 S19)"
    VERBATIM
  )

  if(CONFIG_ICS_BUILD_GENERATE_HDIFFPATCH_FILE)
    set(PUBLISH_DIR ${CMAKE_CURRENT_SOURCE_DIR}/PackResource/publish)
    set(BINMAKE_EXE ${CMAKE_CURRENT_SOURCE_DIR}/PackResource/BinMake.exe)
    set(HDIFFI_EXE hdiffi.exe)

    if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/PackResource/hdiffi.exe)
      set(HDIFFI_EXE ${CMAKE_CURRENT_SOURCE_DIR}/PackResource/hdiffi.exe)
    endif()

    file(GLOB PUBLISH_BINS CONFIGURE_DEPENDS ${PUBLISH_DIR}/*.bin)

    if(PUBLISH_BINS STREQUAL "")
      message(WARNING "No .bin files found in publish directory: ${PUBLISH_DIR}")
    else()
      foreach(INPUT_BIN IN LISTS PUBLISH_BINS)
        get_filename_component(INPUT_NAME ${INPUT_BIN} NAME)
        get_filename_component(INPUT_STEM ${INPUT_BIN} NAME_WE)
        set(OUTPUT_PATCH ${PUBLISH_DIR}/${INPUT_STEM}.patch)

        add_custom_command(
          TARGET ics_nuttx_post_build
          POST_BUILD
          COMMAND ${BINMAKE_EXE} GenerateHash -a hash256 -i ${INPUT_BIN}
          COMMAND ${HDIFFI_EXE} -f -m-6 -c-lzma ${INPUT_BIN} ${CMAKE_BINARY_DIR}/PackV13_nuttx.bin ${OUTPUT_PATCH}
          WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
          VERBATIM
        )
      endforeach()
    endif()
  endif()
endif()


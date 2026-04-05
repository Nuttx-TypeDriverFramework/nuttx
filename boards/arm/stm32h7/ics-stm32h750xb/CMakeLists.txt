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

# Post-build target to generate custom firmware format
add_custom_target(
  nuttx_post_build
  DEPENDS nuttx
  WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
  COMMENT "Running board-specific post-build actions")

if(CONFIG_ICS_BOOT_H750)
  #设置CSX文件名为BOOT_H750.csx
  set(CSX_FILE ${CMAKE_CURRENT_SOURCE_DIR}/PackResource/BOOT_H750.csx)
else()
  #设置CSX文件名为DEFAULT.csx
  set(CSX_FILE ${CMAKE_CURRENT_SOURCE_DIR}/PackResource/APP_H750.csx)
endif()

# Generate PackV12 S19 format from SREC
add_custom_command(
  TARGET nuttx_post_build
  POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E echo "Generating PackV12 S19 format..."
  COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/PackResource/BinMake.exe GenerateS19V12 
          -i ${CMAKE_BINARY_DIR}/nuttx.srec 
          -c ${CSX_FILE}
          -k ${CMAKE_CURRENT_SOURCE_DIR}/PackResource/Rsa2048Key.brkey
          -f 16 -b 0xff -a 16 
          -o ${CMAKE_BINARY_DIR}/PackV12_nuttx.s19
  COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/PackResource/BinMake.exe S19ToBin 
          -i ${CMAKE_BINARY_DIR}/PackV12_nuttx.s19 
          -o ${CMAKE_BINARY_DIR}/PackV12_nuttx.bin
          -b 0xff
  COMMAND ${CMAKE_COMMAND} -E echo "PackV12_nuttx.s19" >> ${CMAKE_BINARY_DIR}/nuttx.manifest
  COMMAND ${CMAKE_COMMAND} -E echo "PackV12_nuttx.bin" >> ${CMAKE_BINARY_DIR}/nuttx.manifest
  WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
  COMMENT "Generating custom firmware format (PackV12 S19)"
  VERBATIM
)
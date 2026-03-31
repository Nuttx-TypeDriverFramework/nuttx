# ##############################################################################
# boards/arm/stm32h7/ics-stm32h723zg/src/CMakeLists.txt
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

include(cubeProject/nuttx_build.cmake)
list(APPEND SRCS stm32_appinitialize.c stm32_dma_alloc.c stm32_sdmmc.c board_clock_init.c board_usb_composite.c stm32_gpio.c stm32_sd_partition.c stm32_gpt_writer.c)

if(CONFIG_MENU_ICS_BOOT OR CONFIG_NATIVEAOT_LINKER_MULTIPLE_ENABLE)
    list(APPEND SRCS stm32_extmem.c)
endif()

target_sources(board PRIVATE ${SRCS})

target_include_directories(board PRIVATE
    ${NUTTX_APPS_DIR}/include
    ${NUTTX_APPS_DIR}/ics
    ${NUTTX_BOARD_DIR}/include
)


if(CONFIG_MENU_ICS_BOOT)
    set_property(GLOBAL PROPERTY LD_SCRIPT ${NUTTX_BOARD_DIR}/scripts/flash_boot.ld )
elseif(CONFIG_BUILD_PROTECTED)
    set_property(GLOBAL PROPERTY LD_SCRIPT ${NUTTX_BOARD_DIR}/scripts/flash_nuttx_kernel_protected.ld)
    set_property(GLOBAL PROPERTY LD_SCRIPT_USER ${NUTTX_BOARD_DIR}/scripts/flash_nuttx_user_protected.ld)
    target_sources(nuttx_user PRIVATE stm32_userspace.c)
elseif(CONFIG_NATIVEAOT_LINKER_MULTIPLE_ENABLE)
    set_property(GLOBAL PROPERTY LD_SCRIPT ${NUTTX_BOARD_DIR}/scripts/flash_app_flat.multiple_link.ld)
else()
    set_property(GLOBAL PROPERTY LD_SCRIPT ${NUTTX_BOARD_DIR}/scripts/flash_app_flat.ld )
endif()





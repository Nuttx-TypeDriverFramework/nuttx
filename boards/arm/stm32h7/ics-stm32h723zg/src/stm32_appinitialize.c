/****************************************************************************
 * boards/arm/stm32h7/stm32h747i-disco/src/stm32_appinitialize.c
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Licensed to the Apache Software Foundation (ASF) under one or more
 * contributor license agreements.  See the NOTICE file distributed with
 * this work for additional information regarding copyright ownership.  The
 * ASF licenses this file to you under the Apache License, Version 2.0 (the
 * "License"); you may not use this file except in compliance with the
 * License.  You may obtain a copy of the License at
 *
 *   http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS, WITHOUT
 * WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.  See the
 * License for the specific language governing permissions and limitations
 * under the License.
 *
 ****************************************************************************/

/****************************************************************************
 * Included Files
 ****************************************************************************/

#include <nuttx/config.h>
#include "stm32_gpio.h"
#include <sys/types.h>
#include <nuttx/board.h>

#include <nuttx/config.h>

#include <sys/types.h>
#include <sys/stat.h>
#include <unistd.h>
#include <syslog.h>
#include <errno.h>

#include <nuttx/fs/fs.h>
#include <nuttx/mtd/mtd.h>
#include <nuttx/kmalloc.h>
#include <nuttx/usb/usbmonitor.h>
#include <board.h>
#include <stm32_sd_partition.h>

#ifdef CONFIG_STM32H7_FDCAN
#include "stm32_fdcan_sock.h"
#endif

#include <nuttx/usb/cdcacm.h>
#include <nuttx/usb/cdcecm.h>
#include <nuttx/usb/composite.h>

#ifdef CONFIG_FSUTILS_MKFATFS
#  include <fsutils/mkfatfs.h>
#endif


#include "stdio.h"

#include "nvic.h"
#include "arm_internal.h"
#include <arch/barriers.h>
#include <mpu.h>
/****************************************************************************
 * Pre-processor Definitions
 ****************************************************************************/

/****************************************************************************
 * Public Functions
 ****************************************************************************/

/****************************************************************************
 * Name: board_app_initialize
 *
 * Description:
 *   Perform application specific initialization.  This function is never
 *   called directly from application code, but only indirectly via the
 *   (non-standard) boardctl() interface using the command BOARDIOC_INIT.
 *
 * Input Parameters:
 *   arg - The boardctl() argument is passed to the board_app_initialize()
 *         implementation without modification.  The argument has no
 *         meaning to NuttX; the meaning of the argument is a contract
 *         between the board-specific initialization logic and the
 *         matching application logic.  The value could be such things as a
 *         mode enumeration value, a set of DIP switch switch settings, a
 *         pointer to configuration data read from a file or serial FLASH,
 *         or whatever you would like to do with it.  Every implementation
 *         should accept zero/NULL as a default configuration.
 *
 * Returned Value:
 *   Zero (OK) is returned on success; a negated errno value is returned on
 *   any failure to indicate the nature of the failure.
 *
 ****************************************************************************/
int stm32_ethinitialize(int intf);
int stm32_fdcansockinitialize(int intf);
int uniqueid_register(void);
int mse102x_initialize(void);
int Hal_Dma_Init(void);

int board_app_initialize(uintptr_t arg)
{
  int ret = OK;

  UNUSED(ret);

#ifdef CONFIG_DEV_GPIO
  /* Register the GPIO driver */

  ret = stm32_gpio_initialize();
  if (ret < 0)
    {
      syslog(LOG_ERR, "Failed to initialize GPIO Driver: %d\n", ret);
    }
#endif

#if CONFIG_STM32H7_ETHMAC == 1
    stm32_ethinitialize(0);
#endif


#ifdef CONFIG_FS_PROCFS
  /* Mount the procfs file system */

  ret = nx_mount(NULL, STM32_PROCFS_MOUNTPOINT, "procfs", 0, NULL);
  if (ret < 0)
    {
      syslog(LOG_ERR,
             "ERROR: Failed to mount the PROC filesystem: %d\n",  ret);
    }
#endif /* CONFIG_FS_PROCFS */



#if defined(CONFIG_FAT_DMAMEMORY)
  if (stm32_dma_alloc_init() < 0)
    {
      syslog(LOG_ERR, "DMA alloc FAILED");
    }
#endif

#if defined(CONFIG_STM32H7_SDMMC) 
  /* Initialize the SDIO block driver */

  ret = stm32_sdio_initialize();
  if (ret < 0)
    {
      syslog(LOG_ERR,
             "ERROR: Failed to initialize MMC/SD driver: %d\n", ret);
    }
  else
    {
      char datapart[32];
      char sdname[16];

      ret = stm32_sd_setup_partitions(SDIO_MINOR, datapart,
                                      sizeof(datapart));
      if (ret < 0)
        {
          syslog(LOG_ERR, "ERROR: Failed to setup SD partitions: %d\n", ret);
          return ret;
        }

      snprintf(sdname, sizeof(sdname), "/mnt/sd%d", SDIO_MINOR);
      ret = nx_mount(datapart, sdname, "vfat", 0, NULL);
      if (ret < 0)
      {
#ifdef CONFIG_FSUTILS_MKFATFS
        struct fat_format_s fmt = FAT_FORMAT_INITIALIZER;

        syslog(LOG_WARNING,
                "WARN: Mount %s failed (%d), formatting as FAT32...\n",
                datapart, ret);

        fmt.ff_fattype = 32;

        ret = mkfatfs(datapart, &fmt);
        if (ret < 0)
          {
            syslog(LOG_ERR,
                    "ERROR: mkfatfs failed on %s: %d\n", datapart, ret);
            return ret;
          }

        ret = nx_mount(datapart, sdname, "vfat", 0, NULL);
#else
        syslog(LOG_ERR,
                "ERROR: Mount %s failed (%d), mkfatfs is disabled\n",
                datapart, ret);
#endif
        if (ret < 0)
          {
            syslog(LOG_ERR,
                    "ERROR: Failed to mount the SD card: %d\n", ret);
            return ret;
          }
      }
      if(ret==OK)
      {
        char icspath[32];
        struct stat st;

        snprintf(icspath, sizeof(icspath), "%s/ics", sdname);
        if (stat(icspath, &st) < 0)
          {
            if (errno == ENOENT)
              {
                ret = mkdir(icspath, 0777);
                if (ret < 0)
                  {
                    syslog(LOG_WARNING,
                            "WARN: Failed to create %s: %d\n",
                            icspath, errno);
                  }
                else
                  {
                    syslog(LOG_INFO, "Created directory: %s\n", icspath);
                  }
              }
            else
              {
                syslog(LOG_WARNING,
                        "WARN: Failed to stat %s: %d\n", icspath, errno);
              }
          }
      }
    }

#endif

#if defined(CONFIG_GET_UNIQUEID)
  ret = uniqueid_register();
  if (ret < 0)
    {
      syslog(LOG_ERR, "ERROR: Failed to register unique ID driver: %d\n", ret);
      return ret;
    }
#endif
   // Hal_Dma_Init(); //放到用户代码里初始化
    //mse102x_initialize();
  return OK;
}

void stm32_sdram_initialize(void);
void stm32_boardinitialize(void)
{
#if defined(CONFIG_MENU_ICS_BOOT) || defined(CONFIG_NATIVEAOT_LINKER_MULTIPLE_ENABLE)
  stm32_sdram_initialize();
#endif
}

int stm32_phy_boardinitialize(int intf)
{
  #if 1
  stm32_configgpio(GPIO_ETH_RESET);
  stm32_gpiowrite(GPIO_ETH_RESET, 0);
  usleep(100*1000);
  stm32_gpiowrite(GPIO_ETH_RESET, 1);
  usleep(1000*1000);
  #endif
  return OK;
}

static void systick_disable(void)
{
  putreg32(0, NVIC_SYSTICK_CTRL);
  putreg32(NVIC_SYSTICK_RELOAD_MASK, NVIC_SYSTICK_RELOAD);
  putreg32(0, NVIC_SYSTICK_CURRENT);
}
static void cleanup_arm_nvic(void)
{
  int i;

  /* Allow any pending interrupts to be recognized */

  UP_ISB();
  cpsid();

  /* Disable all interrupts */

  for (i = 0; i < NR_IRQS; i += 32)
    {
      putreg32(0xffffffff, NVIC_IRQ_CLEAR(i));
    }

  /* Clear all pending interrupts */

  for (i = 0; i < NR_IRQS; i += 32)
    {
      putreg32(0xffffffff, NVIC_IRQ_CLRPEND(i));
    }
}
#ifdef CONFIG_MENU_ICS_BOOT
extern int APP_IMAGE_START;

void board_jmp2app(void *address)
{
  systick_disable();

  cleanup_arm_nvic();

  mpu_control(false, false, false);
  mpu_configure_region((void*)&APP_IMAGE_START,
    BOARD_SDRAM_SIZE,
    MPU_RASR_TEX_NOR|
    MPU_RASR_C|
    MPU_RASR_B|
    MPU_RASR_AP_RWRW);
  mpu_control(true, false, true);

  uint32_t entryptr= *((uint32_t *)(address+4));
  //set msp in app 
  __asm__ __volatile__("\tmsr control, %0\n"
    "\tisb\n"
    "\tmov pc, %1\n"
    :
    : "r" (0), "r" (entryptr));

}
#endif
extern uint8_t SDRAM_START[];
extern uint8_t SDRAM_END[];
void ics_nativeaot_platform_configure_user_mpu_region(void)
{
  size_t userRamSize = (size_t)((uintptr_t)&SDRAM_END - (uintptr_t)&SDRAM_START);
  mpu_control(false, false, false);
  mpu_configure_region((void*)SDRAM_START,
    userRamSize,
    MPU_RASR_TEX_NOR|
    MPU_RASR_C|
    MPU_RASR_B|
    MPU_RASR_AP_RWRW);

  // 配置0地址的内存区域为不可访问 用来实现null reference异常的捕获
  mpu_configure_region((void*)0x0,
    0x1000,
    MPU_RASR_TEX_NOR|
    MPU_RASR_C|
    MPU_RASR_B|
    MPU_RASR_AP_NONO);

  mpu_control(true, false, true);
}

int board_reset(int status)
{
  up_systemreset();
  return 0;
}

/*
 * ics_boot.c - FreeRTOS + FATFS 版本
 * 基于原 NuttX 版本改写
 */

#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stdbool.h>
#include <errno.h>
#include "usb_device.h"
/* FreeRTOS */
#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"

/* FATFS */
#include "fatfs.h"

/* 硬件相关头文件 */
#include "Firmware.InterFace.h"
#include "Firmware.Port.h"
#include "main.h"
#include "quadspi.h"
#include "qspi_w25q256.h"

/* 日志输出宏定义 */
#define BOOT_LOG_INFO(fmt, args...)     printf("[%010lu:INFO]  " fmt "\r\n", (unsigned long)HAL_GetTick(), ##args)
#define BOOT_LOG_ERR(fmt, args...)      printf("[%010lu:ERROR] " fmt "\r\n", (unsigned long)HAL_GetTick(), ##args)
#define BOOT_LOG_WARN(fmt, args...)     printf("[%010lu:WARN]  " fmt "\r\n", (unsigned long)HAL_GetTick(), ##args)
#define BOOT_LOG_DEBUG(fmt, args...)    printf("[%010lu:DEBUG] " fmt "\r\n", (unsigned long)HAL_GetTick(), ##args)

/* 定义配置常量 */
#define TRANSFER_BUFFER_SIZE            4096
#define FIRMWARE_UPDATE_PATH            "/ics/PackV12_nuttx.bin"


/* 硬件接口声明（需要在平台层实现） */
extern void board_jmp2app(void *address);
/**
 * @brief 擦除外部 NOR Flash
 * @param addr 起始地址（相对地址）
 * @param size 擦除大小（字节）
 * @return 0 成功，-1 失败
 * @note 策略：优先使用64K块擦除，然后4K扇区擦除
 */
int board_external_nor_flash_erase(uint32_t addr, uint32_t size)
{
    if(addr<W25Qxx_Mem_Addr)
    {
        BOOT_LOG_ERR("Erase operation address 0x%08lX is below flash base 0x%08lX", (unsigned long)addr, (unsigned long)W25Qxx_Mem_Addr);
        return -1;
    }
    addr=addr-W25Qxx_Mem_Addr;
    uint32_t current_addr = addr;
    uint32_t end_addr = addr + size;
    int8_t result = 0;
    
    BOOT_LOG_INFO("Erasing NOR Flash: addr=0x%08lX, size=%ld bytes", (unsigned long)addr, (unsigned long)size);
    
    while (current_addr < end_addr)
    {
        uint32_t remaining = end_addr - current_addr;
        
        /* 优先使用 64K 块擦除（地址必须 64K 对齐，且剩余空间 >= 64K） */
        if ((current_addr % (64 * 1024) == 0) && (remaining >= 64 * 1024))
        {
            result = QSPI_W25Qxx_BlockErase_64K(current_addr);
            if (result != QSPI_W25Qxx_OK)
            {
                BOOT_LOG_ERR("Failed to erase 64K block at 0x%08lX", (unsigned long)current_addr);
                return -1;
            }
            current_addr += 64 * 1024;
        }
        /* 使用 4K 扇区擦除（地址必须 4K 对齐，或者剩余空间 < 64K） */
        else if ((current_addr % (4 * 1024) == 0) || (remaining < 32 * 1024))
        {
            result =QSPI_W25Qxx_SectorErase(current_addr);
            if (result != QSPI_W25Qxx_OK)
            {
                BOOT_LOG_ERR("Failed to erase 4K sector at 0x%08lX", (unsigned long)current_addr);
                return -1;
            }
            current_addr += 4 * 1024;
        }
        else
        {
            /* 地址未对齐，跳到下一个 4K 边界 */
            current_addr = (current_addr + 4095) & ~4095;
        }
        
    }
    
    BOOT_LOG_INFO("NOR Flash erase completed");
    return 0;
}

/**
 * @brief 写入数据到外部 NOR Flash
 * @param addr 起始地址（相对地址）
 * @param buf 数据缓冲区
 * @param size 写入大小（字节）
 * @return 0 成功，-1 失败
 * @note 使用 QSPI_W25Qxx_WriteBuffer 函数进行写入
 */
int board_external_nor_flash_write(uint32_t addr, const uint8_t *buf, uint32_t size)
{
    if (addr<W25Qxx_Mem_Addr)
    {
        BOOT_LOG_ERR("Write operation address 0x%08lX is below flash base 0x%08lX", (unsigned long)addr, (unsigned long)W25Qxx_Mem_Addr);
        return -1;
    }
    addr=addr-W25Qxx_Mem_Addr;

    int8_t result = 0;
    
    if (buf == NULL || size == 0)
    {
        BOOT_LOG_ERR("Invalid parameters for NOR Flash write");
        return -1;
    }
    
    /* 检查地址和大小是否超出 Flash 范围 */
    if (addr + size > W25Qxx_FlashSize)
    {
        BOOT_LOG_ERR("Write operation exceeds flash size");
        return -1;
    }
    
    /* 调用 QSPI 驱动写入函数 */
    result = QSPI_W25Qxx_WriteBuffer((uint8_t*)buf, addr, size);
    if (result != QSPI_W25Qxx_OK)
    {
        BOOT_LOG_ERR("Failed to write to NOR Flash at 0x%08lX, size=%ld", (unsigned long)addr, (unsigned long)size);
        return -1;
    }
    
    return 0;
}

/* 全局 FATFS 对象 */
static FATFS fs;
static bool fatfs_initialized = false;
uint8_t *work_buf=NULL;
/**
 * @brief 初始化 FATFS 文件系统，如果不存在则格式化
 * @return 0 成功，-1 失败
 */
static int init_fatfs(void)
{
    FRESULT fres;
    
    if (fatfs_initialized)
        return 0;
    
    /* 挂载 SD 卡文件系统 */
    fres = f_mount(&fs, "/", 1);
    if (fres != FR_OK)
    {
        BOOT_LOG_WARN("Failed to mount SD card: error %d, attempting format...", fres);
        
        /* 尝试格式化文件系统 */
        if(work_buf==NULL)
        {
            work_buf=pvPortMalloc(4096);
        }
        fres = f_mkfs("/", FM_FAT32, 0, work_buf, 4096);
        if (fres != FR_OK)
        {
            BOOT_LOG_ERR("Failed to format SD card: error %d", fres);
            return -1;
        }
        
        BOOT_LOG_INFO("SD card formatted successfully");
        
        /* 重新挂载 */
        fres = f_mount(&fs, "/", 1);
        if (fres != FR_OK)
        {
            BOOT_LOG_ERR("Failed to mount SD card after format: error %d", fres);
            return -1;
        }
    }
    
    fatfs_initialized = true;
    BOOT_LOG_INFO("FATFS initialized successfully");
    return 0;
}



/**
 * @brief 从 SD 卡加载固件镜像并编程到 NOR Flash
 * @param file_path SD 卡中的固件文件路径
 * @return 0 成功，-1 失败
 */
static int load_app_image_from_sdcard_and_program_nor_flash(const char *file_path)
{
    FIL file;
    FRESULT fres;
    UINT bytes_read;
    uint8_t *image_header_buf = NULL;
    uint8_t *temp_buf = NULL;
    int ret = -1;
    uint32_t file_size = 0;
    uint32_t offset = 0;
    uint32_t last_progress = 0;
    
    BOOT_LOG_INFO("Loading image from %s to NOR flash...", file_path);
    
    /* 打开固件文件 */
    fres = f_open(&file, file_path, FA_READ);
    if (fres != FR_OK)
    {
        BOOT_LOG_ERR("Failed to open %s: error %d", file_path, fres);
        goto cleanup;
    }
    
    /* 获取文件大小 */
    file_size = f_size(&file);
    BOOT_LOG_INFO("Image size: %ld bytes", (unsigned long)file_size);
    
    if (file_size == 0)
    {
        BOOT_LOG_ERR("Invalid file size");
        goto cleanup;
    }
    
    /* 分配固件头缓冲区 (2K) */
    image_header_buf = pvPortMalloc(PackTableLength);
    if (image_header_buf == NULL)
    {
        BOOT_LOG_ERR("Failed to allocate header buffer (%d bytes)", PackTableLength);
        goto cleanup;
    }
    
    /* 读取并验证固件头 */
    fres = f_read(&file, image_header_buf, PackTableLength, &bytes_read);
    if (fres != FR_OK || bytes_read != PackTableLength)
    {
        BOOT_LOG_ERR("Failed to read image header: got %d, expected %d",
                     bytes_read, PackTableLength);
        goto cleanup;
    }
    
    RomMetaFirmwareInfo_t *fw_info = (RomMetaFirmwareInfo_t *)image_header_buf;
    if (CheckFirmwareHeader(fw_info) == false)
    {
        BOOT_LOG_ERR("Invalid firmware header");
        goto cleanup;
    }
    
    BOOT_LOG_INFO("Firmware header validated");
    
    /* 重置文件指针到开始位置 */
    fres = f_lseek(&file, 0);
    if (fres != FR_OK)
    {
        BOOT_LOG_ERR("Failed to seek to file start: %d", fres);
        goto cleanup;
    }
    
    /* 分配传输缓冲区 (4KB) */
    temp_buf = pvPortMalloc(TRANSFER_BUFFER_SIZE);
    if (temp_buf == NULL)
    {
        BOOT_LOG_ERR("Failed to allocate transfer buffer (%d bytes)", TRANSFER_BUFFER_SIZE);
        goto cleanup;
    }
    
    /* 擦除 NOR Flash */
    if (board_external_nor_flash_erase(AppImagePackedStartAddress, file_size) != 0)
    {
        BOOT_LOG_ERR("Failed to erase NOR flash");
        goto cleanup;
    }
    
    /* 分块编程 NOR Flash (4KB 为单位) */
    offset = 0;
    while (offset < file_size)
    {
        uint32_t bytes_to_read = (file_size - offset) > TRANSFER_BUFFER_SIZE ? 
                                 TRANSFER_BUFFER_SIZE : (file_size - offset);
        
        fres = f_read(&file, temp_buf, bytes_to_read, &bytes_read);
        if (fres != FR_OK || bytes_read != bytes_to_read)
        {
            BOOT_LOG_ERR("Read failed at offset %ld: got %d, expected %ld",
                         (unsigned long)offset, bytes_read, (unsigned long)bytes_to_read);
            goto cleanup;
        }
        
        if (board_external_nor_flash_write(AppImagePackedStartAddress + offset, 
                                          temp_buf, bytes_to_read) != 0)
        {
            BOOT_LOG_ERR("NOR flash programming failed at offset %ld", (unsigned long)offset);
            goto cleanup;
        }
        
        offset += bytes_to_read;
        
        /* 每 10% 进度报告一次 */
        uint32_t current_progress = (offset * 100) / file_size;
        if (current_progress >= last_progress + 10 || offset >= file_size)
        {
            BOOT_LOG_INFO("Programming: %ld%%  (%ld/%ld bytes)",
                          (unsigned long)current_progress, (unsigned long)offset, (unsigned long)file_size);
            last_progress = current_progress;
        }
        
        /* 让出 CPU 给其他任务，避免看门狗复位 */
        //taskYIELD();
    }

    //进入内存映射模式 并读取校验
    QSPI_W25Qxx_MemoryMappedMode();
    RomMetaFirmwareInfo_t local_fw_info;
    if (!GetRomMetaFirmwareInfo(&local_fw_info, AppImagePackedStartAddress))
    {
        BOOT_LOG_ERR("Failed to read back firmware info from NOR flash");
        goto cleanup;
    }
    if (!CheckFirmware(&local_fw_info, CheckFirmware_AlgorithmType_Cmac, 0)) // 烧录使用CMAC校验
    {
        BOOT_LOG_ERR("Firmware verification failed after programming");
        goto cleanup;
    }
    
    BOOT_LOG_INFO("Image successfully programmed to NOR flash");
    ret = 0;
 
cleanup:
    if (image_header_buf)
        vPortFree(image_header_buf);
    if (temp_buf)
        vPortFree(temp_buf);
    
    /* 关闭文件 */
    if (fres == FR_OK)
        f_close(&file);
    
    return ret;
}


/**
 * @brief 删除 SD 卡中的固件文件
 * @param file_path 文件路径
 * @return 0 成功，-1 失败
 */
static int delete_firmware_file(const char *file_path)
{
    FRESULT fres;
    
    fres = f_unlink(file_path);
    
    if (fres != FR_OK)
    {
        BOOT_LOG_ERR("Failed to delete %s: error %d", file_path, fres);
        return -1;
    }
    
    BOOT_LOG_INFO("Successfully deleted %s", file_path);
    return 0;
}

/**
 * @brief 读取跳转引脚状态
 * @return 非零值表示跳转到应用，0表示进入 bootloader
 * @note 调用 board_read_jmp_pin() 函数，由用户在硬件层实现
 */
static int read_jump_pin_state(void)
{
    GPIO_PinState pin_state = HAL_GPIO_ReadPin(BOOT_MODE_KEY_GPIO_Port, BOOT_MODE_KEY_Pin);
    return (pin_state == GPIO_PIN_SET) ? 1 : 0;
}

/**
 * @brief 检查并启动应用固件
 * @return 0 成功启动，-1 启动失败
 */
static int check_and_boot_app_firmware(void)
{
    bool read_result = false;
    bool check_result = false;
    
    BOOT_LOG_INFO("Checking application firmware...");

    /* 读取应用固件信息 */
    read_result = GetRomMetaFirmwareInfo(&AppFirmware, AppImagePackedStartAddress);
    if (!read_result)
    {
        BOOT_LOG_ERR("Failed to read app firmware info");
        return -1;
    }

    /* 检查应用固件的完整性 */
    check_result = CheckFirmware(&AppFirmware, CheckFirmware_AlgorithmType_Crc, 0);//启动使用CRC校验
    if (!check_result)
    {
        BOOT_LOG_ERR("Failed to verify app firmware");
        return -1;
    }
    
    BOOT_LOG_INFO("App firmware verification passed,Jumping to application firmware...");
    /* 延迟确保日志输出完毕 */
    vTaskDelay(pdMS_TO_TICKS(100));
    /* 清理中断和其他资源后跳转到应用 */
    /* TODO: 可根据需要添加额外的清理工作 */
    JmpToLocalFirmware(&AppFirmware, AppImagePackedStartAddress);
    
    /* 正常情况下不会执行到此处 */
    return 0;
}

/**
 * @brief Bootloader 主任务
 * @param pvParameters 任务参数（未使用）
 */
void ics_boot_task(void *pvParameters)
{
    FILINFO finfo;
    FRESULT fres;
    int pin_state;

    printf("ICS Bootloader Application Starting...\r\n");
    

    BOOT_LOG_INFO("Initializing QSPI and W25Q256...");
    MX_QUADSPI_Init();
    if(QSPI_W25Qxx_Init() != QSPI_W25Qxx_OK)
    {
        BOOT_LOG_ERR("Failed to initialize W25Q256");
        goto enter_bootloader_mode;
    }
    BOOT_LOG_INFO("W25Q256 detected");
        
    pin_state = read_jump_pin_state();
    
    if (pin_state == 1)  /* 引脚为高，进入 Bootloader 模式 */
    {
        BOOT_LOG_INFO("Boot pin is HIGH, entering bootloader mode");
        goto enter_bootloader_mode;
    }
    
    /* ========== 步骤2: 初始化文件系统 ========== */
    if (init_fatfs() != 0)
    {
        BOOT_LOG_WARN("Failed to initialize FATFS, skipping firmware update check");
        goto enter_bootloader_mode;
    }
    
    /* ========== 步骤3: 检查是否有固件升级文件 ========== */
    fres = f_stat(FIRMWARE_UPDATE_PATH, &finfo);
    
    if (fres == FR_OK)
    {
        BOOT_LOG_INFO("Firmware update detected (%ld bytes), starting programming...", (unsigned long)finfo.fsize);
        
        /* 有升级文件，进行升级（不进入内存映射模式） */
        if (load_app_image_from_sdcard_and_program_nor_flash(FIRMWARE_UPDATE_PATH) == 0)
        {
            BOOT_LOG_INFO("Firmware update completed successfully");
            
            /* 可选：删除固件文件 */
             delete_firmware_file(FIRMWARE_UPDATE_PATH);
            
            /* 重启系统 */
            BOOT_LOG_INFO("System will restart in 1 second...");
            vTaskDelay(pdMS_TO_TICKS(1000));
            NVIC_SystemReset();  /* 系统复位 */
            
            /* 等待复位发生 */
            while (1)
                vTaskDelay(pdMS_TO_TICKS(1000));
        }
        else
        {
            BOOT_LOG_ERR("Firmware update failed, entering bootloader mode");
            goto enter_bootloader_mode;
        }
    }

    
    /* ========== 步骤5: 进入内存映射模式并校验跳转 ========== */
    BOOT_LOG_INFO("Boot pin is HIGH, preparing to jump to application");
    
    /* 进入内存映射模式 */
    if (QSPI_W25Qxx_MemoryMappedMode() != QSPI_W25Qxx_OK)
    {
        BOOT_LOG_ERR("Failed to enter memory mapped mode");
        goto enter_bootloader_mode;
    }
    BOOT_LOG_INFO("Entered memory mapped mode");
    
    /* 校验并跳转到应用 */
    if (check_and_boot_app_firmware() == 0)
    {
        /* 正常情况不会执行到此，已跳转到应用 */
        BOOT_LOG_INFO("Successfully jumped to application");
    }
    else
    {
        BOOT_LOG_ERR("Failed to boot application, entering bootloader mode");
    }
    
enter_bootloader_mode:
    /* ========== 步骤6: 进入 Bootloader 模式 ========== */
    BOOT_LOG_INFO("Entering bootloader mode...");
    MX_USB_DEVICE_Init();
    
    /* 保持任务运行 */
    while (1)
    {
        vTaskDelay(pdMS_TO_TICKS(1000));
        /* 可在此处添加看门狗喂狗代码 */
    }
    
    /* 不应该到达此处 */
    vTaskDelete(NULL);
}

/**
 * @brief Bootloader 应用入口
 * @note 需要在 FreeRTOS 启动后调用此函数创建 Boot 任务
 */
int ics_app_main(void)
{
    TaskHandle_t boot_task_handle;
    /* 创建 Bootloader 主任务 */
    /* TODO: 根据实际需求调整任务堆栈大小和优先级 */
    xTaskCreate(
        ics_boot_task,                          /* 任务函数 */
        "ics_boot",                             /* 任务名称 */
        4096,                                   /* 堆栈大小 (4KB) */
        NULL,                                   /* 任务参数 */
        (tskIDLE_PRIORITY + 2),                 /* 任务优先级 */
        &boot_task_handle                       /* 任务句柄 */
    );
    return 0;
}

/* ============================================================================
 * 注意和 TODO 项：
 * ============================================================================
 * 
 * 1. GPIO 引脚读取接口:
 *    - 原 NuttX 版本使用 open/read 接口，FreeRTOS 中需要改为 HAL 库或驱动接口
 *    - 需要实现 board_gpio_read() 或使用 STM32 HAL GPIO 读取函数
 *
 * 2. 系统信息显示:
 *    - 原版本使用 uname() 系统调用，FreeRTOS 中可调用 HAL 函数获取版本信息
 *
 * 3. 系统复位:
 *    - 使用 NVIC_SystemReset() 进行系统复位
 *    - 确保已包含必要的 CMSIS 头文件
 *
 * 4. USB 设备初始化:
 *    - 原代码中实现的 USB CDC ACM 初始化在此版本中需要补充
 *    - 可根据实际硬件和驱动实现相关功能
 *
 * 5. 看门狗处理:
 *    - 在长时间操作（如烧写）时需要定期喂狗
 *    - 已在传输循环中添加 taskYIELD() 来让出 CPU
 *
 * 6. 内存管理:
 *    - FreeRTOS heap 管理需要正确配置 FreeRTOSConfig.h
 *    - 确保有足够的堆大小支持 malloc 操作
 *
 * 7. 日志输出:
 *    - 目前使用 printf()，可根据需要改为 UART 驱动或其他日志系统
 *
 * 8. 任务优先级:
 *    - ics_boot 任务优先级设为 (tskIDLE_PRIORITY + 2)
 *    - 根据其他任务需求可进行调整
 *
 * ============================================================================
 */

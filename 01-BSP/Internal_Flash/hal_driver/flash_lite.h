//
// Created by redmiX on 2025/12/26.
//

#ifndef BOOTLOADER_FLASH_LITE_H
#define BOOTLOADER_FLASH_LITE_H

#include <stdint.h>

// 基础错误码
typedef enum : uint8_t {
    FLASH_OK = 0,
    FLASH_ERR = 1
} flash_status_t;

// 擦除配置结构体
typedef struct {
    uint32_t start_sector;  // 起始扇区
    uint32_t num_sectors;   // 扇区数量
} flash_erase_cfg_t;

// 核心API
flash_status_t flash_erase(flash_erase_cfg_t *cfg);
flash_status_t flash_program(uint32_t addr, const uint32_t *data, uint32_t words);

// 内部使用
flash_status_t _flash_unlock(void);
flash_status_t _flash_lock(void);

#endif //BOOTLOADER_FLASH_LITE_H
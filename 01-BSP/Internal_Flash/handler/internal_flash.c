//
// Created by redmiX on 2025/12/25.
//

#include "internal_flash.h"
#include "flash_lite.h"
#include <stdbool.h>

// 基础验证
static bool is_valid_address(uint32_t addr)
{
    return addr >= 0x08000000 && addr < 0x08100000 && (addr & 0x3) == 0;
}

// 擦除Part A区域
uint8_t flash_parta_erase(void)
{
    flash_erase_cfg_t cfg = {
        .start_sector = FLASH_PARTA_START_SECTOR,
        .num_sectors = FLASH_PARTA_SECTOR_NUM
    };

    return flash_erase(&cfg);
}

// 编程多个字
uint8_t flash_program_word(uint32_t addr, const uint32_t *data, uint32_t len)
{
    // 简单验证
    if (!data || !len) return 1;
    if (!is_valid_address(addr)) return 1;

    return flash_program(addr, data, len);
}
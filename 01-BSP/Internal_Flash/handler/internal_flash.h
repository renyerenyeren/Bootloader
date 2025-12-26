//
// Created by redmiX on 2025/12/25.
//

#ifndef INTERNAL_FLASH_H
#define INTERNAL_FLASH_H

#include <stdint.h>

// 配置（直接在这里定义，减少依赖）
#define FLASH_PARTA_START_SECTOR   2
#define FLASH_PARTA_SECTOR_NUM     7

// 核心接口：仅此两个
uint8_t flash_parta_erase(void);
uint8_t flash_program_word(uint32_t addr, const uint32_t *data, uint32_t len);

#endif // INTERNAL_FLASH_H
//
// Created by redmiX on 2025/12/26.
//

#include "flash_lite.h"
#include "stm32f407xx.h"
#include "stm32f4xx_hal_flash.h"
#include <stdbool.h>

// 基础定义
// #define FLASH_KEY1     0x45670123
// #define FLASH_KEY2     0xCDEF89AB
// #define FLASH_CR_LOCK  (1U << 31)
// #define FLASH_CR_PG    (1U << 0)
// #define FLASH_CR_SER   (1U << 1)
// #define FLASH_CR_STRT  (1U << 16)
// #define FLASH_SR_BSY   (1U << 16)
#define FLASH_CR_SNB_POS 3
#define FLASH_CR_SNB_MSK (0xFUL << FLASH_CR_SNB_POS)

// 等待Flash操作完成
static bool flash_wait(uint32_t timeout_ms) {
    volatile uint32_t count = 0;
    while (FLASH->SR & FLASH_SR_BSY) {
        if (++count > timeout_ms * 10000) {
            return false;
        }
    }
    return true;
}

// 内部：解锁Flash
flash_status_t _flash_unlock(void) {
    // 检查是否已解锁
    if (!(FLASH->CR & FLASH_CR_LOCK)) {
        return FLASH_OK;
    }

    // 解锁
    FLASH->KEYR = FLASH_KEY1;
    FLASH->KEYR = FLASH_KEY2;

    // 验证解锁
    if (FLASH->CR & FLASH_CR_LOCK) {
        return FLASH_ERR;
    }

    return FLASH_OK;
}

// 内部：锁定Flash
flash_status_t _flash_lock(void) {
    if (!flash_wait(10)) {
        return FLASH_ERR;
    }

    FLASH->CR |= FLASH_CR_LOCK;
    return FLASH_OK;
}

// 核心API：擦除扇区
flash_status_t flash_erase(flash_erase_cfg_t *cfg) {
    if (!cfg || cfg->start_sector > 11) {
        return FLASH_ERR;
    }

    flash_status_t status = FLASH_OK;

    // 解锁
    if (_flash_unlock() != FLASH_OK) {
        return FLASH_ERR;
    }

    // 禁用中断
    uint32_t primask = __get_PRIMASK();
    __disable_irq();

    // 擦除每个扇区
    for (uint32_t i = 0; i < cfg->num_sectors; i++) {
        uint32_t sector = cfg->start_sector + i;
        if (sector > 11) break;

        // 等待空闲
        if (!flash_wait(1000)) {
            status = FLASH_ERR;
            break;
        }

        // 配置扇区
        FLASH->CR &= ~FLASH_CR_SNB_MSK;
        FLASH->CR |= (sector << FLASH_CR_SNB_POS);
        FLASH->CR |= FLASH_CR_SER;

        // 启动擦除
        FLASH->CR |= FLASH_CR_STRT;

        // 等待完成
        if (!flash_wait(1000)) {
            status = FLASH_ERR;
            break;
        }
    }

    // 清除擦除模式
    FLASH->CR &= ~FLASH_CR_SER;

    // 恢复中断
    if (!(primask & 1)) __enable_irq();

    // 锁定
    _flash_lock();

    return status;
}

// 核心API：编程数据
flash_status_t flash_program(uint32_t addr, const uint32_t *data, uint32_t words) {
    if (!data || !words || (addr & 0x3)) {
        return FLASH_ERR;
    }

    // 解锁
    if (_flash_unlock() != FLASH_OK) {
        return FLASH_ERR;
    }

    // 禁用中断
    uint32_t primask = __get_PRIMASK();
    __disable_irq();

    // 设置编程模式
    FLASH->CR |= FLASH_CR_PG;

    // 编程每个字
    for (uint32_t i = 0; i < words; i++) {
        uint32_t target = addr + i * 4;

        // 等待空闲
        if (!flash_wait(10)) {
            FLASH->CR &= ~FLASH_CR_PG;
            if (!(primask & 1)) __enable_irq();
            _flash_lock();
            return FLASH_ERR;
        }

        // 编程
        *(__IO uint32_t *)target = data[i];

        // 等待完成
        if (!flash_wait(10)) {
            FLASH->CR &= ~FLASH_CR_PG;
            if (!(primask & 1)) __enable_irq();
            _flash_lock();
            return FLASH_ERR;
        }
    }

    // 清除编程模式
    FLASH->CR &= ~FLASH_CR_PG;

    // 恢复中断
    if (!(primask & 1)) __enable_irq();

    // 锁定
    _flash_lock();

    return FLASH_OK;
}

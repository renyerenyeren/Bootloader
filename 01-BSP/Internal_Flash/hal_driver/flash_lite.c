//
// Created by redmiX on 2025/12/26.
//

//******************************** Includes *********************************//
#include "flash_lite.h"
#include "DWT_delay.h"
#include "stm32f407xx.h"
#include "stm32f4xx_hal_flash.h"
#include <stdbool.h>
//******************************** Includes *********************************//
//---------------------------------------------------------------------------//
//******************************** Defines **********************************//
// 基础定义
// #define FLASH_KEY1     0x45670123
// #define FLASH_KEY2     0xCDEF89AB
// #define FLASH_CR_LOCK  (1U << 31)
// #define FLASH_CR_PG    (1U << 0)
// #define FLASH_CR_SER   (1U << 1)
// #define FLASH_CR_STRT  (1U << 16)
// #define FLASH_SR_BSY   (1U << 16)
// #define FLASH_CR_SNB_Pos 3
// #define FLASH_CR_SNB_Msk (0xFUL << FLASH_CR_SNB_Pos)
//******************************** Defines **********************************//
//---------------------------------------------------------------------------//
//******************************** Macros ***********************************//
// 超时检查宏
#define FLASH_TIMEOUT_MS(start, timeout_ms) \
    DWT_TIMEOUT_CHECK((start), (timeout_ms) * 1000)
//******************************** Macros ***********************************//
//---------------------------------------------------------------------------//
//****************************** 内部辅助函数声明 ******************************//
__STATIC_INLINE bool flash_wait(uint32_t timeout_ms);
//****************************** 内部辅助函数声明 ******************************//
//---------------------------------------------------------------------------//
//******************************** Variables ********************************//
//******************************** Variables ********************************//
//---------------------------------------------------------------------------//
//******************************** Functions ********************************//

/**
 * @brief 等待Flash操作完成
 * 此函数用于等待Flash操作完成，通过检查BSY标志位并在超时时间内轮询
 * @param[in] timeout_ms 超时时间，单位毫秒
 * @return bool 操作状态，true表示成功完成，false表示超时
 */
__STATIC_INLINE bool flash_wait(uint32_t timeout_ms)
{
    uint32_t start = DWT->CYCCNT;
    while (FLASH->SR & FLASH_SR_BSY)
    {
        if (FLASH_TIMEOUT_MS(start, timeout_ms))
            return false;
    }
    return true;
}

/**
 * @brief 解锁Flash
 * 此函数用于解锁Flash存储器，使其可以进行编程和擦除操作
 * @return flash_status_t 操作状态，FLASH_OK表示解锁成功，FLASH_ERR表示解锁失败
 */
flash_status_t flash_unlock(void)
{
    // 1. 检查Flash是否已解锁
    if (!(FLASH->CR & FLASH_CR_LOCK))
    {
        return FLASH_OK;
    }

    // 2. 解锁Flash
    // 2.1 写入第一个解锁键值
    FLASH->KEYR = FLASH_KEY1;
    // 2.2 写入第二个解锁键值
    FLASH->KEYR = FLASH_KEY2;

    // 3. 验证解锁状态
    if (FLASH->CR & FLASH_CR_LOCK)
    {
        return FLASH_ERR;
    }

    return FLASH_OK;
}

/**
 * @brief 锁定Flash
 * 此函数用于锁定Flash存储器，防止意外的编程和擦除操作
 * @return flash_status_t 操作状态，FLASH_OK表示锁定成功，FLASH_ERR表示锁定失败
 */
flash_status_t flash_lock(void)
{
    // 1. 等待Flash操作完成
    if (!flash_wait(10))
    {
        return FLASH_ERR;
    }

    // 2. 锁定Flash
    FLASH->CR |= FLASH_CR_LOCK;
    return FLASH_OK;
}

/**
 * @brief 擦除Flash扇区
 * 此函数用于擦除指定的Flash扇区
 * @param[in] cfg 指向擦除配置结构体的指针
 * @return flash_status_t 操作状态，FLASH_OK表示擦除成功，FLASH_ERR表示擦除失败
 */
flash_status_t flash_erase(flash_erase_cfg_t *cfg)
{
    // 1. 参数校验
    if (!cfg || cfg->start_sector > 11)
    {
        return FLASH_ERR;
    }

    flash_status_t status = FLASH_OK;

    // 2. 解锁Flash
    if (flash_unlock() != FLASH_OK)
    {
        return FLASH_ERR;
    }

    // 3. 禁用中断
    uint32_t primask = __get_PRIMASK();
    __disable_irq();

    // 4. 设置编程并行度为32位
    FLASH->CR &= ~FLASH_CR_PSIZE_Msk;
    FLASH->CR |= FLASH_PSIZE_WORD;

    // 5. 擦除每个扇区
    for (uint32_t i = 0; i < cfg->num_sectors; i++)
    {
        // 5.1 计算当前扇区号
        uint32_t sector = cfg->start_sector + i;
        if (sector > 11) break;

        // 5.2 等待Flash空闲
        if (!flash_wait(1000))
        {
            status = FLASH_ERR;
            break;
        }

        // 5.3 配置扇区擦除参数
        FLASH->CR &= ~FLASH_CR_SNB_Msk;
        FLASH->CR |= (sector << FLASH_CR_SNB_Pos);
        FLASH->CR |= FLASH_CR_SER;

        // 5.4 启动擦除操作
        FLASH->CR |= FLASH_CR_STRT;

        // 5.5 等待擦除完成
        if (!flash_wait(1000))
        {
            status = FLASH_ERR;
            break;
        }
    }

    // 6. 清除擦除模式
    FLASH->CR &= ~FLASH_CR_SER;

    // 7. 恢复中断
    if (!(primask & 1)) __enable_irq();

    // 8. 锁定Flash
    flash_lock();

    return status;
}

/**
 * @brief 编程Flash数据
 * 此函数用于向Flash指定地址写入数据
 * @param[in] addr 目标地址，必须是4字节对齐
 * @param[in] data 指向要编程数据的指针
 * @param[in] words 要编程的字数（32位字）
 * @return flash_status_t 操作状态，FLASH_OK表示编程成功，FLASH_ERR表示编程失败
 */
flash_status_t flash_program(uint32_t addr, const uint32_t *data, uint32_t words)
{
    // 1. 参数校验
    if (!data || !words || (addr & 0x3))
    {
        return FLASH_ERR;
    }

    // 2. 解锁Flash
    if (flash_unlock() != FLASH_OK)
    {
        return FLASH_ERR;
    }

    // 3. 禁用中断
    uint32_t primask = __get_PRIMASK();
    __disable_irq();

    // 4. 设置编程并行度为32位（STM32F4在2.7V-3.6V需要这个设置）
    FLASH->CR &= ~FLASH_CR_PSIZE_Msk;  // 清除PSIZE位
    FLASH->CR |= FLASH_PSIZE_WORD;     // 设置为32位编程

    // 5. 设置编程模式
    FLASH->CR |= FLASH_CR_PG;

    // 6. 编程每个字
    for (uint32_t i = 0; i < words; i++)
    {
        // 6.1 计算目标地址
        uint32_t target = addr + i * 4;

        // 6.2 等待Flash空闲
        if (!flash_wait(10))
        {
            FLASH->CR &= ~FLASH_CR_PG;
            if (!(primask & 1)) __enable_irq();
            flash_lock();
            return FLASH_ERR;
        }

        // 6.3 执行编程操作
        *(__IO uint32_t *)target = data[i];

        // 6.4 等待编程完成
        if (!flash_wait(10))
        {
            FLASH->CR &= ~FLASH_CR_PG;
            if (!(primask & 1)) __enable_irq();
            flash_lock();
            return FLASH_ERR;
        }

        // 6.5 立即验证（可选，用于调试）
        uint32_t readback = *(__IO uint32_t *)target;
        if (readback != data[i])
        {
            FLASH->CR &= ~FLASH_CR_PG;
            if (!(primask & 1)) __enable_irq();
            flash_lock();
            return FLASH_ERR;
        }
    }

    // 7. 清除编程模式
    FLASH->CR &= ~FLASH_CR_PG;

    // 8. 恢复中断
    if (!(primask & 1)) __enable_irq();

    // 9. 锁定Flash
    flash_lock();

    return FLASH_OK;
}

/**
 * @brief 读取Flash数据
 * 此函数用于从Flash指定地址读取数据
 * @param[in] addr 源地址，必须是4字节对齐
 * @param[out] data 指向存储读取数据的缓冲区指针
 * @param[in] words 要读取的字数（32位字）
 * @return flash_status_t 操作状态，FLASH_OK表示读取成功，FLASH_ERR表示读取失败
 */
flash_status_t flash_read(uint32_t addr, uint32_t *data, uint32_t words)
{
    // 1. 参数校验
    if (!data || !words || (addr & 0x3))
    {
        return FLASH_ERR;
    }

    // 2. 读取每个字
    for (uint32_t i = 0; i < words; i++)
    {
        // 2.1 计算源地址
        uint32_t source = addr + i * 4;
        
        // 2.2 读取数据
        data[i] = *(__IO uint32_t *)source;
    }

    return FLASH_OK;
}

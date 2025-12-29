//
// Created by redmiX on 2025/12/25.
//

//******************************** Includes *********************************//
#include "internal_flash.h"
#include "flash_lite.h"
#include "stm32f407xx.h"
#include <stdio.h>
#include <stdbool.h>
//******************************** Includes *********************************//
//---------------------------------------------------------------------------//
//******************************** Defines **********************************//
#ifdef  LOG_TAG
#undef  LOG_TAG
#define LOG_TAG       "INFLASH"
#else
#define LOG_TAG       "INFLASH"
#endif
//******************************** Defines **********************************//
//---------------------------------------------------------------------------//
//******************************** Macros ***********************************//
#define FLASH_DEBUG
#ifdef  FLASH_DEBUG
#define LOG_DEBUG(fmt, ...)  printf("[%s][%s:%d][DEBUG] " fmt "\r\n", \
                             LOG_TAG, __func__, __LINE__, ##__VA_ARGS__)
#define LOG_ERROR(fmt, ...)  printf("[%s][%s:%d][ERROR] " fmt "\r\n", \
                             LOG_TAG, __func__, __LINE__, ##__VA_ARGS__)
#else
#define LOG_DEBUG(fmt, ...)   ((void)0)
#define LOG_ERROR(fmt, ...)   ((void)0)
#endif
//******************************** Macros ***********************************//
//---------------------------------------------------------------------------//
//****************************** 内部辅助函数声明 ******************************//
__STATIC_INLINE bool is_valid_address(uint32_t addr);
//****************************** 内部辅助函数声明 ******************************//
//---------------------------------------------------------------------------//
//******************************** Variables ********************************//
//******************************** Variables ********************************//
//---------------------------------------------------------------------------//
//******************************** Functions ********************************//

/**
 * @brief 验证Flash地址是否有效
 * 此函数用于验证给定的Flash地址是否在有效范围内且4字节对齐
 * @param[in] addr 要验证的地址
 * @return bool 验证结果，true表示地址有效，false表示地址无效
 */
__STATIC_INLINE bool is_valid_address(uint32_t addr)
{
    return addr >= 0x08000000 && addr < 0x08100000 && (addr & 0x3) == 0;
}

/**
 * @brief 擦除Part A区域
 * 此函数用于擦除Flash的Part A区域，该区域用于存储特定的程序分区数据
 * @return uint8_t 操作状态，0表示擦除成功，1表示擦除失败
 */
uint8_t flash_parta_erase(void)
{
    flash_erase_cfg_t cfg = {
        .start_sector = FLASH_PARTA_START_SECTOR,
        .num_sectors = FLASH_PARTA_SECTOR_NUM
    };

    return flash_erase(&cfg);
}

/**
 * @brief 编程多个字到Flash
 * 此函数用于向Flash指定地址写入多个32位字的数据
 * @param[in] addr 目标地址，必须是4字节对齐
 * @param[in] data 指向要编程数据的指针
 * @param[in] len 要编程的字数（32位字）
 * @return uint8_t 操作状态，0表示编程成功，1表示编程失败
 */
uint8_t flash_program_word(uint32_t addr, const uint32_t *data, uint32_t len)
{
    // 1. 参数验证
    if (!data || !len) return 1;
    // 2. 地址有效性验证
    if (!is_valid_address(addr)) return 1;

    // 3. 调用底层编程函数
    return flash_program(addr, data, len);
}

//
// Created by redmiX on 2025/12/25.
//

//******************************** Includes *********************************//
#include "internal_flash.h"
#include "flash_lite.h"
#include "stm32f407xx.h"
#include "DWT_delay.h"
#include <stdio.h>
#include <stdbool.h>
#include <string.h>
//******************************** Includes *********************************//
//---------------------------------------------------------------------------//
//******************************** Defines **********************************//
#ifdef  LOG_TAG
#undef  LOG_TAG
#define LOG_TAG       "INFLASH"
#else
#define LOG_TAG       "INFLASH"
#endif

// 测试配置
#define FLASH_TEST_ADDR    0x08008000  // Sector 2起始地址
//******************************** Defines **********************************//
//---------------------------------------------------------------------------//
//******************************** Macros ***********************************//
// #define FLASH_DEBUG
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

/**
 * @brief 读取多个字从Flash
 * 此函数用于从Flash指定地址读取多个32位字的数据
 * @param[in] addr 源地址，必须是4字节对齐
 * @param[out] data 指向存储读取数据的缓冲区指针
 * @param[in] len 要读取的字数（32位字）
 * @return uint8_t 操作状态，0表示读取成功，1表示读取失败
 */
uint8_t flash_read_words(uint32_t addr, uint32_t *data, uint32_t len)
{
    // 1. 参数验证
    if (!data || !len) return 1;
    // 2. 地址有效性验证
    if (!is_valid_address(addr)) return 1;

    // 3. 调用底层读取函数
    return flash_read(addr, data, len);
}

/**
 * @brief Internal Flash功能演示函数
 * 此函数用于演示Internal Flash的基本读写功能，包括擦除、数据写入和读取验证
 * @note 该函数会持续循环显示读取到的数据
 * @return 无返回值
 */
void internal_flash_demo(void)
{
    // 1. 显示测试信息
    LOG_DEBUG("开始Flash读写测试");
    LOG_DEBUG("测试地址：0x%08X", FLASH_TEST_ADDR);

    // 2. 擦除测试区域
    uint8_t ret = flash_parta_erase();
    if (ret != 0) {
        LOG_ERROR("擦除Flash失败，错误码：%d", ret);
        return;
    }
    LOG_DEBUG("擦除成功");

    // 3. 准备测试数据："杰圈是区" (UTF-8编码)
    // UTF-8编码: E6 9D B0 E5 9C 88 E6 98 AF E5 8C BA (12字节)
    uint32_t write_data[3] = {
        0xE5B09DE6,  // 内存中存储：E6 9D B0 E5（小端序）
        0x98E6889C,  // 内存中存储：9C 88 E6 98（小端序）
        0xBA8CE5AF   // 内存中存储：AF E5 8C BA（小端序）
    };
    uint32_t read_data[3] = {0};
    uint8_t display_data[13] = {0};  // 12字节数据 + 1字节'\0'

    // 4. 写入测试数据
    ret = flash_program_word(FLASH_TEST_ADDR, write_data, 3);
    if (ret != 0) {
        LOG_ERROR("写入Flash失败，错误码：%d", ret);
        return;
    }
    LOG_DEBUG("写入成功，字数：3");

    // 5. 读取验证数据
    ret = flash_read_words(FLASH_TEST_ADDR, read_data, 3);
    if (ret != 0) {
        LOG_ERROR("读取Flash失败，错误码：%d", ret);
        return;
    }
    LOG_DEBUG("读取成功");

    // 6. 数据比对验证
    uint8_t verify_pass = 1;
    for (uint8_t i = 0; i < 3; i++) {
        if (write_data[i] != read_data[i]) {
            verify_pass = 0;
            LOG_ERROR("数据验证失败，索引[%u]：写入=0x%08lX，读取=0x%08lX",
                     i, write_data[i], read_data[i]);
            break;
        }
    }
    if (verify_pass) {
        LOG_DEBUG("数据验证成功");
    }

    // 7. 循环显示读取的数据
    memcpy(display_data, read_data, 12);
    display_data[12] = '\0';  // 确保字符串正确终止
    while (1) {
        LOG_DEBUG("读取数据：%s", display_data);
        DWT_Delay_ms(1000);
    }
}

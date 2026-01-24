//
// Created by redmiX on 2025/12/24.
//

//******************************** Includes *********************************//
#include "at24c02_driver.h"
#include "DWT_delay.h"
#include "stm32f4xx_ll_utils.h"

#include <stdio.h>
#include <string.h>
//******************************** Includes *********************************//
//---------------------------------------------------------------------------//
//******************************** Defines **********************************//
#ifdef  LOG_TAG
#undef  LOG_TAG
#define LOG_TAG       "AT24C02"
#else
#define LOG_TAG       "AT24C02"
#endif
//******************************** Defines **********************************//
//---------------------------------------------------------------------------//
//******************************** Macros ***********************************//
// #define AT24C_DEBUG
#ifdef  AT24C_DEBUG
#define LOG_DEBUG(fmt, ...)  printf("[%s][%s:%d][DEBUG] " fmt "\r\n", \
                             LOG_TAG, __func__, __LINE__, ##__VA_ARGS__)
#define LOG_ERROR(fmt, ...)  printf("[%s][%s:%d][ERROR] " fmt "\r\n", \
                             LOG_TAG, __func__, __LINE__, ##__VA_ARGS__)
#define ASSERT_NOT_NULL(ptr)                     do { \
if ((ptr) == NULL) {                                  \
    LOG_ERROR("Invalid parameter: %s is NULL", #ptr); \
    return 1;                                         \
}                                                     \
} while(0)
#else
#define LOG_DEBUG(fmt, ...)   ((void)0)
#define LOG_ERROR(fmt, ...)   ((void)0)
#define ASSERT_NOT_NULL(ptr)  ((void)0)
#endif

// 超时检查宏
#define AT24C_TIMEOUT(start,timeout_us) DWT_TIMEOUT_CHECK((start),(timeout_us))
//******************************** Macros ***********************************//
//---------------------------------------------------------------------------//
//****************************** 内部辅助函数声明 ******************************//
__STATIC_INLINE uint8_t i2c_wait_txe(uint32_t timeout_us);
__STATIC_INLINE uint8_t i2c_wait_rxne(uint32_t timeout_us);
__STATIC_INLINE uint8_t i2c_wait_btf(uint32_t timeout_us);
__STATIC_INLINE uint8_t i2c_wait_sb(uint32_t timeout_us);
__STATIC_INLINE uint8_t i2c_start(uint8_t allow_busy);
__STATIC_INLINE uint8_t i2c_stop(void);
__STATIC_INLINE uint8_t i2c_send_addr(uint8_t addr, uint8_t rw);
__STATIC_INLINE void i2c_clear_addr(void);
//****************************** 内部辅助函数声明 ******************************//
//---------------------------------------------------------------------------//
//******************************** Variables ********************************//
//******************************** Variables ********************************//
//---------------------------------------------------------------------------//
//******************************** Functions ********************************//

/**
 * @brief 等待TXE标志
 */
__STATIC_INLINE uint8_t i2c_wait_txe(uint32_t timeout_us)
{
    uint32_t start = DWT->CYCCNT;
    while (!LL_I2C_IsActiveFlag_TXE(I2C_DEV))
        if (AT24C_TIMEOUT(start, timeout_us)) return 1;
    return 0;
}

/**
 * @brief 等待RXNE标志
 */
__STATIC_INLINE uint8_t i2c_wait_rxne(uint32_t timeout_us)
{
    uint32_t start = DWT->CYCCNT;
    while (!LL_I2C_IsActiveFlag_RXNE(I2C_DEV))
        if (AT24C_TIMEOUT(start, timeout_us)) return 1;
    return 0;
}

/**
 * @brief 等待BTF标志
 */
__STATIC_INLINE uint8_t i2c_wait_btf(uint32_t timeout_us)
{
    uint32_t start = DWT->CYCCNT;
    while (!LL_I2C_IsActiveFlag_BTF(I2C_DEV))
        if (AT24C_TIMEOUT(start, timeout_us)) return 1;
    return 0;
}

/**
 * @brief 等待SB标志
 */
__STATIC_INLINE uint8_t i2c_wait_sb(uint32_t timeout_us)
{
    uint32_t start = DWT->CYCCNT;
    while (!LL_I2C_IsActiveFlag_SB(I2C_DEV))
        if (AT24C_TIMEOUT(start, timeout_us)) return 1;
    return 0;
}

/**
 * @brief 清除ADDR标志
 */
__STATIC_INLINE void i2c_clear_addr(void)
{
    (void)I2C_DEV->SR1;
    (void)I2C_DEV->SR2;
}

/**
 * @brief 发送起始条件
 */
__STATIC_INLINE uint8_t i2c_start(uint8_t allow_busy)
{
    if (!allow_busy)
    {
        uint32_t start = DWT->CYCCNT;
        while (LL_I2C_IsActiveFlag_BUSY(I2C_DEV))
            if (AT24C_TIMEOUT(start, 10000)) return 1;
    }

    LL_I2C_GenerateStartCondition(I2C_DEV);
    return i2c_wait_sb(10000);
}

/**
 * @brief 发送停止条件
 */
__STATIC_INLINE uint8_t i2c_stop(void)
{
    LL_I2C_GenerateStopCondition(I2C_DEV);

    uint32_t start = DWT->CYCCNT;
    while (LL_I2C_IsActiveFlag_BUSY(I2C_DEV))
        if (AT24C_TIMEOUT(start, 10000)) return 1;

    return 0;
}

/**
 * @brief 发送设备地址
 */
__STATIC_INLINE uint8_t i2c_send_addr(uint8_t addr, uint8_t rw)
{
    LL_I2C_TransmitData8(I2C_DEV, (addr << 1) | rw);

    uint32_t start = DWT->CYCCNT;
    while (!LL_I2C_IsActiveFlag_ADDR(I2C_DEV))
    {
        if (AT24C_TIMEOUT(start, 10000)) return 1;
        if (LL_I2C_IsActiveFlag_AF(I2C_DEV))
        {
            LL_I2C_ClearFlag_AF(I2C_DEV);
            return 2;
        }
    }
    return 0;
}

/**
 * @brief 检查AT24C02设备是否就绪
 * 此函数用于检测AT24C02设备是否可以正常通信
 * @return 执行状态，0表示设备就绪，1表示设备未就绪
 */
uint8_t AT24C_IsDeviceReady(void)
{
    // 1. 发送起始条件
    if (i2c_start(0) != 0)
    {
        return 1;
    }

    // 2. 发送设备地址（写模式）
    uint8_t ret = i2c_send_addr(DEV_ADDR_24CXX_7BIT, 0);
    if (ret != 0)
    {
        i2c_stop();
        return 1;
    }

    // 3. 清除ADDR标志，继续SCL时钟
    i2c_clear_addr();

    // 4. 发送停止条件
    if (i2c_stop() != 0)
    {
        return 1;
    }

    return 0;
}

/**
 * @brief 写入单个字节到AT24C02
 * 此函数用于向AT24C02指定地址写入一个字节的数据
 * @param[in] addr 存储器地址
 * @param[in] data 要写入的数据
 * @return 执行状态，0表示成功，1表示失败
 */
uint8_t AT24C_WriteOneByte(uint16_t addr, uint8_t data)
{
    // 1. 参数校验（地址范围检查）
    if (addr >= AT24C02_TOTAL_BYTES)
    {
        return 1;
    }

    // 2. 发送起始条件
    if (i2c_start(0) != 0)
    {
        return 1;
    }

    // 3. 发送设备地址（写模式）
    uint8_t ret = i2c_send_addr(DEV_ADDR_24CXX_7BIT, 0);
    if (ret != 0)
    {
        i2c_stop();
        return 1;
    }
    i2c_clear_addr();

    // 4. 发送内存地址
    LL_I2C_TransmitData8(I2C_DEV, (uint8_t)addr);

    // 关键修正：等待内存地址发送完成并检查ACK
    uint32_t start = DWT->CYCCNT;
    while (!LL_I2C_IsActiveFlag_TXE(I2C_DEV))
    {
        if (AT24C_TIMEOUT(start, 10000))
        {
            i2c_stop();
            return 1;
        }

        // 检查ACK失败
        if (LL_I2C_IsActiveFlag_AF(I2C_DEV))
        {
            LL_I2C_ClearFlag_AF(I2C_DEV);
            i2c_stop();
            return 1;
        }
    }

    // 5. 发送数据
    LL_I2C_TransmitData8(I2C_DEV, data);

    // 6. 等待字节传输完成（包括ACK）- 关键修正：确保数据完全发送并收到ACK
    start = DWT->CYCCNT;
    while (!LL_I2C_IsActiveFlag_BTF(I2C_DEV))
    {
        if (AT24C_TIMEOUT(start, 10000))
        {
            i2c_stop();
            return 1;
        }

        // 检查ACK失败
        if (LL_I2C_IsActiveFlag_AF(I2C_DEV))
        {
            LL_I2C_ClearFlag_AF(I2C_DEV);
            i2c_stop();
            return 1;
        }

        // 检查其他总线错误
        if (LL_I2C_IsActiveFlag_BERR(I2C_DEV))
        {
            LL_I2C_ClearFlag_BERR(I2C_DEV);
            i2c_stop();
            return 1;
        }
    }

    // 7. 发送停止条件
    if (i2c_stop() != 0)
    {
        return 1;
    }

    // 8. 等待EEPROM内部编程
    DWT_Delay_ms(EEPROM_WRITE_DELAY);

    return 0;
}

/**
 * @brief 从AT24C02读取单个字节
 * 此函数用于从AT24C02指定地址读取一个字节的数据
 * @param[in] addr 存储器地址
 * @param[out] data 指向存储读取数据的变量的指针
 * @return 执行状态，0表示成功，1表示失败
 */
uint8_t AT24C_ReadOneByte(uint16_t addr, uint8_t *data)
{
    // 1. 参数校验（地址范围和指针有效性）
    if (addr >= AT24C02_TOTAL_BYTES || data == NULL) return 1;

    // 2. 发送起始条件
    if (i2c_start(0) != 0) return 1;

    // 3. 发送设备地址（写模式）- 用于设置内存地址
    uint8_t ret = i2c_send_addr(DEV_ADDR_24CXX_7BIT, 0);
    if (ret != 0)
    {
        i2c_stop();
        return 1;
    }
    i2c_clear_addr();

    // 4. 发送要读取的内存地址
    LL_I2C_TransmitData8(I2C_DEV, (uint8_t)addr);
    if (i2c_wait_txe(10000) != 0)
    {
        i2c_stop();
        return 1;
    }

    // 5. 重新发送起始条件（重复起始）
    if (i2c_start(1) != 0)
    {
        i2c_stop();
        return 1;
    }

    // 6. 发送设备地址（读模式）
    ret = i2c_send_addr(DEV_ADDR_24CXX_7BIT, 1);
    if (ret != 0)
    {
        i2c_stop();
        return 1;
    }

    // 7. 关键时序：单字节读取
    // 7.1 设置NACK（只读一个字节）
    LL_I2C_AcknowledgeNextData(I2C_DEV, LL_I2C_NACK);

    // 7.2 清除ADDR标志，SCL继续，开始接收数据
    i2c_clear_addr();

    // 7.3 发送停止条件（硬件会在数据接收完成后自动发送）
    LL_I2C_GenerateStopCondition(I2C_DEV);

    // 8. 等待数据接收完成
    if (i2c_wait_rxne(10000) != 0) return 1;

    // 9. 读取数据
    *data = LL_I2C_ReceiveData8(I2C_DEV);
    return 0;
}

/**
 * @brief 向AT24C02连续写入多个字节
 * 此函数用于向AT24C02指定地址开始连续写入多个字节的数据，自动处理页边界
 * @param[in] addr 起始存储器地址
 * @param[in] buf 指向要写入数据的缓冲区的指针
 * @param[in] len 要写入的字节数
 * @return 执行状态，0表示成功，1表示失败
 */
uint8_t AT24C_WriteBytes(uint16_t addr, uint8_t *buf, uint16_t len)
{
    // 1. 参数校验（地址范围、指针有效性和长度）
    if (addr + len > AT24C02_TOTAL_BYTES || buf == NULL || len == 0)
    {
        return 1;
    }


    while (len > 0)
    {
        // 2. 计算页边界，防止跨页写入
        uint16_t page_start = (addr / AT24C02_PAGE_BYTES) * AT24C02_PAGE_BYTES;
        uint16_t page_remain = page_start + AT24C02_PAGE_BYTES - addr;
        uint16_t write_len = (len > page_remain) ? page_remain : len;

        // 3. 发送起始条件
        if (i2c_start(0) != 0)
        {
            return 1;
        }

        // 4. 发送设备地址（写模式）
        uint8_t ret = i2c_send_addr(DEV_ADDR_24CXX_7BIT, 0);
        if (ret != 0)
        {
            i2c_stop();
            return 1;
        }
        i2c_clear_addr();

        // 5. 发送内存地址
        LL_I2C_TransmitData8(I2C_DEV, (uint8_t)addr);

        // 关键修正：等待内存地址发送完成并检查ACK
        uint32_t start = DWT->CYCCNT;
        while (!LL_I2C_IsActiveFlag_TXE(I2C_DEV))
        {
            if (AT24C_TIMEOUT(start, 10000))
            {
                i2c_stop();
                return 1;
            }

            // 检查ACK失败
            if (LL_I2C_IsActiveFlag_AF(I2C_DEV))
            {
                LL_I2C_ClearFlag_AF(I2C_DEV);
                i2c_stop();
                return 1;
            }
        }

        // 6. 发送数据 - 关键修正：每个字节都确保完全发送并被应答
        for (uint16_t i = 0; i < write_len; i++)
        {
            LL_I2C_TransmitData8(I2C_DEV, buf[i]);

            // 等待当前字节传输完成（包括ACK）
            start = DWT->CYCCNT;
            while (!LL_I2C_IsActiveFlag_BTF(I2C_DEV))
            {
                if (AT24C_TIMEOUT(start, 10000))
                {
                    i2c_stop();
                    return 1;
                }

                // 关键：检查ACK失败
                if (LL_I2C_IsActiveFlag_AF(I2C_DEV))
                {
                    LL_I2C_ClearFlag_AF(I2C_DEV);
                    i2c_stop();
                    return 1;
                }

                // 检查其他总线错误
                if (LL_I2C_IsActiveFlag_BERR(I2C_DEV))
                {
                    LL_I2C_ClearFlag_BERR(I2C_DEV);
                    i2c_stop();
                    return 1;
                }
            }

            // 非最后一个字节的特殊处理：如果是页边界前的最后一个字节，需要等待更长时间
            if (i == write_len - 1 && i == AT24C02_PAGE_BYTES - 1)
            {
                // 这是页的最后一个字节，确保数据完全发送
                // 额外的等待确保硬件完成传输
                DWT_Delay_us(10);
            }
        }

        // 7. 发送停止条件
        if (i2c_stop() != 0)
        {
            return 1;
        }

        // 8. 等待EEPROM内部编程
        DWT_Delay_ms(EEPROM_WRITE_DELAY);

        // 9. 更新指针和长度，继续下一页写入
        addr += write_len;
        buf += write_len;
        len -= write_len;
    }
    return 0;
}

/**
 * @brief 从AT24C02连续读取多个字节
 * 此函数用于从AT24C02指定地址开始连续读取多个字节的数据
 * @param[in] addr 起始存储器地址
 * @param[out] buf 指向存储读取数据的缓冲区的指针
 * @param[in] len 要读取的字节数
 * 1. N=1: 专用流程
 * 2. N=2: 专用流程 (必须使用 POS 位)
 * 3. N>2: 通用流程 (利用 BTF 处理最后两个字节)
 * @return 执行状态，0表示成功，1表示失败
 */
uint8_t AT24C_ReadBytes(uint16_t addr, uint8_t *buf, uint16_t len)
{
    // 1. 参数校验
    if (addr + len > AT24C02_TOTAL_BYTES || buf == NULL || len == 0) return 1;

    // ==========================================
    // 阶段1：发送内存地址 (通用部分)
    // ==========================================
    if (i2c_start(0) != 0) return 1;

    uint8_t ret = i2c_send_addr(DEV_ADDR_24CXX_7BIT, 0);
    if (ret != 0) { i2c_stop(); return 1; }
    i2c_clear_addr();

    LL_I2C_TransmitData8(I2C_DEV, (uint8_t)addr);
    if (i2c_wait_txe(10000) != 0) { i2c_stop(); return 1; }

    // 重复起始
    if (i2c_start(1) != 0) { i2c_stop(); return 1; }

    ret = i2c_send_addr(DEV_ADDR_24CXX_7BIT, 1);
    if (ret != 0) { i2c_stop(); return 1; }

    // ==========================================
    // 阶段2：根据数据长度选择读取时序
    // ==========================================

    // --- 情况 A: 读取 1 个字节 ---
    if (len == 1)
    {
        // 1. 先设置 NACK
        LL_I2C_AcknowledgeNextData(I2C_DEV, LL_I2C_NACK);

        // 2. 清除 ADDR (硬件开始接收数据)
        i2c_clear_addr();

        // 3. 发送 STOP
        LL_I2C_GenerateStopCondition(I2C_DEV);

        // 4. 等待数据并读取
        if (i2c_wait_rxne(10000) != 0) return 1;
        *buf = LL_I2C_ReceiveData8(I2C_DEV);
    }

    // --- 情况 B: 读取 2 个字节 (STM32F4 特殊处理) ---
    else if (len == 2)
    {
        // 1. 先设置 NACK
        LL_I2C_AcknowledgeNextData(I2C_DEV, LL_I2C_NACK);

        // 2. 使能 POS (Program Acknowledge Position) 位
        // 告诉硬件：在接收第2个字节之后再发送 NACK，而不是第1个
        LL_I2C_EnableBitPOS(I2C_DEV);

        // 3. 清除 ADDR (硬件开始接收第1个字节)
        i2c_clear_addr();

        // 4. 等待 BTF (第1个字节在 DR，第2个字节在移位寄存器，SCL 拉低)
        if (i2c_wait_btf(10000) != 0) return 1;

        // 5. 发送 STOP
        LL_I2C_GenerateStopCondition(I2C_DEV);

        // 6. 连续读取 2 个字节
        buf[0] = LL_I2C_ReceiveData8(I2C_DEV);
        buf[1] = LL_I2C_ReceiveData8(I2C_DEV);

        // 7. 恢复 POS 位 (为了不影响下次通信)
        LL_I2C_DisableBitPOS(I2C_DEV);
    }

    // --- 情况 C: 读取 2 个以上字节 (N > 2) ---
    else
    {
        // 1. 确保开启 ACK
        LL_I2C_AcknowledgeNextData(I2C_DEV, LL_I2C_ACK);

        // 2. 清除 ADDR (硬件开始接收)
        i2c_clear_addr();

        // 3. 循环读取前 (N - 2) 个字节
        // 只要还没到最后两个字节，就一直读
        while (len > 2U)
        {
            if (i2c_wait_rxne(10000) != 0) { i2c_stop(); return 1; }
            *buf = LL_I2C_ReceiveData8(I2C_DEV);
            buf++;
            len--;
        }

        // 此时 len = 2 (剩下最后两个字节)
        // 4. 等待 BTF (倒数第2个字节在 DR，倒数第1个字节在移位寄存器)
        if (i2c_wait_btf(10000) != 0) { i2c_stop(); return 1; }

        // 5. 设置 NACK (针对即将到来的最后一个字节)
        LL_I2C_AcknowledgeNextData(I2C_DEV, LL_I2C_NACK);

        // 6. 发送 STOP
        LL_I2C_GenerateStopCondition(I2C_DEV);

        // 7. 读取倒数第2个字节
        *buf = LL_I2C_ReceiveData8(I2C_DEV);
        buf++;

        // 8. 读取倒数第1个字节
        *buf = LL_I2C_ReceiveData8(I2C_DEV);
    }

    return 0;
}


/**
 * @brief 擦除AT24C02整个芯片
 * 此函数用于将AT24C02整个芯片的数据全部设置为0xFF
 * @return 执行状态，0表示成功，1表示失败
 */
uint8_t AT24C_ChipErase(void)
{
    // 1. 创建全0xFF的页缓冲区
    uint8_t blank[AT24C02_PAGE_BYTES];
    for (uint8_t i = 0; i < AT24C02_PAGE_BYTES; i++) blank[i] = 0xFF;

    // 2. 按页写入整个芯片
    for (uint16_t addr = 0; addr < AT24C02_TOTAL_BYTES; addr += AT24C02_PAGE_BYTES)
    {
        // 2.1 计算当前页写入长度（处理最后一页不足一页的情况）
        uint16_t len = (AT24C02_TOTAL_BYTES - addr < AT24C02_PAGE_BYTES) ?
                      (AT24C02_TOTAL_BYTES - addr) : AT24C02_PAGE_BYTES;

        // 2.2 写入当前页
        if (AT24C_WriteBytes(addr, blank, len) != 0)
            return 1;
    }
    return 0;
}

/**
 * @brief AT24C02功能演示函数
 * 此函数用于演示AT24C02 EEPROM的基本读写功能，包括设备就绪检测、数据写入和读取
 * @note 该函数会持续循环显示读取到的数据
 * @return 无返回值
 */

void at24c02_demo(void)
{
    if (LL_I2C_IsEnabled(I2C1)) {
        printf("I2C1 is ENABLED.\n");
    } else {
        printf("I2C1 is DISABLED.\n");
    }

    uint8_t demo_data[] = {"杰圈是区"};
    uint8_t read_data[sizeof(demo_data)] = {0};
    LOG_DEBUG("写入前的数据：%s", read_data);
    uint8_t ret;
    // DWT_Delay_ms(1000);
    ret = AT24C_IsDeviceReady();
    if (ret != 0)
    {
        LOG_ERROR("设备未就绪:%d", ret);
    }
    else
    {
        LOG_DEBUG("设备就绪:%d", ret);
    }
    // DWT_Delay_ms(1000);
    ret = AT24C_WriteBytes(0x00, demo_data, sizeof(demo_data));
    if (ret != 0)
    {
        LOG_ERROR("写入失败");
    }
    // DWT_Delay_ms(1000);
    ret = AT24C_ReadBytes(0x00, read_data, sizeof(demo_data));
    if (ret != 0)
    {
        LOG_ERROR("读取失败");
    }
    // DWT_Delay_ms(1000);
    while (1)
    {
        LOG_DEBUG("写入数据：%s", read_data);
        DWT_Delay_ms(1000);
    }
}
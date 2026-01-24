//
// Created by redmiX on 2025/12/25.
//

//******************************** Includes *********************************//
#include "w25q16_driver.h"
#include "DWT_delay.h"
#include "stm32f4xx_ll_gpio.h"
#include "stm32f4xx_ll_spi.h"

#include <stdbool.h>
#include <stdio.h>
#include <string.h>
//******************************** Includes *********************************//
//---------------------------------------------------------------------------//
//******************************** Defines **********************************//
#ifdef  LOG_TAG
#undef  LOG_TAG
#define LOG_TAG       "W25Q16"
#else
#define LOG_TAG       "W25Q16"
#endif

// SPI通信超时时间（微秒）
#define W25Q16_SPI_TIMEOUT_US    10000  // 10ms
#define W25Q16_LONG_TIMEOUT_US   100000 // 100ms
//******************************** Defines **********************************//
//---------------------------------------------------------------------------//
//******************************** Macros ***********************************//
// #define W25Q_DEBUG
#ifdef  W25Q_DEBUG
#define LOG_DEBUG(fmt, ...)  printf("[%s][%s:%d][DEBUG] " fmt "\r\n", \
                             LOG_TAG, __func__, __LINE__, ##__VA_ARGS__)
#define LOG_ERROR(fmt, ...)  printf("[%s][%s:%d][ERROR] " fmt "\r\n", \
                             LOG_TAG, __func__, __LINE__, ##__VA_ARGS__)
#define ASSERT_NOT_NULL(ptr)                 do { \
if ((ptr) == NULL) {                              \
LOG_ERROR("Invalid parameter: %s is NULL", #ptr); \
while(1);}                                        \
}while(0)
#else
#define LOG_DEBUG(fmt, ...)   ((void)0)
#define LOG_ERROR(fmt, ...)   ((void)0)
#define ASSERT_NOT_NULL(ptr)  ((void)0)
#endif

// 直接操作寄存器操作片选引脚
// 注意：BSRR高16位写1是复位（Reset=0），低16位写1是置位（Set=1）
#define W25Q16_ENABLE()  do { \
    W25Q16_CS_GPIO_Port->BSRR = (uint32_t)W25Q16_CS_Pin << 16U; \
} while(0)

#define W25Q16_DISABLE() do { \
    W25Q16_CS_GPIO_Port->BSRR = (uint32_t)W25Q16_CS_Pin; \
} while(0)

// 超时检查宏
#define W25Q16_TIMEOUT_EXPIRED(start, timeout_us) DWT_TIMEOUT_CHECK((start), (timeout_us))
//******************************** Macros ***********************************//
//---------------------------------------------------------------------------//
//****************************** 内部辅助函数声明 *******************************//
// 增加 const 修饰符，防止意外修改数据且支持 const 指针传入
__STATIC_INLINE w25q_status_t W25Q16_SPI_Transmit(const uint8_t *pData, uint16_t size, uint32_t timeout_us);
__STATIC_INLINE w25q_status_t W25Q16_SPI_Receive(uint8_t *pData, uint16_t size, uint32_t timeout_us);
//****************************** 内部辅助函数声明 *******************************//
//---------------------------------------------------------------------------//
//******************************** Variables ********************************//
//******************************** Variables ********************************//
//---------------------------------------------------------------------------//
//******************************** Functions ********************************//

/**
 * @brief 使用寄存器直接操作发送数据
 * 此函数用于通过SPI接口发送数据，使用寄存器直接操作以提高效率
 * @param[in] pData 待发送数据指针 (const修饰)
 * @param[in] size 数据大小
 * @param[in] timeout_us 超时时间（微秒）
 * @return 执行状态，w25q_status_t类型
 */
__STATIC_INLINE w25q_status_t W25Q16_SPI_Transmit(const uint8_t *pData, uint16_t size, uint32_t timeout_us)
{
    uint32_t start_time = DWT->CYCCNT;

    for(uint16_t i = 0; i < size; i++)
    {
        // 等待TXE标志（发送缓冲区空）
        while(!(W25Q16_SPI->SR & SPI_SR_TXE))
        {
            if(W25Q16_TIMEOUT_EXPIRED(start_time, timeout_us))
            {
                LOG_ERROR("SPI TXE timeout");
                return W25Q_TIMEOUT_ERROR;
            }
        }

        // 写入数据寄存器 (8位访问)
        *((__IO uint8_t*)&W25Q16_SPI->DR) = pData[i];

        // 等待RXNE标志（接收缓冲区非空）
        // SPI是全双工，发送一个字节必然会收到一个字节（通常是0xFF或无用数据）
        while(!(W25Q16_SPI->SR & SPI_SR_RXNE))
        {
            if(W25Q16_TIMEOUT_EXPIRED(start_time, timeout_us))
            {
                LOG_ERROR("SPI RXNE timeout");
                return W25Q_TIMEOUT_ERROR;
            }
        }

        // 读取数据以清除RXNE标志
        volatile uint8_t dummy = *((__IO uint8_t*)&W25Q16_SPI->DR);
        (void)dummy;
    }

    // 等待BSY标志清除（确保物理传输完成）
    while(W25Q16_SPI->SR & SPI_SR_BSY)
    {
        if(W25Q16_TIMEOUT_EXPIRED(start_time, timeout_us))
        {
            LOG_ERROR("SPI BSY timeout");
            return W25Q_TIMEOUT_ERROR;
        }
    }

    return W25Q_OK;
}

/**
 * @brief 使用寄存器直接操作接收数据
 * 此函数用于通过SPI接口接收数据，使用寄存器直接操作以提高效率
 * @param[out] pData 接收数据缓冲区指针
 * @param[in] size 数据大小
 * @param[in] timeout_us 超时时间（微秒）
 * @return 执行状态，w25q_status_t类型
 */
__STATIC_INLINE w25q_status_t W25Q16_SPI_Receive(uint8_t *pData, uint16_t size, uint32_t timeout_us)
{
    uint32_t start_time = DWT->CYCCNT;
    uint8_t dummy = 0xFF;

    for(uint16_t i = 0; i < size; i++)
    {
        // 等待TXE
        while(!(W25Q16_SPI->SR & SPI_SR_TXE))
        {
            if(W25Q16_TIMEOUT_EXPIRED(start_time, timeout_us))
            {
                LOG_ERROR("SPI RX TXE timeout");
                return W25Q_TIMEOUT_ERROR;
            }
        }

        // 发送空字节以产生时钟
        *((__IO uint8_t*)&W25Q16_SPI->DR) = dummy;

        // 等待RXNE
        while(!(W25Q16_SPI->SR & SPI_SR_RXNE))
        {
            if(W25Q16_TIMEOUT_EXPIRED(start_time, timeout_us))
            {
                LOG_ERROR("SPI RX RXNE timeout");
                return W25Q_TIMEOUT_ERROR;
            }
        }

        // 读取有效数据
        pData[i] = *((__IO uint8_t*)&W25Q16_SPI->DR);
    }

    // 等待BSY清除
    while(W25Q16_SPI->SR & SPI_SR_BSY)
    {
        if(W25Q16_TIMEOUT_EXPIRED(start_time, timeout_us))
        {
            LOG_ERROR("SPI RX BSY timeout");
            return W25Q_TIMEOUT_ERROR;
        }
    }

    return W25Q_OK;
}

/**
 * @brief 初始化W25Q16
 * 此函数用于初始化W25Q16（配置CS引脚）
 * @return 无返回值
 */
void W25Q16_Init(void)
{
    W25Q16_DISABLE(); // 默认拉高CS，不选中
    LOG_DEBUG("W25Q16 initialized");
}

/**
 * @brief 等待W25Q16忙状态结束
 * 此函数用于等待W25Q16芯片完成当前操作
 * @param[in] timeout_ms 超时时间（毫秒）
 * @return 执行状态，w25q_status_t类型
 */
w25q_status_t W25Q16_WaitBusy(uint32_t timeout_ms)
{
    uint8_t status_reg1 = 0;
    uint8_t cmd = W25Q16_RD_SR1;
    uint32_t timeout_us = timeout_ms * 1000; 
    uint32_t start_time = DWT->CYCCNT;
    
    W25Q16_ENABLE();
    
    // 发送读状态寄存器命令
    if(W25Q16_SPI_Transmit(&cmd, 1, W25Q16_SPI_TIMEOUT_US) != W25Q_OK)
    {
        W25Q16_DISABLE();
        return W25Q_SPI_COMM_ERROR;
    }
    
    // 循环读取状态寄存器直到 BUSY位(Bit0) 为0
    do
    {
        if(W25Q16_SPI_Receive(&status_reg1, 1, W25Q16_SPI_TIMEOUT_US) != W25Q_OK)
        {
            W25Q16_DISABLE();
            return W25Q_SPI_COMM_ERROR;
        }
        
        if(W25Q16_TIMEOUT_EXPIRED(start_time, timeout_us))
        {
            W25Q16_DISABLE();
            LOG_ERROR("Wait busy timeout after %lu ms", timeout_ms);
            return W25Q_TIMEOUT_ERROR;
        }
        
        // 每次读取后，如果不忙，退出循环；如果忙，需要重新发送指令读取吗？
        // 对于W25Q，保持CS拉低，连续读取Status Reg是可以的，数据会一直输出。
        // 但是这里的逻辑是：发送一次CMD，然后一直在Receive。
        // 当Receive完第一个字节后，SPI时钟停止。此时如果CS依然拉低，
        // 下次Receive时CS依然拉低，Flash会继续输出Status Reg内容。
        // 逻辑是成立的。
        
    } while((status_reg1 & 0x01) != 0);
    
    W25Q16_DISABLE();
    return W25Q_OK;
}

/**
 * @brief 发送写使能命令
 * 此函数用于发送写使能命令，CS拉高后写使能才能生效
 * @return 执行状态，w25q_status_t类型
 */
w25q_status_t W25Q16_WriteEnable(void)
{
    uint8_t cmd = W25Q16_WR_ENABLE;
    w25q_status_t status;

    LOG_DEBUG("Enabling write");

    // 1. 等待芯片空闲
    status = W25Q16_WaitBusy(W25Q16_Wait_Time);
    if(status != W25Q_OK)
    {
        LOG_ERROR("Device busy before write enable");
        return status;
    }

    // 2. 发送写使能指令 0x06
    W25Q16_ENABLE();
    if(W25Q16_SPI_Transmit(&cmd, 1, W25Q16_SPI_TIMEOUT_US) != W25Q_OK)
    {
        W25Q16_DISABLE();
        return W25Q_SPI_COMM_ERROR;
    }
    W25Q16_DISABLE();  // 重要：CS必须拉高，写使能才能生效

    return W25Q_OK;
}

/**
 * @brief 读取JEDEC ID
 * 此函数用于读取W25Q16的JEDEC ID以识别芯片
 * @param[out] manufacturer_id 制造商ID输出
 * @param[out] device_id 设备ID输出
 * @return 执行状态，w25q_status_t类型
 */
w25q_status_t W25Q16_ReadJEDECID(uint8_t *manufacturer_id, uint16_t *device_id)
{
    uint8_t id_buf[3] = {0};
    uint8_t cmd = W25Q16_RD_ID;
    
    ASSERT_NOT_NULL(manufacturer_id);
    ASSERT_NOT_NULL(device_id);
    
    LOG_DEBUG("Reading JEDEC ID");
    
    W25Q16_ENABLE();
    
    // 发送读ID命令
    if(W25Q16_SPI_Transmit(&cmd, 1, W25Q16_SPI_TIMEOUT_US) != W25Q_OK)
    {
        W25Q16_DISABLE();
        return W25Q_SPI_COMM_ERROR;
    }
    
    // 接收3字节ID (Manu_ID, Mem_ID_I, Mem_ID_II)
    if(W25Q16_SPI_Receive(id_buf, 3, W25Q16_SPI_TIMEOUT_US) != W25Q_OK)
    {
        W25Q16_DISABLE();
        return W25Q_SPI_COMM_ERROR;
    }
    
    W25Q16_DISABLE();
    
    *manufacturer_id = id_buf[0];
    *device_id = (id_buf[1] << 8) | id_buf[2];
    
    LOG_DEBUG("Manufacturer ID: 0x%02X, Device ID: 0x%04X", 
              *manufacturer_id, *device_id);
    
    return W25Q_OK;
}

/**
 * @brief 扇区擦除（4KB）
 * 此函数用于擦除W25Q16指定的4KB扇区
 * @param[in] addr 扇区起始地址
 * @return 执行状态，w25q_status_t类型
 */
w25q_status_t W25Q16_SectorErase(uint32_t addr)
{
    w25q_status_t status;
    uint8_t cmd_buf[4] = {0};
    
    if(addr > W25Q16_MAX_ADDR || (addr % W25Q16_SECTOR_SIZE) != 0)
    {
        LOG_ERROR("Invalid sector address: 0x%06X", (unsigned int)addr);
        return W25Q_ADDR_OUT_OF_RANGE;
    }
    
    LOG_DEBUG("Erasing sector at address: 0x%06X", (unsigned int)addr);
    
    status = W25Q16_WriteEnable();
    if(status != W25Q_OK) return status;
    
    W25Q16_ENABLE();
    
    cmd_buf[0] = W25Q16_ERASE_4k;
    cmd_buf[1] = (addr >> 16) & 0xFF;
    cmd_buf[2] = (addr >> 8) & 0xFF;
    cmd_buf[3] = addr & 0xFF;
    
    if(W25Q16_SPI_Transmit(cmd_buf, 4, W25Q16_SPI_TIMEOUT_US) != W25Q_OK)
    {
        W25Q16_DISABLE();
        return W25Q_SPI_COMM_ERROR;
    }
    
    W25Q16_DISABLE();
    
    return W25Q16_WaitBusy(500); // 扇区擦除最大约400ms
}

/**
 * @brief 块擦除（64KB）
 * 此函数用于擦除W25Q16指定的64KB块
 * @param[in] addr 块起始地址
 * @return 执行状态，w25q_status_t类型
 */
w25q_status_t W25Q16_BlockErase64K(uint32_t addr)
{
    w25q_status_t status;
    uint8_t cmd_buf[4] = {0};
    
    if(addr > W25Q16_MAX_ADDR || (addr % W25Q16_BLOCK_SIZE_64K) != 0)
    {
        LOG_ERROR("Invalid block address: 0x%06X", (unsigned int)addr);
        return W25Q_ADDR_OUT_OF_RANGE;
    }
    
    LOG_DEBUG("Erasing 64KB block at address: 0x%06X", (unsigned int)addr);
    
    status = W25Q16_WriteEnable();
    if(status != W25Q_OK) return status;
    
    W25Q16_ENABLE();
    
    cmd_buf[0] = W25Q16_BLOCK_ERASE_64K;
    cmd_buf[1] = (addr >> 16) & 0xFF;
    cmd_buf[2] = (addr >> 8) & 0xFF;
    cmd_buf[3] = addr & 0xFF;
    
    if(W25Q16_SPI_Transmit(cmd_buf, 4, W25Q16_SPI_TIMEOUT_US) != W25Q_OK)
    {
        W25Q16_DISABLE();
        return W25Q_SPI_COMM_ERROR;
    }
    
    W25Q16_DISABLE();
    
    return W25Q16_WaitBusy(2000); // 64KB块擦除最大约2s
}

/**
 * @brief 整片擦除
 * 此函数用于擦除W25Q16整个芯片的数据
 * @return 执行状态，w25q_status_t类型
 */
w25q_status_t W25Q16_ChipErase(void)
{
    w25q_status_t status;
    uint8_t cmd = W25Q16_CHIP_ERASE;
    
    LOG_DEBUG("Starting chip erase...");
    
    status = W25Q16_WriteEnable();
    if(status != W25Q_OK) return status;
    
    W25Q16_ENABLE();
    
    if(W25Q16_SPI_Transmit(&cmd, 1, W25Q16_SPI_TIMEOUT_US) != W25Q_OK)
    {
        W25Q16_DISABLE();
        return W25Q_SPI_COMM_ERROR;
    }
    
    W25Q16_DISABLE();
    
    return W25Q16_WaitBusy(30000); // 整片擦除最大约25s
}

/**
 * @brief 页编程
 * 此函数用于向W25Q16指定地址写入数据（页编程）
 * @param[in] addr 写入起始地址
 * @param[in] pData 待写入数据指针
 * @param[in] len 写入长度
 * @return 执行状态，w25q_status_t类型
 */
w25q_status_t W25Q16_PageProgram(uint32_t addr, const uint8_t *pData, uint16_t len)
{
    w25q_status_t status;
    uint8_t cmd_buf[4] = {0};
    
    if(addr > W25Q16_MAX_ADDR || pData == NULL || len == 0)
    {
        LOG_ERROR("Invalid parameters for page program");
        return W25Q_ERROR;
    }
    
    if(len > W25Q16_PAGE_SIZE)
    {
        LOG_ERROR("Data length too long: %d > %d", len, W25Q16_PAGE_SIZE);
        return W25Q_DATA_LEN_ERROR;
    }
    
    // 跨页检查：页内偏移 + 长度 > 页大小
    if((addr & 0xFF) + len > W25Q16_PAGE_SIZE)
    {
        LOG_ERROR("Cross-page programming not allowed (Addr:0x%06X, Len:%d)", (unsigned int)addr, len);
        return W25Q_DATA_LEN_ERROR;
    }
    
    LOG_DEBUG("Programming page at address: 0x%06X, length: %d", (unsigned int)addr, len);
    
    status = W25Q16_WriteEnable();
    if(status != W25Q_OK) return status;
    
    W25Q16_ENABLE();
    
    cmd_buf[0] = W25Q16_PAGE_PROG;
    cmd_buf[1] = (addr >> 16) & 0xFF;
    cmd_buf[2] = (addr >> 8) & 0xFF;
    cmd_buf[3] = addr & 0xFF;
    
    if(W25Q16_SPI_Transmit(cmd_buf, 4, W25Q16_SPI_TIMEOUT_US) != W25Q_OK)
    {
        W25Q16_DISABLE();
        return W25Q_SPI_COMM_ERROR;
    }
    
    // 发送数据 (pData为const uint8_t*，直接传递)
    if(W25Q16_SPI_Transmit(pData, len, W25Q16_LONG_TIMEOUT_US) != W25Q_OK)
    {
        W25Q16_DISABLE();
        return W25Q_SPI_COMM_ERROR;
    }
    
    W25Q16_DISABLE();
    
    return W25Q16_WaitBusy(10); // 页编程最大约3ms
}

/**
 * @brief 读数据
 * 此函数用于从W25Q16指定地址读取数据
 * @param[in] addr 读取起始地址
 * @param[out] pData 接收数据缓冲区指针
 * @param[in] len 读取长度
 * @return 执行状态，w25q_status_t类型
 */
w25q_status_t W25Q16_ReadData(uint32_t addr, uint8_t *pData, uint32_t len)
{
    uint8_t cmd_buf[4] = {0};
    
    if(addr > W25Q16_MAX_ADDR || pData == NULL || len == 0)
    {
        LOG_ERROR("Invalid parameters for read data");
        return W25Q_ERROR;
    }
    
    if((addr + len - 1) > W25Q16_MAX_ADDR)
    {
        LOG_ERROR("Address out of range: 0x%06X + %lu", (unsigned int)addr, len);
        return W25Q_ADDR_OUT_OF_RANGE;
    }
    
    LOG_DEBUG("Reading data from address: 0x%06X, length: %lu", (unsigned int)addr, len);
    
    W25Q16_ENABLE();
    
    cmd_buf[0] = W25Q16_RD_DATA;
    cmd_buf[1] = (addr >> 16) & 0xFF;
    cmd_buf[2] = (addr >> 8) & 0xFF;
    cmd_buf[3] = addr & 0xFF;
    
    if(W25Q16_SPI_Transmit(cmd_buf, 4, W25Q16_SPI_TIMEOUT_US) != W25Q_OK)
    {
        W25Q16_DISABLE();
        return W25Q_SPI_COMM_ERROR;
    }
    
    if(W25Q16_SPI_Receive(pData, len, W25Q16_LONG_TIMEOUT_US) != W25Q_OK)
    {
        W25Q16_DISABLE();
        return W25Q_SPI_COMM_ERROR;
    }
    
    W25Q16_DISABLE();
    
    LOG_DEBUG("Read data completed");
    return W25Q_OK;
}

/**
 * @brief W25Q16测试函数
 * 此函数用于测试W25Q16芯片的基本功能和识别，并进行读写验证
 * @return 无返回值
 */
void W25Q16_Test(void)
{
    w25q_status_t status;
    uint8_t manu_id = 0;
    uint16_t dev_id = 0;

    printf("\r\n=========== W25Q16 Flash Memory Test ===========\r\n");

    // 1. SPI状态检查
    printf("[1] Checking SPI status...\r\n");
    if (LL_SPI_IsEnabled(SPI1)) {
        printf("    SPI1 is ENABLED.\r\n");
    } else {
        printf("    SPI1 is DISABLED.\r\n");
    }

    // 2. 初始化
    W25Q16_Init();
    printf("[2] W25Q16 Initialized\r\n");

    // 3. 读取JEDEC ID验证芯片
    status = W25Q16_ReadJEDECID(&manu_id, &dev_id);
    if(status == W25Q_OK)
    {
        printf("[3] JEDEC ID: Manufacturer=0x%02X, Device=0x%04X\r\n",
               manu_id, dev_id);

        if(manu_id == W25Q16_MANUFACTURER_ID && dev_id == W25Q16_DEVICE_ID)
        {
            printf("    Chip identification: PASSED\r\n");

            // 4. 测试擦除功能（使用最后一个扇区，避免影响用户数据）
            #define TEST_SECTOR_ADDR    0x1FF000  // 最后一个扇区地址
            #define TEST_DATA_SIZE      256       // 测试数据大小

            uint8_t write_data[TEST_DATA_SIZE];
            uint8_t read_data[TEST_DATA_SIZE];

            // 生成测试数据
            for(uint16_t i = 0; i < TEST_DATA_SIZE; i++)
            {
                write_data[i] = (uint8_t)(i ^ 0xAA);  // 使用异或模式生成数据
            }

            printf("[4] Erasing test sector (0x%06X)...\r\n", TEST_SECTOR_ADDR);
            status = W25Q16_SectorErase(TEST_SECTOR_ADDR);
            if(status == W25Q_OK)
            {
                printf("    Sector erase: PASSED\r\n");

                // 5. 验证擦除后的数据为0xFF
                printf("[5] Verifying erase (all 0xFF)...\r\n");
                status = W25Q16_ReadData(TEST_SECTOR_ADDR, read_data, TEST_DATA_SIZE);
                if(status == W25Q_OK)
                {
                    bool erase_ok = true;
                    for(uint16_t i = 0; i < TEST_DATA_SIZE; i++)
                    {
                        if(read_data[i] != 0xFF)
                        {
                            erase_ok = false;
                            break;
                        }
                    }

                    if(erase_ok)
                    {
                        printf("    Erase verification: PASSED\r\n");

                        // 6. 测试写入功能
                        printf("[6] Writing test data...\r\n");
                        status = W25Q16_PageProgram(TEST_SECTOR_ADDR, write_data, TEST_DATA_SIZE);
                        if(status == W25Q_OK)
                        {
                            printf("    Write operation: PASSED\r\n");

                            // 7. 测试读取功能并验证数据
                            printf("[7] Reading back data for verification...\r\n");
                            status = W25Q16_ReadData(TEST_SECTOR_ADDR, read_data, TEST_DATA_SIZE);
                            if(status == W25Q_OK)
                            {
                                bool write_ok = true;
                                uint16_t error_count = 0;

                                for(uint16_t i = 0; i < TEST_DATA_SIZE; i++)
                                {
                                    if(read_data[i] != write_data[i])
                                    {
                                        error_count++;
                                        write_ok = false;
                                    }
                                }

                                if(write_ok)
                                {
                                    printf("    Read/Write verification: PASSED\r\n");

                                    // 8. 测试状态寄存器读取
                                    printf("[8] Testing status register...\r\n");
                                    status = W25Q16_WaitBusy(100);
                                    if(status == W25Q_OK)
                                    {
                                        uint8_t cmd = W25Q16_RD_SR1;
                                        uint8_t status_reg = 0;

                                        W25Q16_ENABLE();
                                        if(W25Q16_SPI_Transmit(&cmd, 1, W25Q16_SPI_TIMEOUT_US) == W25Q_OK &&
                                           W25Q16_SPI_Receive(&status_reg, 1, W25Q16_SPI_TIMEOUT_US) == W25Q_OK)
                                        {
                                            printf("    Status Register 1: 0x%02X\r\n", status_reg);
                                            printf("      BUSY: %d, WEL: %d\r\n",
                                                   (status_reg & 0x01), (status_reg >> 1) & 0x01);
                                        }
                                        W25Q16_DISABLE();
                                    }

                                    // 最终测试结果
                                    printf("\r\n=========== TEST RESULT ===========\r\n");
                                    printf("W25Q16 FULL TEST: PASSED! \r\n");
                                    printf("Manufacturer ID: 0x%02X, Device ID: 0x%04X\r\n",
                                           manu_id, dev_id);
                                    printf("Read/Write/Erase operations: All OK\r\n");
                                    printf("====================================\r\n\r\n");
                                }
                                else
                                {
                                    printf("    Read/Write verification: FAILED (%d bytes mismatch)\r\n", error_count);
                                    printf("\r\n=========== TEST RESULT ===========\r\n");
                                    printf("W25Q16 TEST: FAILED - Data mismatch error\r\n");
                                    printf("====================================\r\n\r\n");
                                }
                            }
                            else
                            {
                                printf("    Read operation: FAILED (Status: %d)\r\n", status);
                                printf("\r\n=========== TEST RESULT ===========\r\n");
                                printf("W25Q16 TEST: FAILED - Read error\r\n");
                                printf("====================================\r\n\r\n");
                            }
                        }
                        else
                        {
                            printf("    Write operation: FAILED (Status: %d)\r\n", status);
                            printf("\r\n=========== TEST RESULT ===========\r\n");
                            printf("W25Q16 TEST: FAILED - Write error\r\n");
                            printf("====================================\r\n\r\n");
                        }
                    }
                    else
                    {
                        printf("    Erase verification: FAILED (not all 0xFF)\r\n");
                        printf("\r\n=========== TEST RESULT ===========\r\n");
                        printf("W25Q16 TEST: FAILED - Erase verification error\r\n");
                        printf("====================================\r\n\r\n");
                    }
                }
                else
                {
                    printf("    Read after erase: FAILED (Status: %d)\r\n", status);
                    printf("\r\n=========== TEST RESULT ===========\r\n");
                    printf("W25Q16 TEST: FAILED - Read error\r\n");
                    printf("====================================\r\n\r\n");
                }
            }
            else
            {
                printf("    Sector erase: FAILED (Status: %d)\r\n", status);
                printf("\r\n=========== TEST RESULT ===========\r\n");
                printf("W25Q16 TEST: FAILED - Erase error\r\n");
                printf("====================================\r\n\r\n");
            }
        }
        else
        {
            printf("    Chip identification: FAILED\r\n");
            printf("    Expected: 0x%02X 0x%04X\r\n",
                   W25Q16_MANUFACTURER_ID, W25Q16_DEVICE_ID);
            printf("\r\n=========== TEST RESULT ===========\r\n");
            printf("W25Q16 TEST: FAILED - ID mismatch\r\n");
            printf("====================================\r\n\r\n");
        }
    }
    else
    {
        printf("[3] JEDEC ID read: FAILED (Status: %d)\r\n", status);
        printf("\r\n=========== TEST RESULT ===========\r\n");
        printf("W25Q16 TEST: FAILED - Communication error\r\n");
        printf("====================================\r\n\r\n");
    }
}
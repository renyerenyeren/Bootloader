//
// Created by redmiX on 2025/12/25.
//

#ifndef BOOTLOADER_W25Q16_H
#define BOOTLOADER_W25Q16_H

//******************************** Includes *********************************//
#include <stdint.h>
//******************************** Includes *********************************//
//---------------------------------------------------------------------------//
//******************************** Defines **********************************//
/** W25Q16指令集 */
#define W25Q16_PAGE_PROG          (0x02) //页编程指令
#define W25Q16_RD_DATA            (0x03) //读数据指令
#define W25Q16_RD_SR1             (0x05) //读状态寄存器 1 指令 return是否忙、写保护是否开启
#define W25Q16_WR_ENABLE          (0x06) //写使能指令
#define W25Q16_ERASE_4k           (0x20) //扇区擦除指令(4KB)
#define W25Q16_BLOCK_ERASE_64K    (0xD8) //块擦除（64KB）
#define W25Q16_CHIP_ERASE         (0xC7) //整片擦除（约20s）
#define W25Q16_RD_ID              (0x9F) //读 ID 指令
/** W25Q16参数表 */
#define W25Q16_PAGE_SIZE       256     // 页大小（字节） - 数据手册第5页：256-bytes per page
#define W25Q16_SECTOR_SIZE     4096    // 扇区大小（4KB） - 数据手册第5页：4KB sector erase
#define W25Q16_BLOCK_SIZE_64K  65536   // 块大小（64KB） - 数据手册第5页：64KB block erase
#define W25Q16_TOTAL_SIZE      0x200000 // 总容量（2MB = 2 * 1024 * 1024） - 数据手册第5页：16M-bit / 2M-byte
#define W25Q16_MAX_ADDR        (W25Q16_TOTAL_SIZE - 1) // 最大地址（0x1FFFFF）
/** W25Q16硬件参数 */
#define W25Q16_SPI          SPI1
#define W25Q16_CS_Pin       LL_GPIO_PIN_0
#define W25Q16_CS_GPIO_Port GPIOB
#define W25Q16_Wait_Time    200
/** W25Q16设备ID */
#define W25Q16_MANUFACTURER_ID 0xEF    // 华邦制造商ID
#define W25Q16_DEVICE_ID       0x4015  // W25Q16设备ID（根据数据手册）
//******************************** Defines **********************************//
//---------------------------------------------------------------------------//
//******************************** Typedefs *********************************//
/**
 * @brief W25Q16 Flash操作状态返回码枚举
 * @enum w25q_status_t
 */
typedef enum : uint8_t {
    W25Q_OK                 = 0,  // 操作成功
    W25Q_ERROR              = 1,  // 一般性错误
    W25Q_ADDR_OUT_OF_RANGE  = 2,  // 地址超出范围
    W25Q_DATA_LEN_ERROR     = 3,  // 数据长度错误
    W25Q_SPI_COMM_ERROR     = 4,  // SPI通信错误
    W25Q_TIMEOUT_ERROR      = 5   // 操作超时错误
} w25q_status_t;

/**
 * @brief W25Q16 Flash存储器分区类型枚举
 * @enum w25q16_part_t
 */
typedef enum : uint8_t {
    FIRMWARE_OTA,         // OTA升级固件分区
    FIRMWARE_1,           // 第一个固件分区
    FIRMWARE_2,           // 第二个固件分区
    APP_ASSET,            // 应用资源分区
    W25Q16_PART_NUM       // 分区总数
} w25q16_part_t;
//******************************** Typedefs *********************************//
//---------------------------------------------------------------------------//
//**************************** Interface Structs ****************************//
//**************************** Interface Structs ****************************//
//---------------------------------------------------------------------------//
//******************************** Classes **********************************//
//******************************** Classes **********************************//
//---------------------------------------------------------------------------//
//**************************** Extern Variables *****************************//
extern uint32_t w25q16_part_addr_base[W25Q16_PART_NUM];
extern uint32_t w25q16_part_size[W25Q16_PART_NUM];
//**************************** Extern Variables *****************************//
//---------------------------------------------------------------------------//
//******************************** 函数声明 ***********************************//
// 初始化（配置CS引脚+绑定SPI句柄）
void W25Q16_Init(void);
// 读JEDEC ID（验证通信）
w25q_status_t W25Q16_ReadJEDECID(uint8_t *manufacturer_id, uint16_t *device_id);
// 写使能（编程/擦除前必须调用）
w25q_status_t W25Q16_WriteEnable(void);
// 等待忙状态结束（擦除/编程后调用）
w25q_status_t W25Q16_WaitBusy(uint32_t timeout_ms);
// 扇区擦除（4KB，地址需4KB对齐）
w25q_status_t W25Q16_SectorErase(uint32_t addr);
// 块擦除（64KB，地址需64KB对齐）
w25q_status_t W25Q16_BlockErase64K(uint32_t addr);
// 整片擦除（耗时较长）
w25q_status_t W25Q16_ChipErase(void);
// 页编程（单次最多256字节，地址需在同一页）
w25q_status_t W25Q16_PageProgram(uint32_t addr, const uint8_t *pData, uint16_t len);
// 读数据（支持任意长度连续读取）
w25q_status_t W25Q16_ReadData(uint32_t addr, uint8_t *pData, uint32_t len);
void W25Q16_Test(void);
//******************************** 函数声明 ***********************************//

#endif //BOOTLOADER_W25Q16_H
//
// Created by redmiX on 2025/12/30.
//

//******************************** Includes *********************************//
#include "OTA_Manager.h"
#include "Xmodem.h"
#include "Storage_Interface.h"
#include "W25Q16_handler.h"
#include "AT24C02_handler.h"
#include "internal_flash.h"
#include "UART_PRC.h"
#include "DWT_delay.h"
#include <stdio.h>
#include "stm32f4xx.h"
//******************************** Includes *********************************//
//---------------------------------------------------------------------------//
//******************************** Defines **********************************//
#define OTA_INFO_FLAG_T   0x11223344    // OTA标志：需要更新A区
#define UPDATA_A_FLAG     0x00000001    // 状态标志：允许更新A区
#define IAP_DOWNLOAD_FIRM 0x00000002    // IAP状态：下载固件
#define IAP_LOAD_FIRM     0x00000004    // IAP状态：加载固件
//******************************** Defines **********************************//
//---------------------------------------------------------------------------//
//******************************** Macros ***********************************//
//******************************** Macros ***********************************//
//---------------------------------------------------------------------------//
//***************************** 内部辅助函数声明 *******************************//
// 从外部Flash加载固件到内部Flash
uint8_t load_firmware(storage_part_t storage_part);
// 分区选择菜单
uint8_t download_firmware_option(void);
uint8_t load_firmware_option(void);
void bootloader_command(void);
//***************************** 内部辅助函数声明 *******************************//
//---------------------------------------------------------------------------//
//******************************** Variables ********************************//
OTA_Updata OTA_UpBuf = {0};    // OTA更新用结构体
uint32_t BootStatusFlag = 0;     // 全局状态标志位
//******************************** Variables ********************************//
//---------------------------------------------------------------------------//
//******************************** Functions *********************************/

/**
 * @brief 检测是否进入Bootloader命令行模式
 * @param timeout 超时时间（单位：10ms）
 * @return 0-检测到字符'w'进入命令行，1-超时或未检测到
 */
uint8_t bootloader_uart_enter(uint32_t timeout)
{
    uart_rx_frame_t frame;
    uint32_t count = 0;
    
    printf("enter cmd\r\n");
    
    while (count < timeout)
    {
        if (0 == uart1_rx_frame_dequeue(&frame))
        {
            // 检查是否收到'w'字符
            if (frame.end == frame.start && uart1_rx_cb.data_buf[frame.start] == 'w')
            {
                printf("进入Bootloader命令行\r\n");
                return 0;
            }
        }
        DWT_Delay_ms(10);
        count++;
    }
    
    printf("超时，直接跳转到APP\r\n");
    return 1;
}

/**
 * @brief Bootloader命令行菜单
 */
void bootloader_command(void)
{
    while (1)
    {
        printf("\r\n-----输入[x]选择对应选项-----\r\n");
        printf("->[a]:退出并执行A区\r\n");
        printf("->[b]:下载固件到外部flash\r\n");
        printf("->[c]:加载固件到片上flash\r\n");
        printf("->[d]:擦除片上FLASH的APP区\r\n");
        printf("->[e]:Restart\r\n");
        
        // 等待用户输入
        uart_rx_frame_t frame;
        while (1 == uart1_rx_frame_dequeue(&frame))
        {
            DWT_Delay_ms(10);
        }
        
        if (frame.end == frame.start)
        {
            char cmd = uart1_rx_cb.data_buf[frame.start];
            switch (cmd)
            {
                case 'a':
                    BootStatusFlag |= UPDATA_A_FLAG;
                    printf("退出命令行，准备跳转到A区\r\n");
                    return;
                    
                case 'b':
                    BootStatusFlag |= IAP_DOWNLOAD_FIRM;
                    printf("退出命令行，准备下载固件\r\n");
                    return;
                    
                case 'c':
                    BootStatusFlag |= IAP_LOAD_FIRM;
                    printf("退出命令行，准备加载固件\r\n");
                    return;
                    
                case 'd':
                    printf("擦除片上Flash的APP区\r\n");
                    flash_parta_erase();
                    break;
                    
                case 'e':
                    printf("重启系统\r\n");
                    NVIC_SystemReset();
                    
                default:
                    printf("无效命令，请重新输入\r\n");
                    break;
            }
        }
    }
}

/**
 * @brief 下载固件分区选择
 * @return 0-成功，1-失败
 */
uint8_t download_firmware_option(void)
{
    while (1)
    {
        printf("\r\n-----输入[x]选择下载到对应分区-----\r\n");
        printf("->[a]:退出\r\n");
        printf("->[b]:FIRMWARE_OTA\r\n");
        printf("->[c]:FIRMWARE_1\r\n");
        printf("->[d]:FIRMWARE_2\r\n");
        printf("->[e]:APP_ASSET\r\n");
        
        // 等待用户输入
        uart_rx_frame_t frame;
        while (1 == uart1_rx_frame_dequeue(&frame))
        {
            DWT_Delay_ms(10);
        }
        
        if (frame.end == frame.start)
        {
            char cmd = uart1_rx_cb.data_buf[frame.start];
            switch (cmd)
            {
                case 'a':
                    return 0;
                    
                case 'b':
                    printf("开始下载到FIRMWARE_OTA分区\r\n");
                    return xmodem_receive_data(STORAGE_FIRMWARE_OTA, &OTA_UpBuf.xmodem_ctx);
                    
                case 'c':
                    printf("开始下载到FIRMWARE_1分区\r\n");
                    return xmodem_receive_data(STORAGE_FIRMWARE_1, &OTA_UpBuf.xmodem_ctx);
                    
                case 'd':
                    printf("开始下载到FIRMWARE_2分区\r\n");
                    return xmodem_receive_data(STORAGE_FIRMWARE_2, &OTA_UpBuf.xmodem_ctx);
                    
                case 'e':
                    printf("开始下载到APP_ASSET分区\r\n");
                    return xmodem_receive_data(STORAGE_APP_ASSET, &OTA_UpBuf.xmodem_ctx);
                    
                default:
                    printf("无效命令，请重新输入\r\n");
                    break;
            }
        }
    }
}

/**
 * @brief 加载固件分区选择
 * @return 0-成功，1-失败
 */
uint8_t load_firmware_option(void)
{
    while (1)
    {
        printf("\r\n-----输入[x]选择加载对应分区的固件-----\r\n");
        printf("->[a]:退出\r\n");
        printf("->[b]:FIRMWARE_OTA分区\r\n");
        printf("->[c]:FIRMWARE_1分区\r\n");
        printf("->[d]:FIRMWARE_2分区\r\n");
        printf("->[e]:APP_ASSET分区\r\n");
        
        // 等待用户输入
        uart_rx_frame_t frame;
        while (1 == uart1_rx_frame_dequeue(&frame))
        {
            DWT_Delay_ms(10);
        }
        
        if (frame.end == frame.start)
        {
            char cmd = uart1_rx_cb.data_buf[frame.start];
            switch (cmd)
            {
                case 'a':
                    return 0;
                    
                case 'b':
                    return load_firmware(STORAGE_FIRMWARE_OTA);
                    
                case 'c':
                    return load_firmware(STORAGE_FIRMWARE_1);
                    
                case 'd':
                    return load_firmware(STORAGE_FIRMWARE_2);
                    
                case 'e':
                    return load_firmware(STORAGE_APP_ASSET);
                    
                default:
                    printf("无效命令，请重新输入\r\n");
                    break;
            }
        }
    }
}

/**
 * @brief 从外部Flash加载固件到内部Flash
 * @param storage_part 源分区类型
 * @return 0-成功，1-失败
 */
uint8_t load_firmware(storage_part_t storage_part)
{
    uint32_t firmware_size;
    uint32_t addr;
    uint32_t internal_addr = 0x08010000; // APP区基地址
    
    // 1. 从EEPROM读取固件大小
    firmware_size = at24c02_content.w25q16_firmware_size[storage_part];
    
    printf("准备加载固件，大小: %u bytes\r\n", (unsigned int)firmware_size);
    
    // 2. 验证固件大小
    if (firmware_size == 0 || (firmware_size % 4) != 0)
    {
        printf("错误：固件大小无效\r\n");
        return 1;
    }
    
    // 3. 擦除内部Flash APP区
    printf("擦除内部Flash APP区\r\n");
    if (flash_parta_erase() != 0)
    {
        printf("错误：擦除Flash失败\r\n");
        BootStatusFlag &= ~UPDATA_A_FLAG;
        return 1;
    }
    
    // 4. 从外部Flash读取并写入内部Flash（64KB块）
    addr = storage_get_part_addr(storage_part);
    
    uint32_t remaining = firmware_size;
    uint32_t block_size = 65536; // 64KB
    
    while (remaining > 0)
    {
        uint32_t read_size = (remaining > block_size) ? block_size : remaining;
        
        printf("从0x%08X读取%u字节\r\n", (unsigned int)addr, (unsigned int)read_size);
        
        // 从W25Q16读取
        w25q_status_t status = W25Q16_ReadData(addr, OTA_UpBuf.update_buffer, read_size);
        if (status != W25Q_OK)
        {
            printf("错误：读取W25Q16失败\r\n");
            return 1;
        }
        
        // 写入内部Flash
        for (uint32_t i = 0; i < read_size; i += 4)
        {
            uint8_t flash_status = flash_program_word(internal_addr, 
                                              (const uint32_t*)&OTA_UpBuf.update_buffer[i], 
                                              1);
            if (flash_status != 0)
            {
                printf("错误：写入Flash失败\r\n");
                return 1;
            }
            internal_addr += 4;
        }
        
        addr += read_size;
        remaining -= read_size;
    }
    
    printf("固件已加载完成，准备重启\r\n");
    DWT_Delay_ms(1000);
    NVIC_SystemReset();
    
    return 0;
}

/**
 * @brief OTA标志检测和跳转
 */
void bootloader_branch(void)
{
    // 检查OTA标志
    if (at24c02_content.ota_flag == OTA_INFO_FLAG_T)
    {
        printf("检测到OTA更新标志，准备从OTA分区更新A区\r\n");
        BootStatusFlag |= UPDATA_A_FLAG;
        
        // 从OTA分区加载固件
        if (load_firmware(STORAGE_FIRMWARE_OTA) == 0)
        {
            printf("OTA更新成功，跳转到APP\r\n");
            // TODO: 实现跳转到APP函数
            // load_flash_a(0x08010000);
        }
    }
    else
    {
        printf("无OTA更新标志，直接跳转到APP\r\n");
        // TODO: 实现跳转到APP函数
        // load_flash_a(0x08010000);
    }
}

/**
 * @brief OTA管理器主函数
 */
void ota_manager_main(void)
{
    uint8_t uart_mode = 0;
    
    // 初始化
    AT24C02_GetContent();
    printf("Init Success\r\n");
    
    // 检测是否进入命令行
    if (bootloader_uart_enter(300) == 0)
    {
        uart_mode = 1;
    }
    
    // 主循环
    while (1)
    {
        if (uart_mode == 1)
        {
            // 命令行模式
            if (BootStatusFlag == 0)
            {
                printf("Enter BootLoader\r\n");
                bootloader_command();
                DWT_Delay_ms(1000);
            }
            else if (BootStatusFlag & UPDATA_A_FLAG)
            {
                BootStatusFlag &= ~UPDATA_A_FLAG;
                printf("跳转A区\r\n");
                uart_mode = 99;
                // TODO: 跳转到APP
                // load_flash_a(0x08010000);
            }
            else if (BootStatusFlag & IAP_DOWNLOAD_FIRM)
            {
                BootStatusFlag &= ~IAP_DOWNLOAD_FIRM;
                if (download_firmware_option() != 0)
                {
                    printf("下载失败\r\n");
                    uart_mode = 1;
                }
                else
                {
                    uart_mode = 0;
                }
            }
            else if (BootStatusFlag & IAP_LOAD_FIRM)
            {
                BootStatusFlag &= ~IAP_LOAD_FIRM;
                if (load_firmware_option() != 0)
                {
                    printf("加载失败\r\n");
                    uart_mode = 1;
                }
                else
                {
                    uart_mode = 0;
                }
            }
        }
        else
        {
            // 直接跳转模式
            printf("jump to APP\r\n");
            uart_mode = 103;
            bootloader_branch();
        }
    }
}
//******************************** Functions *********************************/

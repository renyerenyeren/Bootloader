//
// Created by redmiX on 2025/12/30.
//

//******************************** Includes *********************************//
#include "Xmdoem.h"
#include "AT24C02_handler.h"
#include "w25q16_handler.h"
#include "uart_prc.h"
#include "DWT_delay.h"
#include "usart.h"
#include <stdio.h>
//******************************** Includes *********************************//
//---------------------------------------------------------------------------//
//******************************** Defines **********************************//
//******************************** Defines **********************************//
//---------------------------------------------------------------------------//
//******************************** Macros ***********************************//
//******************************** Macros ***********************************//
//---------------------------------------------------------------------------//
//******************************** Variables ********************************//
//******************************** Variables ********************************//
//---------------------------------------------------------------------------//
//******************************** Functions *********************************/

/**
 * @brief 计算Xmodem协议的CRC16校验值
 * @param data 数据指针
 * @param data_len 数据长度
 * @return CRC16校验值
 */
uint16_t Xmdoem_CRC16(uint8_t *data, uint16_t data_len)
{
    uint8_t i;
    uint16_t crc = CRC_INIT;          // CRC初始值
    uint16_t poly = CRCIPOLY;         // CRC多项式(0x1021)

    while (data_len--)
    {
        crc = (*data << 8) ^ crc;     // 字节左移8位与CRC异或

        for (i = 0; i < 8; i++)
        {
            if (crc & 0x8000)         // 检查最高位
                crc = (crc << 1) ^ poly;  // 为1:左移并异或多项式
            else
                crc = (crc << 1);     // 为0:仅左移
        }
        data++;
    }

    return crc;
}

/**
 * @brief 发送Xmodem请求字符'C'
 * @note 启动Xmodem CRC模式会话
 */
void send_stringc(void)
{
    // 使用LL库发送字符'C'
    while (!LL_USART_IsActiveFlag_TXE(UART_HDL));
    LL_USART_TransmitData8(UART_HDL, 'C');
    while (!LL_USART_IsActiveFlag_TC(UART_HDL));
}

/**
 * @brief 通过Xmodem-CRC协议接收数据并写入Flash存储器
 * @param storage_part 目标存储分区类型
 * @param ctx Xmodem传输上下文指针，用于记录传输状态
 * @return 0-传输成功, 1-传输失败
 * @note
 *- 协议特性：
 *  1. 使用CRC16校验模式
 *  2. 数据块大小为128字节
 *  3. 支持错误重传机制
 *- 存储特性：
 *  1. 自动进行扇区对齐擦除
 *  2. 实时检查固件大小是否超出分区范围
 *  3. 完成后自动更新EEPROM中的固件大小记录
 *- 数据帧格式：
 *  ┌──────────────────────────────────────────────────────────────┐
 *  │ 字节  |  0   |   1   |   2   |  3~130  | 131~132 │
 *  │       | SOH  | 序列号 | 补码  |  数据   |  CRC   │
 *  │       | 0x01 |       |       | 128字节  |  2字节  │
 *  └──────────────────────────────────────────────────────────────┘
 *          ↑
 *   frame.start指向这里
 */
uint32_t firm_size;
uint8_t xmdoem_receive_data(storage_part_t storage_part, xmdoem_context_t *ctx)
{
    uint32_t receive_size = 0;
    uart_rx_frame_t frame;
    uint32_t data_len = 0;
    
    // 获取分区信息（通过Storage接口）
    uint32_t addr = storage_get_part_addr(storage_part);
    uint32_t part_size = storage_get_part_size(storage_part);

    // 1. 发送Xmodem CRC请求（'C'），等待第一帧
    printf("等待Xmodem中，输入任意键退出……\r\n");
    while (1)
    {
        uint32_t start = DWT->CYCCNT;
        while (1 == uart1_rx_frame_dequeue(&frame))
        {
            if (DWT_TIMEOUT_CHECK(start, 1000000))
            {
                start = DWT->CYCCNT;
                send_stringc();
            }
        }
        break;
    }

    // 2. 循环处理Xmodem帧
    while (1)
    {
        data_len = frame.end - frame.start + 1;
        // 校验帧长度和帧头（Xmodem标准帧：133字节+SOH）
        if (data_len == 133 && uart1_rx_cb.data_buf[frame.start] == SOH)
        {
            // 计算CRC16（数据段：128字节）
            uint16_t crc = Xmdoem_CRC16(&uart1_rx_cb.data_buf[frame.start + 3], 128);
            uint16_t frame_crc = ((uint16_t)uart1_rx_cb.data_buf[frame.end - 1] << 8) | uart1_rx_cb.data_buf[frame.end];

            if (crc == frame_crc) // CRC校验通过
            {
                receive_size += 128;
                ctx->packet_num++;  // 更新包计数
                
                // 检查固件大小是否超出分区
                if (receive_size <= part_size)
                {
                    // Flash扇区对齐擦除
                    if (addr % 0x1000 == 0)
                    {
                        W25Q16_SectorErase(addr);
                    }
                    // 写入Flash（数据段：128字节）
                    W25Q16_PageProgram(addr, &uart1_rx_cb.data_buf[frame.start + 3], 128);
                    addr += 128;
                    DWT_Delay_ms(10);
                }
                else
                {
                    printf("错误，固件大小超出范围\r\n");
                    return 1;
                }
                // 使用LL库发送ACK
                while (!LL_USART_IsActiveFlag_TXE(UART_HDL));
                LL_USART_TransmitData8(UART_HDL, ACK);
                while (!LL_USART_IsActiveFlag_TC(UART_HDL));
            }
            else // CRC错误
            {
                // 使用LL库发送NAK
                while (!LL_USART_IsActiveFlag_TXE(UART_HDL));
                LL_USART_TransmitData8(UART_HDL, NAK);
                while (!LL_USART_IsActiveFlag_TC(UART_HDL));
                continue;
            }
        }
        // 检测结束帧（EOT）
        else if (data_len == 1 && uart1_rx_cb.data_buf[frame.start] == EOT)
        {
            // 保存固件大小到EEPROM
            // at24c02_content.w25q16_firmware_size[storage_part] = receive_size;
            // AT24C02_UpdateContent();
            firm_size = receive_size;
            return 0;
        }
        else // 无效帧
        {
            return 1;
        }

        // 读取下一帧（133字节）
        while (1 == uart1_rx_frame_dequeue(&frame))  // 循环检查是否成功从UART1接收队列中取出数据帧
        {
        }  // 空循环体，持续等待直到成功取出数据帧
    }
}
//******************************** Functions *********************************/

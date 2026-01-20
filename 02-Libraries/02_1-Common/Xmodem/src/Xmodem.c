//
// Created by redmiX on 2025/12/30.
//

//******************************** Includes *********************************//
#include "Xmodem.h"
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
uint16_t Xmodem_CRC16(uint8_t *data, uint16_t data_len)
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
 * @param timer 超时计数器阈值
 * @param ctx Xmodem上下文指针
 */
void send_stringc(uint16_t timer, xmodem_context_t *ctx)
{
    if (ctx->timer >= timer)
    {
        DWT_Delay_ms(500);
        // 使用LL库发送字符'C'
        while (!LL_USART_IsActiveFlag_TXE(UART_HDL));
        LL_USART_TransmitData8(UART_HDL, 'C');
        while (!LL_USART_IsActiveFlag_TC(UART_HDL));
    }
    ctx->timer++;
}

/**
 * @brief 通过Xmodem协议接收数据并写入Flash
 * @param storage_part 目标分区类型
 * @param ctx Xmodem上下文指针
 * @return 0-成功, 1-失败
 * @note 此函数会调用Flash操作和UART通信函数
 */
uint8_t xmodem_receive_data(storage_part_t storage_part, xmodem_context_t *ctx)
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
        send_stringc(10, ctx);
        if (0 == uart1_rx_frame_dequeue(&frame))
        {
            break;
        }
        DWT_Delay_ms(1000);
    }

    // 2. 循环处理Xmodem帧
    while (1)
    {
        data_len = frame.end - frame.start + 1;
        // 校验帧长度和帧头（Xmodem标准帧：133字节+SOH）
        if (data_len == 133 && uart1_rx_cb.data_buf[frame.start] == SOH)
        {
            // 计算CRC16（数据段：128字节）
            uint16_t crc = Xmodem_CRC16(&uart1_rx_cb.data_buf[frame.start + 3], 128);
            uint16_t frame_crc = ((uint16_t)uart1_rx_cb.data_buf[frame.end - 1] << 8) | uart1_rx_cb.data_buf[frame.end];

            if (crc == frame_crc) // CRC校验通过
            {
                receive_size += 128;
                ctx->packet_num++;  // 更新包计数
                
                // 检查固件大小是否超出分区
                if (receive_size <= part_size)
                {
                    // Flash扇区对齐擦除
                    if (addr % 0x1000 == 0) {
                        W25Q16_SectorErase(addr);
                    }
                    // 写入Flash（数据段：128字节）
                    W25Q16_PageProgram(addr, &uart1_rx_cb.data_buf[frame.start + 3], 128);
                    addr += 128;
                }
                else
                {
                    printf("错误，固件大小超出范围\r\n");
                    return 1;
                }
                // 使用LL库发送ACK
                while (!LL_USART_IsActiveFlag_TXE(UART_HDL));
                LL_USART_TransmitData8(UART_HDL, 0x06);
                while (!LL_USART_IsActiveFlag_TC(UART_HDL));
            }
            else // CRC错误
            {
                // 使用LL库发送NAK
                while (!LL_USART_IsActiveFlag_TXE(UART_HDL));
                LL_USART_TransmitData8(UART_HDL, 0x15);
                while (!LL_USART_IsActiveFlag_TC(UART_HDL));
                continue;
            }
        }
        // 检测结束帧（EOT）
        else if (data_len == 1 && uart1_rx_cb.data_buf[frame.start] == EOT)
        {
            // 保存固件大小到EEPROM
            at24c02_content.w25q16_firmware_size[storage_part] = receive_size;
            AT24C02_UpdateContent();
            return 0;
        }
        else // 无效帧
        {
            return 1;
        }

        // 读取下一帧（133字节）
        while (1 == uart1_rx_frame_dequeue(&frame))
        {
        }
    }
}
//******************************** Functions *********************************/

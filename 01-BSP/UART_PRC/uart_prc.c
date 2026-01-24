//
// Created by redmiX on 2025/12/23.
//

//******************************** Includes *********************************//
#include "uart_prc.h"
#include "usart.h"
#include "stm32f4xx_ll_dma.h"

#include <stdio.h>
#include <string.h>
//******************************** Includes *********************************//
//---------------------------------------------------------------------------//
//---------------------------------------------------------------------------//
//******************************** Defines **********************************//
#ifdef  LOG_TAG
#undef  LOG_TAG
#define LOG_TAG       "UART_PRC"
#else // else of LOG_TAG
#define LOG_TAG       "UART_PRC"
#endif // end of LOG_TAG
//******************************** Defines **********************************//
//---------------------------------------------------------------------------//
//******************************** Macros ***********************************//
//******************************** Macros ***********************************//
// #define PRC_DEBUG
#ifdef  PRC_DEBUG
#define LOG_DEBUG(fmt, ...)  printf("[%s][%s:%d][DEBUG] " fmt "\r\n", \
                             LOG_TAG, __func__, __LINE__, ##__VA_ARGS__)
#define LOG_ERROR(fmt, ...)  printf("[%s][%s:%d][ERROR] " fmt "\r\n", \
                             LOG_TAG, __func__, __LINE__, ##__VA_ARGS__)
#define ASSERT_NOT_NULL(ptr)                 do { \
if ((ptr) == NULL) {                              \
LOG_ERROR("Invalid parameter: %s is NULL", #ptr); \
while(1);}                                        \
}while(0)
#define ASSERT_CONDITION(cond)               do { \
if (!(cond)) {                                    \
LOG_ERROR("Condition failed: %s", #cond);         \
while(1);}                                        \
}while(0)
#else
#define LOG_DEBUG(fmt, ...)   ((void)0)
#define LOG_ERROR(fmt, ...)   ((void)0)
#define ASSERT_NOT_NULL(ptr)  ((void)0)
#define ASSERT_CONDITION(cond) ((void)0)
#endif
//******************************** Macros ***********************************//
//******************************** Macros ***********************************//
//---------------------------------------------------------------------------//
//******************************** 函数声明   *********************************//
//******************************** 函数声明   *********************************//
//---------------------------------------------------------------------------//
//******************************** Variables ********************************//
/** UART接收帧队列，用于存储解析后的完整数据帧 */
uart_rx_frame_queue_t uart_rx_frame_queue = {
    .frame_head = 0,
    .frame_tail = 0,
    .frame_remaining = UART_RX_FRAME_NUM};

/** UART1接收控制块，用于DMA接收缓冲区管理 */
uart_rx_cb_t uart1_rx_cb = {
    .data_tail = 0};
//******************************** Variables ********************************//
//---------------------------------------------------------------------------//
//******************************** Functions ********************************//

/**
 * @brief 初始化UART1的DMA接收功能
 * 此函数用于配置DMA传输地址和长度，使能USART的DMA接收请求和空闲中断。
 * @param 无
 * @return 无
 */
void uart1_rx_start(void)
{
    //  1. 配置DMA传输的地址和长度
    LL_DMA_ConfigAddresses(DMA2, LL_DMA_STREAM_2,
        (uint32_t)&UART_HDL->DR,
        (uint32_t)&uart1_rx_cb.data_buf[uart1_rx_cb.data_tail],
        LL_DMA_DIRECTION_PERIPH_TO_MEMORY);
    LL_DMA_SetDataLength(DMA2, LL_DMA_STREAM_2, UART_RX_MAX_SIZE+1);

    // 2. 使能USART的DMA接收请求
    LL_USART_EnableDMAReq_RX(UART_HDL);

    // 3. 使能USARTT1的空闲中断
    LL_USART_EnableIT_IDLE(UART_HDL);

    // 4. 禁用不需要的DMA传输中断
    LL_DMA_DisableIT_HT(DMA2, LL_DMA_STREAM_2);  // 禁用半传输中断
    LL_DMA_DisableIT_TC(DMA2, LL_DMA_STREAM_2);  // 禁用全传输中断

    // 5. 启动DMA流
    LL_DMA_EnableStream(DMA2, LL_DMA_STREAM_2);
}

/**
 * @brief 将数据帧添加到帧队列中
 * 此函数用于将新的数据帧信息复制到帧队列的尾部，并更新队列状态。
 * @param[in] frame 指向待入队的数据帧结构体的指针
 * @return 执行状态，0表示成功，1表示失败
 */
uint8_t uart_rx_frame_enqueue(const uart_rx_frame_t *frame)
{
    ASSERT_NOT_NULL(frame);
    ASSERT_CONDITION(uart_rx_frame_queue.frame_remaining != 0);
    // 将新的数据帧添加到帧队列中
    memcpy(&uart_rx_frame_queue.buf[uart_rx_frame_queue.frame_tail],
           frame,
           sizeof(uart_rx_frame_t));

    uart_rx_frame_queue.frame_tail++; // 移动写指针
    uart_rx_frame_queue.frame_tail %= UART_RX_FRAME_NUM; // 队列循环
    uart_rx_frame_queue.frame_remaining--; // 剩余帧数减1

    return 0;
}

/**
 * @brief 从帧队列中取出数据帧
 * 此函数用于从帧队列头部取出一个数据帧，并更新队列状态。
 * @param[out] frame 指向用于存储出队数据帧的结构体指针
 * @return 执行状态，0表示成功，1表示失败
 */
uint8_t uart1_rx_frame_dequeue(uart_rx_frame_t *frame)
{
    ASSERT_NOT_NULL(frame);
    if (UART_RX_FRAME_NUM == uart_rx_frame_queue.frame_remaining)
    {
        return 1;
    }
    // 从帧队列中取出一帧数据，拷贝到输出frame结构体中
    memcpy(frame,
           &uart_rx_frame_queue.buf[uart_rx_frame_queue.frame_head],
           sizeof(uart_rx_frame_t));

    uart_rx_frame_queue.frame_head++; // 移动读指针
    uart_rx_frame_queue.frame_head %= UART_RX_FRAME_NUM; // 队列循环
    uart_rx_frame_queue.frame_remaining++; // 剩余帧数加1

    return 0;
}

/**
 * @brief UART1空闲中断处理函数
 * 此函数用于处理串口接收完成事件，计算接收到的数据长度，将帧信息添加到队列，
 * 并重新配置DMA以继续接收数据。
 * @param 无
 * @return 无
 */
void uart1_rx_idle_irq_handler(void)
{
    uart_rx_frame_t frame;
    uint16_t size = 0;

    // 1. 清除空闲中断标志
    LL_USART_ClearFlag_IDLE(UART_HDL);
    // // 注意：必须先读SR，再读DR才能清除IDLE标志
    // volatile uint32_t isr_reg = UART_HDL->SR;    // 1. 读取状态寄存器
    // volatile uint32_t data_reg = UART_HDL->DR;   // 2. 读取数据寄存器（清除IDLE）
    // (void)isr_reg;  // 防止编译器警告
    // (void)data_reg;

    // 2. 获取DMA剩余计数，计算实际接收的字节数
    uint32_t dma_counter = LL_DMA_GetDataLength(DMA2, LL_DMA_STREAM_2);
    size = (UART_RX_MAX_SIZE+1) - dma_counter;

    // 3. 记录帧信息
    frame.start = uart1_rx_cb.data_tail;
    frame.end = uart1_rx_cb.data_tail + size - 1;

    // 4. 将帧信息入队
    uart_rx_frame_enqueue(&frame);

    // 5. 更新环形缓冲区写指针
    uart1_rx_cb.data_tail += size;

    // 6. 判断环形缓冲区写指针是否回卷
    if (UART_RX_BUF_SIZE - uart1_rx_cb.data_tail < UART_RX_MAX_SIZE+1)
    {
        uart1_rx_cb.data_tail = 0;
    }

    // 7. 重新配置并启动DMA接收
    // 7.1 禁用DMA流
    LL_DMA_DisableStream(DMA2, LL_DMA_STREAM_2);
    // 7.2 等待DMA流禁用完成
    while (LL_DMA_IsEnabledStream(DMA2, LL_DMA_STREAM_2));
    // 7.3 清除所有中断标志
    LL_DMA_ClearFlag_TC2(DMA2);
    LL_DMA_ClearFlag_HT2(DMA2);
    LL_DMA_ClearFlag_TE2(DMA2);
    LL_DMA_ClearFlag_DME2(DMA2);
    LL_DMA_ClearFlag_FE2(DMA2);
    // 7.4 重新配置DMA传输
    LL_DMA_ConfigAddresses(DMA2, LL_DMA_STREAM_2,
         (uint32_t)&UART_HDL->DR,
         (uint32_t)&uart1_rx_cb.data_buf[uart1_rx_cb.data_tail],
         LL_DMA_DIRECTION_PERIPH_TO_MEMORY);
    LL_DMA_SetDataLength(DMA2, LL_DMA_STREAM_2, UART_RX_MAX_SIZE+1);
    // 7.5 使能DMA流
    LL_DMA_EnableStream(DMA2, LL_DMA_STREAM_2);
}

// 编译器兼容性宏定义：适配GCC与其他编译器（如MDK-ARM的ARMCC）
#ifdef __GNUC__  // 识别GCC编译器（CLion/STM32CubeIDE等使用）
#define PUTCHAR_PROTOTYPE int __io_putchar(int ch)  // GCC下使用__io_putchar（HAL库标准弱函数名）
#else  // 识别非GCC编译器（如MDK的ARMCC）
#define PUTCHAR_PROTOTYPE int fputc(int ch, FILE *f)  // 非GCC下使用fputc（标准库原生函数名）
#endif /* __GNUC__*/

/******************************************************************
 * @brief  重定向C标准库printf函数到UART_HDL
 *         功能：让printf输出的字符通过串口1发送，实现串口打印调试
 * @param  适配不同编译器：
 *         - GCC：ch = 要发送的单个ASCII字符
 *         - 非GCC：ch = 要发送的单个ASCII字符；f = 输出流（单片机中无用，仅满足函数原型）
 * @retval 返回发送成功的字符（满足C标准库底层调用校验要求）
******************************************************************/
PUTCHAR_PROTOTYPE
{
    // // 阻塞式发送单个字符到UART_HDL
    // HAL_UART_Transmit(&huart1, (uint8_t *)&ch, 1, 0xFFFF);  // 0xFFFF为最大超时时间（65535ms）
    // return ch;  // 必须返回发送的字符，确保标准库正常工作
    // 使用LL库轮询方式发送单个字符到UART_HDL
    // 1. 等待发送缓冲区为空（TXE标志置位）
    while (!LL_USART_IsActiveFlag_TXE(UART_HDL));

    // 2. 写入数据到发送数据寄存器（触发发送）
    LL_USART_TransmitData8(UART_HDL, (uint8_t)ch);

    // 3. 等待发送完成（TC标志置位）
    while (!LL_USART_IsActiveFlag_TC(UART_HDL));

    return ch;  // 必须返回发送的字符，确保标准库正常工作
}
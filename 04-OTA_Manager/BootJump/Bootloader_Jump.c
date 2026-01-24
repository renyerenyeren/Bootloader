//
// Created by redmiX on 2026/1/20.
//

//******************************** Includes *********************************//
#include "Bootloader_Jump.h"

#include <stdio.h>
#include "main.h"
#include "stm32f4xx.h"
//******************************** Includes *********************************//
//---------------------------------------------------------------------------//
//******************************** Defines **********************************//
//******************************** Defines *********************************//
//---------------------------------------------------------------------------//
//******************************** Macros ***********************************//
//******************************** Macros ***********************************//
//---------------------------------------------------------------------------//
//***************************** 内部辅助函数声明 *******************************//
//***************************** 内部辅助函数声明 *******************************//
//---------------------------------------------------------------------------//
//******************************** Variables ********************************//
static void BootLoader_Clear_optimized(void);
//******************************** Variables ********************************//
//---------------------------------------------------------------------------//
//******************************* Functions *********************************//

/**
 * @brief  从指定地址跳转到应用程序
 * @param  addr 应用程序起始地址（如0x08008000）
 * @retval 无
 */
void Load_Flash(uint32_t addr)
{
    // 1. 获取应用程序栈顶指针（地址偏移0处）
    uint32_t app_stack_top = *(uint32_t *)(addr);

    // 2. 打印调试信息，验证地址和栈顶值
    printf("addr地址：%lx\r\n", addr);
    printf("读取到的应用栈顶：%lx\r\n", app_stack_top);

    // 3. 校验栈顶指针是否在合法的RAM范围内
    if (app_stack_top >= 0x20000000 && app_stack_top <= 0x20020000)
    {
        // 定义函数指针类型
        typedef void (*pFunction)(void);
        // 4. 获取应用程序复位中断服务程序地址（地址偏移4处）
        pFunction JumpToApplication = (pFunction)*(uint32_t *)(addr+4);
        // 5. 清理Bootloader相关资源
        BootLoader_Clear_optimized();
        // 6. 切换主堆栈指针(MSP)到应用程序栈顶
        __set_MSP(app_stack_top);
        // 7. 重定向中断向量表到应用程序区域
        SCB->VTOR = addr;
        // 8. 再次清理资源（此时已使用App栈，安全）
        BootLoader_Clear_optimized();
        // 9. 执行跳转，进入应用程序
        JumpToApplication();
    }
    else
    {
        printf("应用栈顶无效！跳过跳转\r\n");
    }
}


static void BootLoader_Clear_optimized(void)
{
    // 1. 禁用UART1外设
    LL_USART_Disable(USART1);
    LL_APB2_GRP1_DisableClock(LL_APB2_GRP1_PERIPH_USART1);
    NVIC_DisableIRQ(USART1_IRQn);

    // 2. 禁用I2C1外设
    LL_I2C_Disable(I2C1);
    LL_APB1_GRP1_DisableClock(LL_APB1_GRP1_PERIPH_I2C1);

    // 3. 禁用SPI1外设
    LL_SPI_Disable(SPI1);
    LL_APB2_GRP1_DisableClock(LL_APB2_GRP1_PERIPH_SPI1);

    // 4. 禁用DMA2流并关闭时钟
    LL_DMA_DisableStream(DMA2, LL_DMA_STREAM_2);
    LL_DMA_DisableStream(DMA2, LL_DMA_STREAM_7);
    LL_AHB1_GRP1_DisableClock(LL_AHB1_GRP1_PERIPH_DMA2);
    NVIC_DisableIRQ(DMA2_Stream2_IRQn);
    NVIC_DisableIRQ(DMA2_Stream7_IRQn);

    // 5. 复位GPIO配置
    // 复位GPIOA (UART1: PA9/PA10)
    LL_GPIO_DeInit(GPIOA);
    
    // 复位GPIOB (I2C1: PB6/PB7, SPI1: PB3/PB4/PB5, SPI1片选: PB0)
    LL_GPIO_DeInit(GPIOB);
    
    // 复位GPIOH (仅使能时钟)
    LL_GPIO_DeInit(GPIOH);
    
    // 6. 关闭GPIO时钟
    LL_AHB1_GRP1_DisableClock(LL_AHB1_GRP1_PERIPH_GPIOA);
    LL_AHB1_GRP1_DisableClock(LL_AHB1_GRP1_PERIPH_GPIOB);
    LL_AHB1_GRP1_DisableClock(LL_AHB1_GRP1_PERIPH_GPIOH);
}
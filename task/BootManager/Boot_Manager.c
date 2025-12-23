//
// Created by redmiX on 2025/12/10.
//
//******************************** Includes *********************************//
#include "Boot_Manager.h"
#include "stm32f4xx.h"

#include <stdint.h>
//******************************** Includes *********************************//
//---------------------------------------------------------------------------//
//---------------------------------------------------------------------------//
//******************************** Defines **********************************//
#ifdef  LOG_TAG
#undef  LOG_TAG
#define LOG_TAG       "Boot_Manager"
#else // else of LOG_TAG
#define LOG_TAG       "Boot_Manager"
#endif // end of LOG_TAG
//******************************** Defines **********************************//
//---------------------------------------------------------------------------//
//******************************** Macros ***********************************//
//******************************** Macros ***********************************//
#define BOOT_DEBUG
#ifdef  BOOT_DEBUG
#define LOG_DEBUG(x, ...)  printf("[%s][DEBUG] " x "\r\n", LOG_TAG, ##__VA_ARGS__)
#define LOG_ERROR(x, ...)  printf("[%s][ERROR] " x "\r\n", LOG_TAG, ##__VA_ARGS__)
#else
#define LOG_DEBUG(x, ...)   ((void)0)
#define LOG_ERROR(x, ...)   ((void)0)
#endif
//******************************** Macros ***********************************//
//******************************** Macros ***********************************//
//---------------------------------------------------------------------------//
//******************************** Variables ********************************//
// uint32_t JumpAddress;
//******************************** Variables ********************************//
//---------------------------------------------------------------------------//
//******************************** Functions ********************************//

void JumpToAddress(void)
{
    uint32_t JumpAddress;
    pf JumpToApplication;

    /** 此操作是检查栈顶地址是否在sram中 */
    if ((*(__IO uint32_t *)ApplicationAddress) >= 0x20000000UL
        && (*(__IO uint32_t *)ApplicationAddress) <= 0x20020000UL)
    {
        __disable_irq(); //* 禁用中断

        SCB->VTOR = ApplicationAddress; //* 重设中断向量表基地址

        // 3. 关闭所有外设（LL库方式）
        // 注意：这里需要根据你实际使用的外设进行关闭
        // LL_APB1_GRP1_ForceReset(LL_APB1_GRP1_PERIPH_ALL);
        // LL_APB2_GRP1_ForceReset(LL_APB2_GRP1_PERIPH_ALL);

        // 4. 重设系统时钟到默认状态（可选）
        // LL_RCC_DeInit();

        /** 程序开始地址（复位地址） */
        JumpAddress = *(__IO uint32_t *)(ApplicationAddress + 4);

        __set_MSP(*(__IO uint32_t *)(ApplicationAddress)); //* 设置MSP指针

        JumpToApplication = (pf)JumpAddress; //* 获取跳转地址
        JumpToApplication();                 //* 这一步就是直接设置PC指针为Reset
    }

}

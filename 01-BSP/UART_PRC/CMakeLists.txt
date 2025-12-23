cmake_minimum_required(VERSION 3.22)

# 定义 UartPrcLib 驱动库
add_library(UartPrcLib STATIC)

# 添加 UartPrcLib 模块的源文件
target_sources(UartPrcLib PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/uart_prc.c
)

# 暴露 UartPrcLib 模块的头文件路径
target_include_directories(UartPrcLib PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/
)

# 链接依赖库（根据实际需求添加，例如硬件驱动库）
target_link_libraries(UartPrcLib PRIVATE
        STM32_Drivers
)
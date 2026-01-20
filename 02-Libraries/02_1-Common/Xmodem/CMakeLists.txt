cmake_minimum_required(VERSION 3.22)

# 定义 Xmodem 驱动库
add_library(XmodemLib STATIC)

# 添加 Xmodem 模块的源文件
target_sources(XmodemLib PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src/Xmodem.c

)

# 暴露 Xmodem 模块的头文件路径
target_include_directories(XmodemLib PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/inc
)

# 链接依赖库（根据实际需求添加，例如硬件驱动库）
target_link_libraries(XmodemLib PRIVATE
        STM32_Drivers  # 硬件驱动库
        bsp
        DWT_delay
        adapter
)
cmake_minimum_required(VERSION 3.22)

# 定义 Xmdoem 驱动库
add_library(XmdoemLib STATIC)

# 添加 Xmdoem 模块的源文件
target_sources(XmdoemLib PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src/Xmdoem.c

)

# 暴露 Xmdoem 模块的头文件路径
target_include_directories(XmdoemLib PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/inc
)

# 链接依赖库（根据实际需求添加，例如硬件驱动库）
target_link_libraries(XmdoemLib PRIVATE
        STM32_Drivers  # 硬件驱动库
        bsp
        DWT_delay
        adapter
)
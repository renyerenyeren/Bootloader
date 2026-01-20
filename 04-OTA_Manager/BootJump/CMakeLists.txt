cmake_minimum_required(VERSION 3.22)

# 定义 BootJump 驱动库
add_library(BootJumpLib STATIC)

# 添加 BootJump 模块的源文件
target_sources(BootJumpLib PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/Bootloader_Jump.c

)

# 暴露 BootJump 模块的头文件路径
target_include_directories(BootJumpLib PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/inc
)

# 链接依赖库（根据实际需求添加，例如硬件驱动库）
target_link_libraries(BootJumpLib PRIVATE
        STM32_Drivers  # 硬件驱动库
)
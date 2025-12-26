cmake_minimum_required(VERSION 3.22)

# 定义 InternalFlashLib 驱动库
add_library(InternalFlashLib STATIC)

# 添加 InternalFlashLib 模块的源文件
target_sources(InternalFlashLib PRIVATE
        # driver 目录源文件
        ${CMAKE_CURRENT_SOURCE_DIR}/hal_driver/flash_lite.c
        # handler 目录源文件
        ${CMAKE_CURRENT_SOURCE_DIR}/handler/internal_flash.c
)

# 暴露 InternalFlashLib 模块的头文件路径
target_include_directories(InternalFlashLib PUBLIC
        # driver 目录头文件
        ${CMAKE_CURRENT_SOURCE_DIR}/hal_driver/
        # handler 目录头文件
        ${CMAKE_CURRENT_SOURCE_DIR}/handler/
)

# 链接依赖库（根据实际需求添加，例如硬件驱动库）
target_link_libraries(InternalFlashLib PRIVATE
        STM32_Drivers
        libraries
)
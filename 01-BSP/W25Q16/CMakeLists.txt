cmake_minimum_required(VERSION 3.22)

# 定义 W25Q16Lib 驱动库
add_library(W25Q16Lib STATIC)

# 添加 W25Q16Lib 模块的源文件
target_sources(W25Q16Lib PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/hal_driver/w25q16_driver.c
        ${CMAKE_CURRENT_SOURCE_DIR}/handler/w25q16_handler.c
)

# 暴露 W25Q16Lib 模块的头文件路径
target_include_directories(W25Q16Lib PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/hal_driver
        ${CMAKE_CURRENT_SOURCE_DIR}/handler
)

# 链接依赖库（根据实际需求添加，例如硬件驱动库）
target_link_libraries(W25Q16Lib PRIVATE
        STM32_Drivers
        libraries
)
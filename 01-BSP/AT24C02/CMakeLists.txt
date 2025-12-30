cmake_minimum_required(VERSION 3.22)

# 定义 AT24C02Lib 驱动库
add_library(AT24C02Lib STATIC)

# 添加 AT24C02Lib 模块的源文件
target_sources(AT24C02Lib PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/hal_driver/at24c02_driver.c
        ${CMAKE_CURRENT_SOURCE_DIR}/handler/at24c02_handler.c
)

# 暴露 AT24C02Lib 模块的头文件路径
target_include_directories(AT24C02Lib PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/hal_driver
        ${CMAKE_CURRENT_SOURCE_DIR}/handler
)

# 链接依赖库（根据实际需求添加，例如硬件驱动库）
target_link_libraries(AT24C02Lib PRIVATE
        STM32_Drivers
        W25Q16Lib
        libraries
)
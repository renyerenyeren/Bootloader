cmake_minimum_required(VERSION 3.22)

# 定义 Ymodem 驱动库
add_library(YmodemLib STATIC)

# 添加 Ymodem 模块的源文件
target_sources(YmodemLib PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src/ymodem.c
        ${CMAKE_CURRENT_SOURCE_DIR}/src/ymodem_common.c

)

# 暴露 Ymodem 模块的头文件路径
target_include_directories(YmodemLib PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/inc
)

# 链接依赖库（根据实际需求添加，例如硬件驱动库）
target_link_libraries(YmodemLib PRIVATE
        STM32_Drivers
)
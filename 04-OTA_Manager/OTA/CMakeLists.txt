cmake_minimum_required(VERSION 3.22)

# 定义 OTA 驱动库
add_library(OTALib STATIC)

# 添加 OTA 模块的源文件
target_sources(OTALib PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/OTA_Manager.c

)

# 暴露 OTA 模块的头文件路径
target_include_directories(OTALib PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}
)

# 链接依赖库（根据实际需求添加，例如硬件驱动库）
target_link_libraries(OTALib PRIVATE
        STM32_Drivers  # 硬件驱动库
        BootJumpLib
        bsp
        libraries
        adapter
)
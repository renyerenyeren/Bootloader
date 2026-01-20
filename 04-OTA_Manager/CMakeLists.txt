cmake_minimum_required(VERSION 3.10)

# ------------------------------
# 定义 OTA_Manager 库
# ------------------------------
add_library(OTAManager STATIC)

# 添加 OTA_Manager 模块的源文件
target_sources(OTAManager PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/OTA_Manager.c
)

# 暴露 OTA_Manager 模块的头文件路径
target_include_directories(OTAManager PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/
)

# 链接依赖库
target_link_libraries(OTAManager PRIVATE
        STM32_Drivers  # 硬件驱动库
        bsp
        libraries
        adapter
)

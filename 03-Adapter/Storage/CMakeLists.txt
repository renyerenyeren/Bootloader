cmake_minimum_required(VERSION 3.22)

# 定义 Storage 驱动库
add_library(StorageLib STATIC)

# 添加 Storage 模块的源文件
target_sources(StorageLib PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src/Storage_Interface.c

)

# 暴露 Storage 模块的头文件路径
target_include_directories(StorageLib PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/inc
)

# 链接依赖库（根据实际需求添加，例如硬件驱动库）
target_link_libraries(StorageLib PRIVATE
        bsp
)
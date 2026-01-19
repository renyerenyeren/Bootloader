cmake_minimum_required(VERSION 3.10)


# ------------------------------
# 定义 OTA 接口库（用于聚合所有 OTA 组件）
# ------------------------------
# 使用 INTERFACE 关键字，表明这是一个接口库
add_library(OTA INTERFACE)

# 链接模块（公开链接）
# 任何链接了 "OTA" 的目标，都会自动链接
target_link_libraries(OTA INTERFACE
        ${CMAKE_CURRENT_SOURCE_DIR}/OTA_Manager.c
)

# 暴露 OTA 公共头文件路径（如果 OTA 目录下有顶层的公共头文件）
target_include_directories(OTA INTERFACE
        ${CMAKE_CURRENT_SOURCE_DIR}/
)
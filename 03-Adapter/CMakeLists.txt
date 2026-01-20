cmake_minimum_required(VERSION 3.10)

# 引入 StorageLib 子模块
add_subdirectory(Storage)

# ------------------------------
# 定义 adapter 接口库（用于聚合所有 adapter 组件）
# ------------------------------
# 使用 INTERFACE 关键字，表明这是一个接口库
add_library(adapter INTERFACE)

# 链接模块（公开链接）
# 任何链接了 "adapter" 的目标，都会自动链接
target_link_libraries(adapter INTERFACE
        StorageLib

)

# 暴露 adapter 公共头文件路径（如果 adapter 目录下有顶层的公共头文件）
target_include_directories(adapter INTERFACE
        ${CMAKE_CURRENT_SOURCE_DIR}/inc
)
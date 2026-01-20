cmake_minimum_required(VERSION 3.22)

#
# This file is generated only once,
# and is not re-generated if converter is called multiple times.
#
# User is free to modify the file as much as necessary
#

# Setup compiler settings
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)

# 是否将构建模式定义为 Release 版本：此处显式设置为 Release 模式
# 注：Release 版本下编译器会自动将代码优化等级调整至最高（如 GCC 的 -Os），以最大化程序运行性能
#set(CMAKE_BUILD_TYPE "Release")

# Define the build type
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE "Debug")
endif()

# Set the project name
set(CMAKE_PROJECT_NAME bootloader)

# Enable compile command to ease indexing with e.g. clangd
set(CMAKE_EXPORT_COMPILE_COMMANDS TRUE)

# Core project settings
project(${CMAKE_PROJECT_NAME})
message("Build type: " ${CMAKE_BUILD_TYPE})

# Enable CMake support for ASM and C languages
enable_language(C ASM)

# Create an executable object type
add_executable(${CMAKE_PROJECT_NAME})

# Add STM32CubeMX generated sources
add_subdirectory(cmake/stm32cubemx)

# ------------------------------
# 新增：引入 BSP 模块
# ------------------------------
add_subdirectory(01-BSP)
# ------------------------------
# 新增：引入 LIBRARIES 模块
# ------------------------------
add_subdirectory(02-Libraries)
# ------------------------------
# 新增：引入 Adapter 模块
# ------------------------------
add_subdirectory(03-Adapter)
# ------------------------------
# 新增：引入 OTA 模块
# ------------------------------
add_subdirectory(04-OTA_Manager)

# Link directories setup
target_link_directories(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user defined library search paths
)

# Add sources to executable
target_sources(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user sources here

)

# Add include paths
target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user defined include paths

)

# Add project symbols (macros)
target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user defined symbols
)

# Remove wrong libob.a library dependency when using cpp files
list(REMOVE_ITEM CMAKE_C_IMPLICIT_LINK_LIBRARIES ob)

# Add linked libraries
target_link_libraries(${CMAKE_PROJECT_NAME}
    stm32cubemx

    # Add user defined libraries
        # ------------------------------
        # 新增：链接 BSP 库
        # ------------------------------
        bsp
        # ------------------------------
        # 新增：链接 LIBRARIES 库
        # ------------------------------
        libraries
        # ------------------------------
        # 新增：链接 adapter 库
        # ------------------------------
        adapter
        # ------------------------------
        # 新增：链接 OTAManager 库
        # ------------------------------
        OTAManager
)

# 生成HEX文件
#add_custom_command(TARGET Bootloader POST_BUILD
#        COMMAND ${CMAKE_OBJCOPY} -O ihex Bootloader.elf Bootloader.hex
#        COMMENT "Generating HEX file"
#)

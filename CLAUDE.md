# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project Overview

This is an STM32F407 bootloader firmware project built with CMake and STM32CubeMX. The bootloader provides firmware update capabilities via UART using the Ymodem protocol, with support for both external (W25Q16 SPI Flash) and internal Flash memory storage.

### Memory Layout

The bootloader occupies the first 32KB of internal Flash (`0x08000000 - 0x08008000`). The application is expected to start at `0x08008000`. This is defined in `STM32F407XX_FLASH.ld`:

- **Bootloader FLASH**: `ORIGIN = 0x8000000, LENGTH = 32K`
- **RAM**: `ORIGIN = 0x20000000, LENGTH = 128K`
- **CCMRAM**: `ORIGIN = 0x10000000, LENGTH = 64K`

Internal Flash Part A (used for firmware storage) starts at Sector 2, spanning 7 sectors.

## Build Commands

### Configure and Build

```bash
# Configure with Debug preset (uses Ninja generator)
cmake --preset Debug

# Build the project
cmake --build build/Debug

# Or build specific preset
cmake --build --preset Debug
```

### Alternative Build Type (Release)

```bash
# Configure with Release preset
cmake --preset Release

# Build
cmake --build build/Release
```

### Generate HEX File

The HEX file generation is currently commented out in `CMakeLists.txt`. To enable:

```bash
# After building, manually generate HEX:
arm-none-eabi-objcopy -O ihex build/Debug/bootloader.elf bootloader.hex
```

## Project Architecture

The codebase follows a modular architecture with three main layers:

### 1. `01-BSP/` - Board Support Package

Hardware abstraction layer containing peripheral drivers:

- **`UART_PRC/`** - UART communication driver (protocol layer)
- **`AT24C02/`** - EEPROM driver (I2C-based)
- **`W25Q16/`** - External SPI Flash driver (2MB, 16Mbit)
  - Page size: 256 bytes
  - Sector size: 4KB
  - Block size: 64KB
  - Uses SPI1 with CS on PB0
- **`Internal_Flash/`** - STM32 internal Flash driver
  - `hal_driver/` - Low-level HAL abstraction (flash_lite.c/h)
  - `handler/` - High-level Flash operations for Part A (Sectors 2-8)

Each BSP component is a separate CMake library, aggregated via an INTERFACE library named `bsp`.

### 2. `02-Libraries/` - Utility Libraries

Common and third-party libraries:

- **`02_1-Common/DWT_delay/`** - DWT (Data Watchpoint and Trace) based precise delay functions
- **`02_2-ThirdParty/Ymodem/`** - Ymodem protocol implementation for firmware transfer via UART

These are aggregated into an INTERFACE library named `libraries`.

### 3. `03-Adapter/` - Adapter Layer

Currently empty. Intended for adapting BSP drivers to higher-level abstractions or creating unified interfaces.

### 4. `task/` - Application Logic

- **`BootManager/`** - Bootloader main logic
  - `Boot_Manager.c` - Contains `JumpToAddress()` function for jumping to the application
  - Validates application stack pointer before jumping
  - Disables IRQ, reconfigures VTOR, sets MSP, then jumps to application reset handler

### 5. `Core/` - STM32CubeMX Generated Code

- **`Src/`** - HAL initialization, peripheral drivers (main.c, usart.c, spi.c, i2c.c, gpio.c, dma.c)
- **`Inc/`** - Header files for Core components
- `startup_stm32f407xx.s` - Startup assembly code

### 6. `cmake/stm32cubemx/` - STM32CubeMX CMake Integration

Generated CMake configuration that links HAL and CMSIS libraries.

## CMake Structure

The project uses a hierarchical CMake structure:

1. **Root `CMakeLists.txt`** - Defines `bootloader` executable, links `stm32cubemx`, `bsp`, `libraries`, and `adapter` interface libraries
2. **`01-BSP/CMakeLists.txt`** - Creates `bsp` INTERFACE library aggregating all BSP components
3. **`02-Libraries/CMakeLists.txt`** - Creates `libraries` INTERFACE library aggregating all utility libraries
4. **`03-Adapter/CMakeLists.txt`** - Creates `adapter` INTERFACE library (currently empty)
5. Individual component CMakeLists in each subdirectory

## Toolchain

- **Compiler**: ARM GNU Toolchain (arm-none-eabi-gcc)
- **Target**: STM32F407VETx (Cortex-M4 with FPU)
- **CPU Flags**: `-mcpu=cortex-m4 -mfpu=fpv4-sp-d16 -mfloat-abi=hard`
- **Build System**: Ninja (via CMake presets)
- **Toolchain File**: `cmake/gcc-arm-none-eabi.cmake`

## Adding New BSP Components

To add a new BSP driver (e.g., for a new sensor or peripheral):

1. Create a new directory in `01-BSP/YourComponent/`
2. Add `CMakeLists.txt`:
   ```cmake
   add_library(YourComponentLib STATIC
       src/your_component.c
   )
   target_include_directories(YourComponentLib PUBLIC
       ${CMAKE_CURRENT_SOURCE_DIR}/inc
   )
   ```
3. Update `01-BSP/CMakeLists.txt` to add the subdirectory and link the library
4. The component will automatically be available to the main executable via the `bsp` interface library

## Important Notes

- **Flash Part A Configuration**: Defined in `internal_flash.h` with `FLASH_PARTA_START_SECTOR = 2` and `FLASH_PARTA_SECTOR_NUM = 7`
- **Application Jump**: The bootloader checks if the application's stack pointer is valid (in SRAM range `0x20000000 - 0x20020000`) before jumping
- **Debug Logging**: Uses `printf` via UART with module-specific `LOG_TAG` (e.g., `"Boot_Manager"`)
- **Linker Script**: Located at root as `STM32F407XX_FLASH.ld` - defines memory regions for 32KB bootloader
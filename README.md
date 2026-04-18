# uleap-fw

uLEAP firmware template repository — allows to quickstart your development for
micro lightweight embedded audio platform (uLEAP).

Target MCU: **STM32H533CEU6** (Cortex-M33).

## Prerequisites

Install the following on your host system (Ubuntu/Debian):

```
sudo apt install gcc-arm-none-eabi cmake ninja-build stlink-tools
```

| Tool | Purpose | Minimum version |
|------|---------|-----------------|
| `arm-none-eabi-gcc` | Cross-compiler for Cortex-M | 12+ |
| `cmake` | Build system generator | 3.20 |
| `ninja` | Build driver used by the CMake presets | 1.10+ |
| `stlink-tools` (`st-flash`, `st-info`) | Flashing via ST-LINK | 1.7+ |

Alternative flashing tools (use whichever you have):

- [STM32CubeProgrammer](https://www.st.com/en/development-tools/stm32cubeprog.html) — `STM32_Programmer_CLI`
- [OpenOCD](https://openocd.org/) 0.12+ with STM32H5 support

## Build

All commands are run from the `fw/` directory.

Configure (once, or after editing `CMakePresets.json`):

```
cd fw
cmake --preset Debug
```

Build:

```
cmake --build build/Debug -j$(nproc)
```

Swap `Debug` → `Release` for the optimized preset. Output artifacts land in
`fw/build/<preset>/`:

- `basic-project.elf` — ELF binary with debug symbols
- `basic-project.map` — linker map
- `compile_commands.json` — for clangd / IDE indexing

## Clean

Remove build artifacts, keep the CMake cache:

```
cmake --build build/Debug --target clean
```

Full wipe (forces reconfigure on next build):

```
rm -rf build/Debug
```

## Flash

Convert the ELF to a raw binary and flash over ST-LINK:

```
arm-none-eabi-objcopy -O binary build/Debug/basic-project.elf build/Debug/basic-project.bin
st-flash --reset write build/Debug/basic-project.bin 0x08000000
```

The STM32H533 flash base address is `0x08000000`.

Using STM32CubeProgrammer instead:

```
STM32_Programmer_CLI -c port=SWD -w build/Debug/basic-project.elf -rst
```

## Project layout

```
fw/
├── CMakeLists.txt
├── CMakePresets.json
├── STM32H533CEUX_FLASH.ld        # linker script
├── cmake/
│   ├── gcc-arm-none-eabi.cmake   # toolchain file
│   └── vscode_generated.cmake    # sources & include dirs
├── Core/                         # application code
│   ├── Inc/
│   ├── Src/
│   ├── Startup/                  # startup_stm32h533ceux.s
│   └── ThreadSafe/               # newlib lock glue
├── Drivers/
│   ├── CMSIS/
│   ├── LEAF/                     # audio DSP library
│   └── STM32H5xx_HAL_Driver/
└── Middlewares/
    └── Third_Party/
        ├── CMSIS/RTOS2/
        ├── FreeRTOS/
        └── gingoduino/           # music-theory engine
```

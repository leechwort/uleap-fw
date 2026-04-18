# uleap-fw

uLEAP firmware template repository — allows to quickstart your development for
micro lightweight embedded audio platform (uLEAP).

Target MCU: **STM32H533CEU6** (Cortex-M33).

## Prerequisites

Install the following on your host system (Ubuntu/Debian):

```
sudo apt install gcc-arm-none-eabi cmake ninja-build
```

| Tool | Purpose | Minimum version |
|------|---------|-----------------|
| `arm-none-eabi-gcc` | Cross-compiler for Cortex-M | 12+ |
| `cmake` | Build system generator | 3.20 |
| `ninja` | Build driver used by the CMake presets | 1.10+ |
| [STM32CubeProgrammer](https://www.st.com/en/development-tools/stm32cubeprog.html) | Flashing via ST-LINK (`STM32_Programmer_CLI`) | 2.15+ |

STM32CubeProgrammer is not in apt — download the installer from ST. After
installation, either add its `bin/` directory to `PATH`, or point CMake at it
with `-DSTM32_PROGRAMMER_CLI=<full path>` when configuring. The default search
locations are:

- `$HOME/STMicroelectronics/STM32Cube/STM32CubeProgrammer/bin`
- `/opt/STMicroelectronics/STM32Cube/STM32CubeProgrammer/bin`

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

- `firmware.elf` — ELF binary with debug symbols
- `firmware.map` — linker map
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

The build system exposes a `flash` target that drives `STM32_Programmer_CLI`
over SWD. It rebuilds the ELF first if needed:

```
cmake --build build/Debug --target flash
```

If CMake reports *"STM32_Programmer_CLI not found — 'flash' target disabled"*
at configure time, either add the CubeProgrammer `bin/` to `PATH` or re-run the
configure step with an explicit path:

```
cmake --preset Debug -DSTM32_PROGRAMMER_CLI=$HOME/STMicroelectronics/STM32Cube/STM32CubeProgrammer/bin/STM32_Programmer_CLI
```

To flash manually (without the target):

```
STM32_Programmer_CLI -c port=SWD -w build/Debug/firmware.elf -rst
```

STM32H533 flash base address is `0x08000000`.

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

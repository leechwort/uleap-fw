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

## Run with semihosting printf

The Debug preset is built with `-DUSE_SEMIHOSTING`, which overrides `_write`
to route `printf()` (and anything else that ends up on stdout) through the
ARM semihosting ABI. OpenOCD catches the semihosting trap and writes the
bytes to its own stdout — so you get firmware log output streamed directly
into the terminal that launched the build.

```
cmake --build build/Debug --target run
```

This target flashes `firmware.elf` via OpenOCD, enables semihosting, resets
the target, and then blocks — streaming firmware output until you stop it
with `Ctrl-C`. The ST-LINK must stay plugged in the whole time; semihosting
only works while a debug probe is attached.

Notes and caveats:

- Each `printf` halts the core briefly while OpenOCD reads the buffer.
  Fine for startup traces and occasional diagnostics, too slow for anything
  in an audio-rate loop.
- `_write` checks `DHCSR.C_DEBUGEN` and becomes a silent no-op when no
  debugger is attached, so standalone (power-only) boots do not HardFault.
  Release builds omit `USE_SEMIHOSTING` entirely and fall back to the weak
  `_write` stub in `Core/Src/syscalls.c`.
- The `run` target relies on ST's OpenOCD bundle shipped with STM32CubeIDE
  (stock OpenOCD from apt lacks STM32H5 support). If CMake reports *"OpenOCD
  or ST scripts dir not found — 'run' target disabled"* at configure time,
  install STM32CubeIDE or adjust the glob hints in `fw/CMakeLists.txt`.
- `flash` (via `STM32_Programmer_CLI`) and `run` (via OpenOCD) are
  alternatives — use `flash` for a fire-and-forget programming cycle, `run`
  when you want to see `printf` output.

## Debug in VS Code

The repo ships `.vscode/` with `launch.json`, `tasks.json`, `settings.json`, and
a list of recommended extensions.

Install the recommended extensions (VS Code will prompt on first open; or open
the Extensions view and accept **"Show Recommended Extensions"**):

- **Cortex-Debug** (`marus25.cortex-debug`) — ARM debugger frontend
- **C/C++** (`ms-vscode.cpptools`)
- **CMake Tools** (`ms-vscode.cmake-tools`)

Debugging uses OpenOCD + ST-LINK and the GDB/OpenOCD binaries that ship with
STM32CubeIDE. The paths in `.vscode/settings.json` are versioned (they point to
specific CubeIDE plugin directories) — if you update STM32CubeIDE or install it
to a different location, adjust these two keys:

- `cortex-debug.openocdPath`
- `cortex-debug.gdbPath`

Do the same for the `searchDir` array in `.vscode/launch.json` if the
`com.st.stm32cube.ide.mcu.debug.openocd_*` plugin version changes.

To debug: connect the ST-LINK, press **F5** (or pick **"Debug (OpenOCD +
ST-LINK)"** from the Run & Debug panel). The task chain will:

1. Run the `Build Debug` task (incremental build).
2. Launch OpenOCD as a GDB server.
3. Flash `firmware.elf` and halt at `main`.

The `Attach (OpenOCD + ST-LINK)` configuration attaches without flashing —
useful when the firmware is already running on the target.

### Available VS Code tasks

Run via **Terminal → Run Task…** or `Ctrl+Shift+B` for the default build:

| Task | What it does |
|------|--------------|
| `CMake: configure Debug` | Initial CMake configure for the Debug preset |
| `CMake: configure Release` | Same for Release preset |
| `Build Debug` *(default)* | Build the Debug preset |
| `Build Release` | Build the Release preset |
| `Clean Debug` | Remove build artifacts (keeps cache) |
| `Flash` | Build + flash via `STM32_Programmer_CLI` |
| `Run (semihosting)` | Build + flash via OpenOCD and stream `printf` output |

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

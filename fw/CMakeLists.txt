# Set the minimum version of CMake that can be used
cmake_minimum_required(VERSION 3.20)

# Enable compile command to ease indexing with e.g. clangd
set(CMAKE_EXPORT_COMPILE_COMMANDS TRUE)

# Project definition
project(firmware)

# Enable CMake support for ASM and C/CPP languages
enable_language(C CXX ASM)

set(BUILD_UNIT_0_NAME firmware)

# Create an executable object type
add_executable(${BUILD_UNIT_0_NAME})

# STM32CubeIDE for Visual Studio Code managed CMake file
include(cmake/vscode_generated.cmake)

# Compiler options
target_compile_options(${BUILD_UNIT_0_NAME} PRIVATE
  # User defined compiler options
)

# Linker options
target_link_options(${BUILD_UNIT_0_NAME} PRIVATE 
  # User defined linker options
)

# Add sources to executable/library
target_sources(${BUILD_UNIT_0_NAME} PRIVATE
  # User defined sources
)

# Add include directories
target_include_directories(${BUILD_UNIT_0_NAME} PRIVATE
  # User defined include directories
)

# Flash target — uses STM32CubeProgrammer CLI (STM32_Programmer_CLI).
# Override the path with -DSTM32_PROGRAMMER_CLI=/full/path/to/STM32_Programmer_CLI
# or add the CubeProgrammer bin directory to PATH.
find_program(STM32_PROGRAMMER_CLI STM32_Programmer_CLI
  HINTS
    $ENV{HOME}/STMicroelectronics/STM32Cube/STM32CubeProgrammer/bin
    /opt/STMicroelectronics/STM32Cube/STM32CubeProgrammer/bin
    "$ENV{ProgramFiles}/STMicroelectronics/STM32Cube/STM32CubeProgrammer/bin"
)

if(STM32_PROGRAMMER_CLI)
  add_custom_target(flash
    COMMAND ${STM32_PROGRAMMER_CLI} -c port=SWD -w $<TARGET_FILE:${BUILD_UNIT_0_NAME}> -rst
    DEPENDS ${BUILD_UNIT_0_NAME}
    COMMENT "Flashing ${BUILD_UNIT_0_NAME}.elf over SWD"
    USES_TERMINAL
    VERBATIM
  )
else()
  message(STATUS "STM32_Programmer_CLI not found — 'flash' target disabled. "
                 "Set -DSTM32_PROGRAMMER_CLI=<path> or add it to PATH.")
endif()

# Run target — flashes via OpenOCD, enables semihosting, and streams target
# stdout (printf) to the host terminal. Requires the firmware to be built
# with -DUSE_SEMIHOSTING (on by default for the Debug preset). Stop with Ctrl-C.
file(GLOB _OPENOCD_BIN_HINTS
  "$ENV{HOME}/STM32CubeIDE/plugins/com.st.stm32cube.ide.mcu.externaltools.openocd.linux64_*/tools/bin")
file(GLOB _OPENOCD_SCRIPTS_HINTS
  "$ENV{HOME}/STM32CubeIDE/plugins/com.st.stm32cube.ide.mcu.debug.openocd_*/resources/openocd/st_scripts")

find_program(OPENOCD openocd HINTS ${_OPENOCD_BIN_HINTS})

if(_OPENOCD_SCRIPTS_HINTS)
  list(GET _OPENOCD_SCRIPTS_HINTS 0 OPENOCD_SCRIPTS_DIR)
endif()

if(OPENOCD AND OPENOCD_SCRIPTS_DIR)
  add_custom_target(run
    COMMAND ${OPENOCD}
      -s ${OPENOCD_SCRIPTS_DIR}
      -f interface/stlink-dap.cfg
      -f target/stm32h5x.cfg
      -c "init"
      -c "arm semihosting enable"
      -c "program $<TARGET_FILE:${BUILD_UNIT_0_NAME}> verify"
      -c "reset run"
    DEPENDS ${BUILD_UNIT_0_NAME}
    COMMENT "Flashing ${BUILD_UNIT_0_NAME}.elf via OpenOCD and streaming semihosting output (Ctrl-C to stop)"
    USES_TERMINAL
    VERBATIM
  )
else()
  message(STATUS "OpenOCD or ST scripts dir not found — 'run' target disabled. "
                 "Expected paths under $ENV{HOME}/STM32CubeIDE/plugins/.")
endif()

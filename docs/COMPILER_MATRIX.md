# GNU GCC Compiler Matrix

The top-level build uses ISO C17 and treats warnings as errors. Vendor SDK/startup code remains an external dependency where the chip cannot boot from portable C alone.

## Host verification

```bash
gcc --version
python3 --version
make check
```

`make check` does not require cross-compilers. It compiles the four embedded ports with host GCC and `PFE_HOST_STUB`, proving their portable interfaces and generated configuration paths without claiming that an x86 binary can run on the boards.

## Linux-class targets

| Target | Native compiler | Common cross-compiler | Example |
|---|---|---|---|
| RPi 5, 64-bit OS | `gcc` | `aarch64-linux-gnu-gcc` | `make CC=aarch64-linux-gnu-gcc build/pfe-agent-rpi5` |
| RPi 4, 32-bit OS | `gcc` | `arm-linux-gnueabihf-gcc` | `make CC=arm-linux-gnueabihf-gcc build/pfe-agent-rpi4` |
| RPi 4, 64-bit OS | `gcc` | `aarch64-linux-gnu-gcc` | same target with AArch64 compiler |
| BeagleBone Black | `gcc` | `arm-linux-gnueabihf-gcc` | `make CC=arm-linux-gnueabihf-gcc build/pfe-agent-beaglebone-black` |
| STM32MP135F-DK | `gcc` | `arm-linux-gnueabihf-gcc` | `make CC=arm-linux-gnueabihf-gcc build/pfe-agent-stm32mp135` |

Cross-built binaries must be copied to a compatible target root filesystem. Native compilation on each board is the simplest path when GCC is available.

## Raspberry Pi Pico / RP2040

Prerequisites:

- Raspberry Pi Pico C/C++ SDK
- CMake
- GNU Arm Embedded compiler (`arm-none-eabi-gcc`)

```bash
export PICO_SDK_PATH=/absolute/path/to/pico-sdk
make -C boards/rpi_pico
```

With a GUI-generated header:

```bash
make -C boards/rpi_pico CONFIG_HEADER="$PWD/generated/embedded/pfe-rpi-pico-board_config.h"
```

Outputs include ELF, UF2, BIN, and map artifacts produced by the Pico SDK. Official SDK setup: <https://www.raspberrypi.com/documentation/microcontrollers/c_sdk.html>.

## NXP Freedom FRDM-K64F

The board Makefile creates a portable GNU Arm static library:

```bash
make -C boards/frdm_k64f
```

Link `libpfe_frdm_k64f.a`, `mcux_uart_hooks.c`, the MCUXpresso SDK board/startup sources, device linker script, and SDK libraries in an `armgcc` FRDM-K64F project. SDK releases can differ in generated startup and console files, so those are not copied into this repository.

```bash
make -C boards/frdm_k64f \
  CONFIG_HEADER="$PWD/generated/embedded/pfe-frdm-k64f-board_config.h"
```

Official MCUXpresso GNU Arm build guidance: <https://mcuxpresso.nxp.com/mcuxsdk/latest/html/middleware/usb/docs/MCUXSDKUSBSUG/topics/build_the_usb_examples_in_mcuxpresso_sdk.html>.

## TI MSP430FR5994 LaunchPad

Install TI’s MSP430 GNU compiler and support files, then:

```bash
make -C boards/msp430fr5994 \
  MSP430_GCC_SUPPORT_FILES=/absolute/path/to/msp430-gcc-support-files
```

Generated configuration:

```bash
make -C boards/msp430fr5994 \
  MSP430_GCC_SUPPORT_FILES=/absolute/path/to/msp430-gcc-support-files \
  CONFIG_HEADER="$PWD/generated/embedded/pfe-msp430-board_config.h"
```

The reference clock/UART initialization supports 9600 baud and deliberately enforces the MSP memory limits. Official tool page: <https://www.ti.com/tool/MSP430-GCC-OPENSOURCE>.

## Digilent Nexys A7 / MicroBlaze

Create an FPGA design containing at least MicroBlaze, memory, clock/reset, and AXI UARTLite; export a Vitis standalone BSP. In a Vitis command shell where `mb-gcc` is available:

```bash
make -C boards/nexys_a7_microblaze \
  BSP_DIR=/absolute/path/to/standalone_bsp \
  CONFIG_HEADER="$PWD/generated/embedded/pfe-nexys-a7-board_config.h"
```

The UARTLite baud is fixed by the FPGA hardware design and must match the generated 115200-baud reference value. Official compiler reference: <https://docs.amd.com/r/en-US/ug1400-vitis-embedded/MicroBlaze-Compiler>.

## Cleaning

```bash
make clean
make -C boards/rpi_pico clean
make -C boards/frdm_k64f clean
make -C boards/msp430fr5994 clean
make -C boards/nexys_a7_microblaze clean
```

Board-level `clean` removes only that board’s local `build` directory. The top-level command removes only the project’s generated host build and Python bytecode caches.

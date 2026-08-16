# Universal Packet Forwarding Engine — C Reference Project

This repository is a buildable C17 reference implementation for forwarding framed data among:

- Raspberry Pi 5
- Raspberry Pi 4
- BeagleBone Black
- Raspberry Pi Pico / RP2040
- NXP Freedom FRDM-K64F
- TI MSP430FR5994 LaunchPad
- STM32MP135F-DK / Cortex-A7 Linux
- Digilent Nexys A7 with a MicroBlaze soft processor

The shared engine is compiled with GNU GCC-family compilers. A Python 3/Tkinter desktop application configures hardware nodes, enabled capabilities, routing matches, egress paths, QoS, peers, serial settings, and deployment epochs.

> Assumptions: “NXP Freedom” is represented by FRDM-K64F, and “MSP Dev Kit” by MSP430FR5994 LaunchPad. The portable core can be moved to another Freedom or MSP board by replacing its board port.

## What is implemented

- Portable C17 PFE1 frame codec with network byte order, header CRC32C, payload CRC32C, TTL, sequence, epoch, protocol, service, flags, and QoS metadata.
- Deterministic route matching with wildcard fields, drop/mirror flags, QoS override, bounded tables, and loop protection.
- COBS-delimited serial transport for binary-safe UART links.
- Linux agent for all four Linux-class boards: UDP data plane, optional UART adapter, TCP control/status plane, validation, staged `PREPARE`, and atomic local `COMMIT`.
- Bare-metal/standalone UART runtimes for Pico, FRDM-K64F, MSP430FR5994, and Nexys A7/MicroBlaze.
- Tkinter GUI and command-line generator using only the Python standard library.
- Unit tests, four embedded host-stub builds, configuration validation, and a live loopback integration test.

The shipped physical adapters are UDP/IPv4 and UART. Protocol IDs for SPI, I2C, CAN/CAN-FD, GPIO, Modbus, Ethernet, IPv4/IPv6, and custom payloads are implemented in the common envelope and routing model. To receive directly from one of those buses, connect its driver at the documented adapter boundary in `pfe_board_port.h` or the Linux agent; see [Porting Guide](docs/PORTING_GUIDE.md). “Any protocol” therefore means any payload the installed adapter can ingest—not automatic electrical compatibility with every bus.

For Nexys A7, the C program runs on MicroBlaze and is built by `mb-gcc`; an FPGA bitstream containing MicroBlaze, memory, and UARTLite is still required. C source does not replace the FPGA RTL/hardware design.

## Architecture

```mermaid
flowchart TD
    A["UDP or UART ingress"] --> B["Decode + CRC + TTL"]
    B --> C["Route policy match"]
    C --> D["QoS / drop / mirror"]
    D --> E["UDP or UART egress"]
    F["Python configurator"] --> C
    F --> G["Linux runtime config"]
    F --> H["Embedded C header"]
    classDef ingress fill:#dbeafe,stroke:#2563eb,color:#0f172a
    classDef core fill:#dcfce7,stroke:#16a34a,color:#0f172a
    classDef policy fill:#fef3c7,stroke:#d97706,color:#0f172a
    classDef config fill:#f3e8ff,stroke:#9333ea,color:#0f172a
    class A,E ingress
    class B,D core
    class C policy
    class F,G,H config
```

## Quick start on Linux

Install GNU Make/GCC, Python 3, and Tkinter. On Debian-family systems these are normally provided by `build-essential`, `python3`, and `python3-tk`.

```bash
make all
make check
make gui
```

`make check` performs:

1. strict C compilation with `-Wall -Wextra -Wpedantic -Werror`;
2. portable unit tests;
3. all four Linux configuration checks;
4. Python syntax and project-model validation;
5. all four embedded host-stub builds; and
6. an actual UDP forwarding/control-plane integration test on loopback.

## Run one Linux agent

```bash
./build/pfe-agent-rpi5 --config config/examples/rpi5.pfe --validate
./build/pfe-agent-rpi5 --config config/examples/rpi5.pfe
```

In another terminal, query its control service:

```bash
python3 gui/deploy.py 127.0.0.1 9301 status
```

The example configurations use loopback peer addresses so they are safe for one-host experimentation. Change each node’s `host` in the GUI to the actual management/data-plane address before a multi-board deployment.

## GUI workflow

```bash
python3 gui/pfe_gui.py
```

1. Add or edit all hardware nodes and enable only physically available features.
2. Add routes. Each route is installed on one owner node and matches source node, source endpoint, protocol, and destination service.
3. Validate the project.
4. Save the JSON project.
5. Generate target files. Linux nodes receive `.pfe` files; embedded nodes receive `*-board_config.h` files.
6. Use **Deployment → Two-phase deploy** for already-running Linux agents. Listener/serial device changes require process restart by design.
7. Rebuild and flash embedded targets with their generated header.

The supplied project is [config/example-project.json](config/example-project.json). The model can also be used without the GUI:

```bash
python3 gui/config_model.py validate config/example-project.json
python3 gui/config_model.py generate config/example-project.json generated
```

## GNU compiler targets

| Hardware | C execution environment | GNU compiler | Repository target |
|---|---|---|---|
| Raspberry Pi 5 | Linux | `gcc` or `aarch64-linux-gnu-gcc` | `build/pfe-agent-rpi5` |
| Raspberry Pi 4 | Linux | `gcc`, `arm-linux-gnueabihf-gcc`, or `aarch64-linux-gnu-gcc` | `build/pfe-agent-rpi4` |
| BeagleBone Black | Linux | `gcc` or `arm-linux-gnueabihf-gcc` | `build/pfe-agent-beaglebone-black` |
| STM32MP135F-DK | Linux on Cortex-A7 | `gcc` or `arm-linux-gnueabihf-gcc` | `build/pfe-agent-stm32mp135` |
| Raspberry Pi Pico | Pico SDK | `arm-none-eabi-gcc` | `make -C boards/rpi_pico` |
| FRDM-K64F | MCUXpresso SDK/BSP | `arm-none-eabi-gcc` | `make -C boards/frdm_k64f` |
| MSP430FR5994 | Bare metal | `msp430-elf-gcc` | `make -C boards/msp430fr5994` |
| Nexys A7 | MicroBlaze standalone BSP | `mb-gcc` | `make -C boards/nexys_a7_microblaze` |

See [Compiler Matrix](docs/COMPILER_MATRIX.md) for exact commands and vendor prerequisites.

## Repository map

| Path | Purpose |
|---|---|
| `common/` | Portable frame, CRC, COBS, queue, route, config, and node engine |
| `platform/posix/` | Linux sockets, serial, control service, and agent |
| `platform/embedded/` | Hardware-neutral embedded runtime and UART framer |
| `boards/linux/` | RPi5, RPi4, BeagleBone, and STM32MP135 feature profiles |
| `boards/*/` | Per-board main, hardware port, default config, and cross-build files |
| `gui/` | Tkinter GUI, JSON model/generator, and deployment client |
| `config/` | Eight-node example project and Linux examples |
| `tests/` | C unit tests and live integration smoke test |
| `systemd/` | Hardened service template for Linux installations |
| `docs/` | User manual, protocol, setup, compiler, architecture, and porting guides |

## Production-hardening boundary

This is an engineering reference, not a certified safety/security product. The control plane is intentionally simple TCP with no built-in authentication or encryption. Bind it to a trusted management network or loopback, firewall it, or place it behind mutually authenticated TLS/VPN before field deployment. Add persistence, signed configurations, watchdog integration, rate limiting, per-QoS queues, authenticated firmware/configuration updates, fuzzing, and target-specific fault recovery to meet your product’s threat and safety model.

## Documentation

- [User Manual](docs/USER_MANUAL.md)
- [Architecture](docs/ARCHITECTURE.md)
- [Compiler Matrix](docs/COMPILER_MATRIX.md)
- [Hardware Setup](docs/HARDWARE_SETUP.md)
- [PFE1 Wire Protocol](docs/WIRE_PROTOCOL.md)
- [Porting Guide](docs/PORTING_GUIDE.md)
- [Implementation Plan and Status](IMPLEMENTATION_PLAN.md)

## License

MIT; see [LICENSE](LICENSE).

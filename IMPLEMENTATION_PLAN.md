# Implementation Plan and Status

## Source specification

The implementation follows the [Universal Heterogeneous Packet Forwarding Engine architecture specification](https://app.notion.com/p/3bebddf0494c80aa8e10e1f024991815). The software-specific decisions below make that architecture executable while keeping hardware-specific SDK code isolated.

## Locked assumptions

| Ambiguous requirement | Reference selection | Replacement boundary |
|---|---|---|
| NXP Freedom board | FRDM-K64F, Cortex-M4F | Replace `boards/frdm_k64f/board_port.c` and its BSP hooks |
| MSP development kit | MSP430FR5994 LaunchPad | Replace `boards/msp430fr5994/board_port.c` and memory limits |
| Nexys A7 C execution | MicroBlaze soft CPU in FPGA fabric | Regenerate the Vitis BSP/bitstream; retain the common C engine |
| STM32 ARM A7 kit | STM32MP135F-DK running Linux | Use the POSIX agent and board profile |
| “Any protocol/channel” | Common typed envelope plus pluggable physical adapters | UDP and UART supplied; other physical adapters attach at the same boundary |

## Work packages

| Work package | Deliverable | Status |
|---|---|---|
| Portable core | C17 frame codec, CRC32C, COBS, routes, bounded ring, node engine | Complete |
| Linux runtime | UDP data plane, UART adapter, TCP control/status, four profiles | Complete |
| Embedded runtime | Non-blocking UART/COBS engine, heartbeat, bounded compile-time limits | Complete |
| RPi Pico | Pico SDK board port and CMake build | Complete |
| FRDM-K64F | GNU Arm library and MCUXpresso debug-UART hooks | Complete; final BSP link is project-specific |
| MSP430FR5994 | Bare-metal clock/UART/timer port and `msp430-elf-gcc` build | Complete |
| Nexys A7 | MicroBlaze UARTLite port and `mb-gcc` build | Complete; bitstream/BSP required |
| Configuration | JSON model, validation, Linux config and embedded-header generator | Complete |
| Desktop UI | Tkinter node/feature/route editor and deployment/status workflow | Complete |
| Verification | Unit, strict compiler, host-stub, config, and live integration checks | Complete |
| Documentation | README, user, protocol, setup, compiler, architecture, porting guides | Complete |

## Acceptance checks

Run `make check`. A release is acceptable when it reports:

- `All PFE core tests passed.`
- every Linux example as configuration-valid;
- the eight-node GUI project as valid;
- successful compilation of all embedded host stubs; and
- `Integration smoke passed: UDP forward, CRC decode, STATUS, PREPARE, COMMIT.`

Cross-compilation and board flashing remain hardware-lab checks because the vendor SDKs, physical boards, and generated FPGA BSP are external inputs.

## Recommended next increments

1. Add Linux SocketCAN, `spidev`, and `i2c-dev` adapters behind a uniform adapter registry.
2. Add per-QoS bounded queues, scheduling, backpressure, and measurable latency budgets.
3. Persist the last committed configuration and implement startup rollback.
4. Protect the control plane with mutual authentication and signed configuration artifacts.
5. Add fragmentation/reassembly for paths smaller than the configured PFE frame size.
6. Add hardware-in-the-loop tests for each UART and vendor BSP.
7. Add FPGA RTL accelerators only after profiling demonstrates a bottleneck.

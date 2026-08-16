# Hardware Setup

## Electrical baseline

- The reference MCU UARTs are 3.3 V TTL-level interfaces unless your carrier/transceiver states otherwise.
- Cross TX to RX, RX to TX, and connect grounds.
- Never attach a TTL UART directly to legacy ±12 V RS-232.
- Confirm pin multiplexing, jumpers, console ownership, and voltage before power-up.
- Use a level shifter, isolated transceiver, or differential physical layer where required; COBS/PFE framing remains above it.

## Reference UART endpoints

| Target | Reference implementation | Default |
|---|---|---|
| Raspberry Pi Pico | UART0, GPIO0 TX / GPIO1 RX | 115200, 8-N-1; generated baud accepted by `uart_init` |
| MSP430FR5994 LaunchPad | eUSCI_A0, P2.0 TX / P2.1 RX | 9600, 8-N-1; enforced by build |
| FRDM-K64F | MCUXpresso debug console hooks | 115200 expected; verify generated board console |
| Nexys A7/MicroBlaze | AXI UARTLite instance 0 | 115200 expected; fixed in FPGA design |
| Linux boards | termios device in `serial_path` | Selected supported baud, raw 8-N-1 |

The FRDM and Nexys pin assignments come from the vendor BSP/FPGA hardware design rather than the portable repository. Update those external designs or replace the hooks when using another connector.

## Linux serial permissions

Find the device and its owning group:

```bash
ls -l /dev/ttyUSB0
id
```

Add the service user to the distribution’s serial-device group, then log in again or restart the service. Avoid running the agent as root solely for device access. Stable udev symlinks are preferable to enumeration-dependent `/dev/ttyUSB0` names.

## Network layout

Each Linux agent needs:

- one UDP data port reachable from its configured peers; and
- one TCP control port reachable only from authorized management hosts.

Use fixed management/data-plane addresses or working DNS. The current POSIX helper accepts IPv4 host strings. If a host runs multiple agents, every local data/control port pair must be unique.

Do not use the loopback addresses from the committed example unchanged across physical boards. Replace `127.0.0.1` with the address each peer can actually reach.

## Board notes

### Raspberry Pi 5 and Raspberry Pi 4

Disable or reassign the Linux serial console before using its UART for PFE. Confirm the correct `/dev/serial*` mapping and 3.3 V GPIO header pins. Ethernet is the recommended inter-Linux backbone.

### BeagleBone Black

Check the selected header pins and device-tree overlay/pin multiplexing. PRU, CAN, SPI, and I2C are advertised as hardware capabilities, but only UDP and termios UART are connected to the reference runtime.

### STM32MP135F-DK

Run the Linux POSIX agent on Cortex-A7. Enable the desired UART and networking interfaces in the OpenSTLinux/device-tree build. The profile records dual-Ethernet and CAN capability, while the supplied runtime path remains UDP/UART.

### Raspberry Pi Pico

The Pico SDK board port initializes UART0 and uses a polling loop. USB stdio is enabled for diagnostics by the CMake build but is not a PFE data adapter. Change `PFE_PICO_UART`, `PFE_PICO_UART_TX_PIN`, and `PFE_PICO_UART_RX_PIN` at compile time if needed.

### NXP FRDM-K64F

`mcux_uart_hooks.c` demonstrates the MCUXpresso debug console. It uses coarse millisecond time and polling. For production, replace it with a dedicated UART/ENET/CAN driver, DMA/interrupt buffering, and a hardware timer.

### MSP430FR5994 LaunchPad

The reference initializes an 8 MHz DCO, a 1 ms Timer_A tick, and eUSCI_A0 at 9600 baud. Verify the backchannel jumpers and board revision. Its 192-byte frame and four-route limit are intentional RAM safeguards.

### Nexys A7

Create a MicroBlaze system with adequate local/external memory and AXI UARTLite. Map UARTLite to the desired board USB-UART pins through the FPGA constraints. The C application requires the exported standalone BSP; FPGA configuration must be loaded before its ELF can run.

## Bring-up order

1. Verify voltage, ground, and idle UART levels.
2. Build and run `make check` on the workstation.
3. Bring up one Linux agent on loopback.
4. Verify the network between two Linux agents.
5. Flash one embedded node with only its upstream route.
6. Confirm heartbeat and counters through the Linux hub.
7. Add service-specific routes incrementally.
8. Introduce additional physical adapters only after frame/route tests pass.

# User Manual

## 1. Purpose and operating model

The Universal Packet Forwarding Engine (PFE) moves typed binary payloads through a mixed Linux, microcontroller, and FPGA system. Every ingress adapter produces a PFE1 frame. The engine validates that frame, matches policy, decrements TTL, applies an optional QoS override, and emits it through another adapter.

The supplied runtime paths are:

- UDP/IPv4 between Linux agents;
- COBS-framed UART between a Linux agent and an embedded target; and
- the same UART path between embedded nodes when the physical topology supplies it.

SPI, I2C, CAN, CAN-FD, GPIO, Modbus, Ethernet, IPv4, IPv6, and custom protocol identifiers are available for classification and policy. A physical bus still needs a driver/adapter that converts its transactions to and from PFE frames. See [Porting Guide](PORTING_GUIDE.md).

## 2. Install the workstation prerequisites

Required for the host build and GUI:

- GNU GCC with C17 support;
- GNU Make;
- Python 3.10 or newer;
- Tkinter for the GUI.

On a Debian/Ubuntu workstation:

```bash
sudo apt update
sudo apt install build-essential python3 python3-tk
```

Then, from the repository root:

```bash
make all
make check
```

The cross-compilers are only necessary when producing target firmware. Their setup is in [Compiler Matrix](COMPILER_MATRIX.md).

## 3. Start the configurator

```bash
python3 gui/pfe_gui.py
```

The default project contains all eight reference hardware targets. Use **File → Open** to load `config/example-project.json` if you want the committed example explicitly.

The window contains:

1. project name and route epoch;
2. a hardware-node table;
3. a route-policy table;
4. validation/deployment output; and
5. commands for validation and target-file generation.

Save the JSON project before deploying so the running state has a durable design source.

## 4. Configure a hardware node

Select a node and choose **Edit**, or choose **Add**.

| Field | Meaning |
|---|---|
| Name | Unique human-readable/configuration name; commas, `=`, and line breaks are prohibited |
| Hardware | One of the eight supplied hardware profiles |
| Node ID | Unique PFE identity, `1..65534` |
| Deployment host | Address the GUI uses to reach a Linux agent; also advertised to Linux peers |
| Bind address | Local Linux listen address, commonly `0.0.0.0` or a dedicated interface address |
| UDP data port | One-PFE-frame-per-datagram ingress port |
| TCP control port | `PING`, `STATUS`, `PREPARE`, `COMMIT`, and `ABORT` service |
| Serial device | Linux path such as `/dev/ttyUSB0`; blank disables the serial adapter |
| Serial baud | Link speed; validated against the reference board port |
| Serial endpoint | Logical local endpoint used by routes that emit to the serial adapter |
| Hub node | Parent/gateway node for an embedded target |
| Heartbeat ms | Embedded heartbeat period; zero disables it |
| Enabled features | Hardware capability metadata and generation validation |

Linux-only fields may remain zero/blank on embedded targets. Conversely, hub and heartbeat are compile-time settings for embedded targets.

Feature checkboxes describe which hardware interfaces are enabled in the design. They do not load a Linux kernel driver, alter a device tree, or synthesize an FPGA peripheral. The shipped UDP/UART adapters are immediately executable; other enabled features identify intended adapter work.

## 5. Create routing policy

Choose **Add** under Routing Policy.

| Field | Match/action behavior |
|---|---|
| Installed on node | Owner whose table contains this route |
| Route ID | Unique `1..65534` within that owner |
| Match source node | Exact origin, or `ANY`/`*` |
| Match source endpoint | Exact ingress/source endpoint, or wildcard |
| Match protocol | PFE protocol class, or `ANY` |
| Match destination service | Logical service, or wildcard |
| Egress node | Remote Linux peer, or the local owner for a local serial adapter |
| Egress endpoint | Logical destination adapter/channel |
| QoS override | Preserve with `KEEP`, or assign a class |
| DROP | Consume the matching route without output |
| MIRROR | Marks diagnostic policy; fan-out is formed by multiple matching routes |

Routes are scanned in table order and every match is considered, up to the target’s bounded match limit. Create two matching routes to duplicate traffic to two destinations. Create a drop route only when no later matching route should produce another copy.

### 5.1 Linux-to-Linux example

On node 1, forward UART-class telemetry from source node 20 to Linux node 2:

```text
owner=1, source=20, endpoint=ANY, protocol=UART, service=100,
egress-node=2, egress-endpoint=1, qos=KEEP
```

The generator adds node 2 as a UDP peer using node 2’s deployment host and data port.

### 5.2 Linux-to-embedded serial example

If an MCU is physically attached to node 1’s configured serial device, the route’s egress node is **1**, not the remote MCU ID, and its egress endpoint equals node 1’s serial endpoint. Use destination service to select the MCU-side consumer.

The Linux agent interprets a local egress as a local adapter. A remote egress is sent by UDP and therefore must identify a Linux peer.

### 5.3 Embedded-to-hub example

Install a route on MCU node 20 with source node 20 and egress node 1. The generated embedded header creates the peer metadata and the board port emits the PFE frame over UART. The Linux hub receives a frame whose source still equals 20 and can apply its own routes.

## 6. Validate and generate

Select **Configuration → Validate**. Validation checks:

- project and epoch ranges;
- unique names, keys, node IDs, and route IDs;
- hardware/feature compatibility;
- target serial speeds;
- Linux address/port rules;
- route field ranges and enumerations;
- existence and type of egress peers;
- route and peer capacity per target; and
- embedded hub existence.

Then select **Generate target files** and choose an empty or dedicated output directory. The generator creates:

```text
output/
  linux/
    <node-name>.pfe
  embedded/
    <node-name>-board_config.h
  manifest.json
```

The equivalent command-line workflow is:

```bash
python3 gui/config_model.py validate config/example-project.json
python3 gui/config_model.py generate config/example-project.json generated
```

## 7. Build and run Linux targets

Build all Linux profiles:

```bash
make linux
```

Copy the correct binary and generated config to each board. Example for RPi 5:

```bash
sudo install -m 0755 build/pfe-agent-rpi5 /usr/local/bin/pfe-agent-rpi5
sudo install -d -m 0755 /etc/pfe /var/lib/pfe
sudo install -m 0644 generated/linux/pfe-rpi5-hub.pfe /etc/pfe/rpi5.pfe
/usr/local/bin/pfe-agent-rpi5 --config /etc/pfe/rpi5.pfe --validate
sudo /usr/local/bin/pfe-agent-rpi5 --config /etc/pfe/rpi5.pfe
```

Use only the privileges required to open the selected serial device. Prefer a device group/udev rule instead of root.

### 7.1 systemd

The supplied template expects binary and config names to share an instance name:

```bash
sudo install -m 0644 systemd/pfe-agent@.service /etc/systemd/system/
sudo systemctl daemon-reload
sudo systemctl enable --now pfe-agent@rpi5.service
sudo systemctl status pfe-agent@rpi5.service
```

Review the unit’s paths and sandbox settings for your distribution. If the service requires a serial device, add a dedicated service user and device-group membership.

## 8. Runtime deployment and status

Select a running Linux node and choose **Status**. The JSON response includes name, hardware, node ID, epoch, received/originated/forwarded counters, bytes, route misses, CRC errors, malformed frames, TTL expirations, emit errors, and serial framing errors.

To change only routes, peers, epoch, name, or hardware metadata, choose **Deploy**. The GUI sends a staged configuration, waits for validation, and commits it.

Listener or serial-resource changes are refused at runtime:

- node ID;
- bind address;
- UDP data port;
- TCP control port;
- serial device path; or
- serial baud.

Generate/install the new file and restart the agent for those changes.

**Two-phase deploy to all Linux nodes** prepares all nodes first. If any preparation fails, prepared nodes are aborted. Once commits begin, a network failure can still produce mixed epochs because this reference has no durable distributed rollback. Check status after the operation.

The command-line client offers the same per-node operations:

```bash
python3 gui/deploy.py 192.168.10.11 9301 ping
python3 gui/deploy.py 192.168.10.11 9301 status
python3 gui/deploy.py 192.168.10.11 9301 deploy generated/linux/pfe-rpi5-hub.pfe
```

## 9. Build embedded targets

Generate headers first, then use the exact target instructions in [Compiler Matrix](COMPILER_MATRIX.md). General form:

```bash
make -C boards/<target> CONFIG_HEADER="$PWD/generated/embedded/<node>-board_config.h"
```

Pico produces flashable outputs through the Pico SDK. MSP430 produces an ELF directly. FRDM-K64F produces a library to link with its MCUXpresso SDK startup/BSP. Nexys A7 produces an ELF linked against the supplied MicroBlaze BSP.

The generated header contains the bounded peer/route table and heartbeat/serial metadata. It is compiled into firmware—there is no runtime JSON parser on constrained targets.

## 10. Exercise the data plane

The repository’s automated loopback test is the safest first check:

```bash
make integration
```

Manual sender usage:

```bash
./build/pfe-send HOST PORT SOURCE_NODE SOURCE_ENDPOINT DEST_SERVICE PROTOCOL QOS TEXT
```

Manual receiver:

```bash
./build/pfe-recv PORT
```

These are engineering tools, not load generators. `pfe-send` uses a single sequence number and encodes command-line text as the payload.

## 11. Configuration file reference

The Linux parser accepts one `key=value` per line. Blank lines and lines beginning with `#` are ignored.

| Key | Cardinality | Notes |
|---|---:|---|
| `format` | 1 | Must be `pfe-config-v1` |
| `name`, `hardware` | 1 each | Status metadata |
| `node_id` | 1 | `1..65534` |
| `epoch` | 1 | Nonzero 32-bit value |
| `bind` | 1 | IPv4 address accepted by the POSIX binding helper |
| `data_port`, `control_port` | 1 each | Nonzero and different |
| `serial_path` | 1 | Empty disables serial |
| `serial_baud` | 1 | Supported termios baud |
| `serial_endpoint` | 1 | Local adapter endpoint |
| `peer` | 0..32 | `node_id,host,data_port` |
| `route` | 0..64 | Nine fields documented in [Wire Protocol](WIRE_PROTOCOL.md) |

Unknown keys are errors. The parser does not perform shell expansion, environment substitution, DNS policy, or includes.

## 12. Troubleshooting

| Symptom | Check |
|---|---|
| `Configuration error` | Run the profile with `--validate`; inspect the reported line/key |
| `route references an undefined egress peer` | Add the remote Linux node to the GUI or use a local egress for serial |
| `listener or serial changes require restart` | Install the file and restart instead of runtime commit |
| No UDP forwarding | Confirm peer host/port, owner route, firewall, and source/service/protocol values |
| `route_misses` increasing | Add or correct a route; remember `ANY` maps to `65535` |
| `crc_errors` increasing | Check framing, baud, wiring, and that the sender emits complete PFE1 frames |
| `serial_errors` increasing | Match 8-N-1 baud, use common ground, and avoid RS-232 voltage levels |
| MCU does not link | Supply the vendor startup/BSP/linker script and correct GNU cross-compiler |
| Nexys build cannot find `xuartlite.h` | Point `BSP_DIR` to the generated standalone MicroBlaze BSP |
| GUI will not start | Install Tkinter; verify with `python3 -m tkinter` |

## 13. Security and operational safety

The TCP control service has no authentication or encryption. Keep it on loopback or a restricted management VLAN, apply host firewall rules, or protect it with a mutually authenticated tunnel. Do not expose it directly to an untrusted network.

Use 3.3 V TTL-compatible UART connections, verify board pin multiplexing, and share ground. Do not connect a raw board UART to ±12 V RS-232. For long/noisy links, use appropriate isolated differential transceivers and preserve PFE framing above them.

Before production, establish requirements for watchdogs, brownout recovery, persistent configuration rollback, signed updates, rate limits, queue policy, fault injection, hardware-in-the-loop testing, and any applicable safety certification.

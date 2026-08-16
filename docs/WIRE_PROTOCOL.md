# PFE1 Wire Protocol

## Framing rules

- Multi-byte integers use network byte order (big endian).
- A PFE1 frame is a 44-byte base header, zero or more payload bytes, and a 4-byte payload CRC32C trailer.
- The header contains its own CRC32C at offset 40.
- CRC32C uses the Castagnoli polynomial and the conventional reflected initialization/final XOR implemented in `pfe_crc32c.c`.
- UDP carries exactly one PFE1 frame per datagram.
- UART carries `COBS(PFE1 frame)` followed by a `0x00` delimiter.

## Base header

| Offset | Size | Field | Meaning |
|---:|---:|---|---|
| 0 | 4 | magic | `0x50464531`, ASCII `PFE1` |
| 4 | 1 | version | `1` |
| 5 | 1 | header length | `44` |
| 6 | 2 | flags | Frame flags below |
| 8 | 4 | total length | Header + payload + payload CRC |
| 12 | 2 | source node | Originating node ID |
| 14 | 2 | source endpoint | Origin adapter/channel ID |
| 16 | 2 | destination service | Logical consumer/service ID |
| 18 | 2 | protocol ID | Payload protocol/type |
| 20 | 4 | route epoch | Policy epoch at the latest hop |
| 24 | 4 | sequence | Origin-local sequence number |
| 28 | 8 | timestamp ns | Origin timestamp; synchronization indicated by flag |
| 36 | 1 | TTL | Decremented at each forwarding hop; zero is invalid |
| 37 | 1 | QoS | Scheduling/handling class |
| 38 | 2 | reserved | Must be zero |
| 40 | 4 | header CRC32C | CRC over bytes 0..39 |

The trailer is CRC32C over payload bytes only. An empty payload therefore still has a four-byte CRC trailer.

## Protocol IDs

| Name | ID | Intended payload |
|---|---:|---|
| RAW | 0 | Unclassified binary payload |
| UART | 1 | UART byte stream/chunk |
| SPI | 2 | SPI transaction data |
| I2C | 3 | I2C transaction data |
| CAN | 4 | Classical CAN representation |
| CAN_FD | 5 | CAN-FD representation |
| GPIO | 6 | GPIO event/command representation |
| MODBUS_RTU | 7 | Modbus RTU application data |
| MODBUS_TCP | 8 | Modbus TCP application data |
| ETHERNET | 9 | Ethernet frame or typed Ethernet payload |
| IPV4 | 10 | IPv4 packet |
| IPV6 | 11 | IPv6 packet |
| CUSTOM | 255 | Project-defined data |
| ANY | 65535 | Route wildcard only; do not originate as a concrete protocol |

The protocol ID classifies bytes; it does not serialize bus-specific control information. Define a stable payload schema for each direct SPI/I2C/CAN/GPIO adapter you add.

## QoS values

| Name | Value | Intended use |
|---|---:|---|
| REALTIME | 0 | Lowest-latency bounded traffic |
| COMMAND | 1 | Commands and acknowledgements |
| TELEMETRY | 2 | Measurements and state |
| BULK | 3 | Files, logs, and non-urgent data |
| MIRROR | 4 | Diagnostic copy |
| KEEP | 255 | Route-only value: preserve incoming QoS |

The reference agent records QoS but has one event loop rather than separate schedulers. Add bounded per-QoS queues before treating these values as latency guarantees.

## Frame flags

| Bit | Constant | Meaning |
|---:|---|---|
| 0 | `ACK_REQUESTED` | Origin requests an application acknowledgement |
| 1 | `ACK` | Frame is an acknowledgement |
| 2 | `FRAGMENT` | Payload is a fragment; reassembly extension required |
| 3 | `ENCRYPTED` | Payload is protected by a project-defined scheme |
| 4 | `REPLAY` | Diagnostic/replayed traffic |
| 5 | `TIMESTAMP_SYNCED` | Timestamp is synchronized to a shared time base |

The reference codec preserves flags but does not implement ACK, cryptography, or reassembly semantics.

## Route record

Linux configuration route records contain nine decimal fields:

```text
route=route_id,source_node,source_endpoint,protocol_id,destination_service,egress_node,egress_endpoint,qos_override,flags
```

`source_node`, `source_endpoint`, `protocol_id`, and `destination_service` accept `65535` as wildcard. Route flags are `1` for drop and `2` for mirror; combine bits arithmetically. `qos_override=255` preserves the input.

## Versioning rule

Decoders reject an unknown version or header size. Add a new version for incompatible field/layout changes; do not silently reinterpret version 1. Reserved fields must remain zero so later versions can detect accidental ambiguity.

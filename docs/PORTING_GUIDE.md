# Porting and Adapter Guide

## Add another Linux board profile

If the board runs POSIX Linux and uses UDP/termios UART, no new forwarding engine is needed.

1. Copy a directory under `boards/linux/`.
2. Return a unique profile name, hardware key, default config path, and feature bitmask.
3. Add a top-level Makefile agent target.
4. Add the hardware profile to `gui/config_model.py`.
5. Add a generated configuration and validation command.

Compile with the target’s GNU Linux compiler. The profile feature mask is reported at startup and documents capability; it does not instantiate new drivers.

## Add another embedded board

Implement the five functions in `platform/embedded/pfe_board_port.h`:

```c
void pfe_board_init(void);
uint64_t pfe_board_now_ns(void);
pfe_status_t pfe_board_receive_frame(uint8_t *frame,
                                     size_t frame_capacity,
                                     size_t *frame_length);
pfe_status_t pfe_board_send_frame(uint16_t endpoint,
                                  const uint8_t *frame,
                                  size_t frame_length);
void pfe_board_idle(void);
```

Also return a diagnostic board name. Receive must be non-blocking: return `PFE_ERR_NOT_FOUND` when no complete frame is ready. Send must either emit the complete frame or return an error. Never return a partial frame as success.

Use `pfe_uart_framer` when the physical path is UART. It handles COBS and delimiter recovery. A DMA/interrupt driver can feed the same read/write callbacks.

Create:

- `main.c` using `pfe_board_build_config` and `pfe_embedded_app_run`;
- a default `board_config.h`;
- a GNU GCC-family Makefile/CMake target;
- a `PFE_HOST_STUB` branch for interface verification; and
- appropriate frame/route/peer compile-time limits.

## Add a Linux physical adapter

The current agent directly polls UDP, TCP control, and one serial descriptor. A scalable extension should introduce an adapter registry with operations equivalent to:

```c
typedef struct {
    int (*open)(void *context, const void *settings);
    int (*poll_fd)(void *context);
    pfe_status_t (*receive)(void *context, uint8_t *frame,
                            size_t capacity, size_t *length);
    pfe_status_t (*send)(void *context, uint16_t endpoint,
                         const uint8_t *frame, size_t length);
    void (*close)(void *context);
} pfe_adapter_ops_t;
```

Register adapter instances by endpoint and have the egress callback dispatch by endpoint. Keep bus-specific syscalls/structures outside the common engine.

Suggested Linux backends:

- SocketCAN for CAN/CAN-FD;
- `/dev/spidev*` for SPI;
- `/dev/i2c-*` for I2C;
- `libgpiod` or GPIO character devices for GPIO events;
- raw/packet sockets only when full Ethernet frames are required.

Define an explicit payload schema containing address, operation, flags, lengths, and status for transaction-oriented buses. Do not treat raw SPI/I2C bytes as self-describing.

## Add a protocol identifier

1. Allocate a stable numeric ID without changing existing values in `pfe_protocol.h`.
2. Add it to `PROTOCOL_IDS` in `gui/config_model.py`.
3. Document the payload schema and byte order.
4. Add encode/decode tests for that schema.
5. Decide whether wildcard routes should accept it and whether it needs fragmentation.

Use `CUSTOM=255` during private experimentation, but publish a schema/version before multiple subsystems depend on it.

## Memory and timing

`pfe_node_t` embeds its complete configuration, and forwarding uses a frame-sized stack buffer for each route emission. On small targets:

- reduce `PFE_MAX_FRAME_SIZE`, routes, matches, peers, and text fields;
- inspect the compiler map and stack high-water mark;
- avoid recursion and heap allocation;
- bound interrupt/DMA queues;
- define an overflow policy; and
- use a monotonic timestamp source.

The MSP profile demonstrates conservative limits. Larger frames may require moving work buffers into statically allocated runtime storage.

## Reliability extensions

The PFE1 header reserves ACK, fragment, encrypted, replay, and synchronized-timestamp flags. Implement those as explicit layers:

- sequence windows and duplicate suppression;
- ACK timeout/retry state by QoS;
- fragment identifiers, offsets, bounded reassembly, and expiry;
- authenticated encryption with key/nonce lifecycle;
- persistent configuration generations and rollback; and
- watchdog heartbeats that distinguish link, route, and application health.

Never infer delivery guarantees merely because an ACK flag exists.

## Required verification for a new port

1. Build with the strict warning set.
2. Add a host-stub build.
3. Run common unit tests unchanged.
4. Round-trip PFE1/COBS through the actual adapter.
5. Inject bad CRCs, short frames, oversized frames, bad versions, and TTL 1.
6. Test route miss, drop, fan-out, and egress failure counters.
7. Power-cycle during configuration/firmware update.
8. Saturate ingress and prove the documented overflow/backpressure behavior.
9. Measure end-to-end latency by QoS under load.
10. Record the board, SDK, compiler, linker script, and pin/clock revision.

# Architecture

## Design objective

The forwarding engine normalizes data from heterogeneous links into one bounded PFE1 frame. Route policy then decides where the frame goes without teaching the routing core about UART registers, sockets, FPGA IP, or a vendor SDK.

```mermaid
flowchart TB
    subgraph Sources["Ingress adapters"]
        U["UART + COBS"]
        N["UDP datagram"]
        X["Future bus adapter"]
    end
    U --> V["PFE1 validation"]
    N --> V
    X --> V
    V --> R["Bounded route table"]
    R --> Q["TTL + epoch + QoS"]
    Q --> S["UART egress"]
    Q --> T["UDP egress"]
    Q --> D["Drop / mirror"]
    classDef adapter fill:#dbeafe,stroke:#2563eb,color:#111827
    classDef core fill:#dcfce7,stroke:#16a34a,color:#111827
    classDef policy fill:#fef3c7,stroke:#d97706,color:#111827
    class U,N,X,S,T adapter
    class V,Q core
    class R,D policy
```

## Component boundaries

| Component | Responsibility | Hardware knowledge |
|---|---|---|
| `pfe_protocol` | Encode/decode PFE1, byte order, length, CRC, TTL validity | None |
| `pfe_route` | Wildcard match and deterministic table order | None |
| `pfe_node` | Origin/forward, TTL decrement, epoch/QoS update, counters | None |
| `pfe_config` | Parse/validate bounded Linux runtime configuration | POSIX file loading only in full version |
| `pfe_cobs` | Binary-safe serial block encoding | None |
| `pfe_ring` | Fixed-capacity record queue and explicit overflow policy | None |
| POSIX agent | UDP, termios UART, poll loop, TCP control plane | Linux/POSIX |
| Embedded runtime | Poll board port, forward frames, originate heartbeat | Abstract board callbacks |
| Board port | Time, UART read/write, initialization and idle behavior | Board/BSP specific |
| Python configurator | Project validation, code/config generation, deployment | Hardware profile metadata |

## Runtime roles

Linux-class devices run a configurable forwarding agent. Microcontrollers and MicroBlaze run a bounded standalone loop with a compile-time route table. This split avoids dynamic allocation and text parsing on small targets while preserving the same frame and route semantics.

```mermaid
flowchart LR
    C["GUI project"] --> L["Linux .pfe"]
    C --> H["Embedded header"]
    L --> A["Running agent"]
    H --> B["GNU cross-build"]
    B --> F["Flash / FPGA load"]
    classDef config fill:#f3e8ff,stroke:#9333ea,color:#111827
    classDef runtime fill:#dcfce7,stroke:#16a34a,color:#111827
    class C,L,H config
    class A,B,F runtime
```

## Forwarding sequence

1. An ingress adapter returns exactly one PFE frame.
2. The decoder checks minimum/maximum size, magic, version, declared length, reserved field, header CRC32C, TTL, and payload CRC32C.
3. The route table is scanned in configuration order. A field equals the frame value or `65535` (`ANY`).
4. Every matching route is processed, up to the compile-time match bound.
5. `DROP` consumes that match. Other matches decrement TTL, stamp the local route epoch, optionally override QoS, re-encode CRCs, and invoke the egress callback.
6. Counters record receive, origin, forward, byte, miss, CRC, malformed, TTL, and emit outcomes.

Multiple normal matches implement fan-out. A `MIRROR` flag is carried in route policy metadata, while fan-out occurs because every match emits. Ordering is deterministic, not priority-based.

## Control plane

The Linux agent accepts one command per TCP connection:

```mermaid
sequenceDiagram
    participant G as GUI
    participant A as Agent
    G->>A: PREPARE length + config
    A-->>G: READY epoch
    Note over A: Parsed and validated; inactive
    G->>A: COMMIT
    A-->>G: COMMITTED
    Note over A: Route/peer policy swapped locally
```

`PING` and `STATUS` are read-only. `ABORT` clears the staged configuration. `PREPARE` refuses changes to the node ID, listener addresses/ports, serial device, or baud because those resources would require safe close/reopen coordination. Restart the service after changing them.

The GUI’s all-node deployment prepares every Linux agent before beginning commits. If preparation fails, it aborts each prepared node. A failure after some commits can still leave a mixed epoch; production systems should add durable transaction coordination and rollback.

## Bounded resources

| Build | Frame | Routes | Matches | Peers |
|---|---:|---:|---:|---:|
| Linux default | 4096 bytes | 64 | 16 | 32 |
| FRDM-K64F | 1024 bytes | 16 | 8 | 8 |
| Pico | 512 bytes | 8 | 4 | 4 |
| MSP430FR5994 | 192 bytes | 4 | 2 | 2 |
| Nexys A7/MicroBlaze | 1024 bytes | 16 | 8 | 8 |

These are compile-time limits, not negotiated link MTUs. All participants on a path must accept the transmitted frame size. Fragmentation flags are reserved in PFE1 but reassembly is not included in this reference.

## Robustness mechanisms

- No heap allocation in the C forwarding path.
- Explicit capacities and error returns.
- CRC on header and payload.
- TTL loop protection.
- Route epochs for configuration observability.
- Strict text parser and semantic validation.
- Staged local activation.
- Non-blocking Linux event loop and non-blocking embedded receive polling.
- Recoverable serial framing using COBS and a zero delimiter.
- Signal-aware Linux shutdown.

Authentication, encryption, persistent rollback, retransmission, fragmentation, per-QoS queues, and watchdog policy are deliberate product-level extensions rather than hidden claims of this reference.

#ifndef PFE_PROTOCOL_H
#define PFE_PROTOCOL_H

#include <stddef.h>
#include <stdint.h>

#include "pfe_status.h"

#define PFE_MAGIC_U32 0x50464531u
#define PFE_WIRE_VERSION 1u
#define PFE_BASE_HEADER_SIZE 44u
#define PFE_CRC_TRAILER_SIZE 4u
#define PFE_DEFAULT_TTL 8u
#ifndef PFE_MAX_FRAME_SIZE
#define PFE_MAX_FRAME_SIZE 4096u
#endif
#define PFE_MAX_PAYLOAD_SIZE (PFE_MAX_FRAME_SIZE - PFE_BASE_HEADER_SIZE - PFE_CRC_TRAILER_SIZE)

#define PFE_FLAG_ACK_REQUESTED 0x0001u
#define PFE_FLAG_ACK 0x0002u
#define PFE_FLAG_FRAGMENT 0x0004u
#define PFE_FLAG_ENCRYPTED 0x0008u
#define PFE_FLAG_REPLAY 0x0010u
#define PFE_FLAG_TIMESTAMP_SYNCED 0x0020u

typedef enum {
    PFE_PROTOCOL_RAW = 0,
    PFE_PROTOCOL_UART = 1,
    PFE_PROTOCOL_SPI = 2,
    PFE_PROTOCOL_I2C = 3,
    PFE_PROTOCOL_CAN = 4,
    PFE_PROTOCOL_CAN_FD = 5,
    PFE_PROTOCOL_GPIO = 6,
    PFE_PROTOCOL_MODBUS_RTU = 7,
    PFE_PROTOCOL_MODBUS_TCP = 8,
    PFE_PROTOCOL_ETHERNET = 9,
    PFE_PROTOCOL_IPV4 = 10,
    PFE_PROTOCOL_IPV6 = 11,
    PFE_PROTOCOL_CUSTOM = 255
} pfe_protocol_id_t;

typedef enum {
    PFE_QOS_REALTIME = 0,
    PFE_QOS_COMMAND = 1,
    PFE_QOS_TELEMETRY = 2,
    PFE_QOS_BULK = 3,
    PFE_QOS_MIRROR = 4
} pfe_qos_t;

typedef struct {
    uint16_t flags;
    uint16_t source_node;
    uint16_t source_endpoint;
    uint16_t destination_service;
    uint16_t protocol_id;
    uint32_t route_epoch;
    uint32_t sequence;
    uint64_t timestamp_ns;
    uint8_t ttl;
    uint8_t qos;
} pfe_header_t;

typedef struct {
    pfe_header_t header;
    const uint8_t *payload;
    size_t payload_length;
} pfe_frame_view_t;

pfe_status_t pfe_frame_encode(const pfe_header_t *header,
                              const uint8_t *payload,
                              size_t payload_length,
                              uint8_t *output,
                              size_t output_capacity,
                              size_t *output_length);

pfe_status_t pfe_frame_decode(const uint8_t *frame,
                              size_t frame_length,
                              pfe_frame_view_t *view);

size_t pfe_frame_wire_size(size_t payload_length);

#endif

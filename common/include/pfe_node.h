#ifndef PFE_NODE_H
#define PFE_NODE_H

#include <stddef.h>
#include <stdint.h>

#include "pfe_config.h"
#include "pfe_protocol.h"
#include "pfe_route.h"
#include "pfe_status.h"

typedef struct {
    uint64_t frames_received;
    uint64_t frames_originated;
    uint64_t frames_forwarded;
    uint64_t bytes_forwarded;
    uint64_t route_misses;
    uint64_t crc_errors;
    uint64_t malformed_frames;
    uint64_t ttl_expired;
    uint64_t emit_errors;
} pfe_node_stats_t;

typedef pfe_status_t (*pfe_emit_fn)(void *context,
                                    const pfe_route_t *route,
                                    const uint8_t *frame,
                                    size_t frame_length);

typedef struct {
    pfe_node_config_t config;
    pfe_node_stats_t stats;
    uint32_t next_sequence;
} pfe_node_t;

void pfe_node_init(pfe_node_t *node, const pfe_node_config_t *config);
pfe_status_t pfe_node_apply_config(pfe_node_t *node, const pfe_node_config_t *config);
pfe_status_t pfe_node_forward_frame(pfe_node_t *node,
                                    const uint8_t *frame,
                                    size_t frame_length,
                                    pfe_emit_fn emit,
                                    void *emit_context);
pfe_status_t pfe_node_origin_payload(pfe_node_t *node,
                                     uint16_t source_endpoint,
                                     uint16_t destination_service,
                                     uint16_t protocol_id,
                                     uint8_t qos,
                                     uint64_t timestamp_ns,
                                     const uint8_t *payload,
                                     size_t payload_length,
                                     pfe_emit_fn emit,
                                     void *emit_context);

#endif

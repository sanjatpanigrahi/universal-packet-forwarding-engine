#include "pfe_node.h"

#include <string.h>

static pfe_status_t route_payload(pfe_node_t *node,
                                  const pfe_header_t *input_header,
                                  const uint8_t *payload,
                                  size_t payload_length,
                                  pfe_emit_fn emit,
                                  void *emit_context)
{
    const pfe_route_t *matches[PFE_MAX_ROUTE_MATCHES];
    size_t match_count;
    size_t index;
    pfe_status_t overall = PFE_OK;

    match_count = pfe_route_collect(&node->config.route_table,
                                    input_header,
                                    matches,
                                    PFE_MAX_ROUTE_MATCHES);
    if (match_count == 0u) {
        ++node->stats.route_misses;
        return PFE_ERR_NOT_FOUND;
    }

    for (index = 0u; index < match_count; ++index) {
        const pfe_route_t *route = matches[index];
        pfe_header_t output_header = *input_header;
        uint8_t output[PFE_MAX_FRAME_SIZE];
        size_t output_length = 0u;
        pfe_status_t status;

        if ((route->flags & PFE_ROUTE_FLAG_DROP) != 0u) {
            continue;
        }
        if (output_header.ttl <= 1u) {
            ++node->stats.ttl_expired;
            overall = PFE_ERR_TTL;
            continue;
        }
        --output_header.ttl;
        output_header.route_epoch = node->config.epoch;
        if (route->qos_override != PFE_QOS_KEEP) {
            output_header.qos = route->qos_override;
        }
        status = pfe_frame_encode(&output_header,
                                  payload,
                                  payload_length,
                                  output,
                                  sizeof(output),
                                  &output_length);
        if (status == PFE_OK) {
            status = emit(emit_context, route, output, output_length);
        }
        if (status == PFE_OK) {
            ++node->stats.frames_forwarded;
            node->stats.bytes_forwarded += output_length;
        } else {
            ++node->stats.emit_errors;
            overall = status;
        }
    }
    return overall;
}

void pfe_node_init(pfe_node_t *node, const pfe_node_config_t *config)
{
    if (node == NULL || config == NULL) {
        return;
    }
    memset(node, 0, sizeof(*node));
    node->config = *config;
    node->next_sequence = 1u;
}

pfe_status_t pfe_node_apply_config(pfe_node_t *node, const pfe_node_config_t *config)
{
    char error[128];
    if (node == NULL || config == NULL) {
        return PFE_ERR_ARGUMENT;
    }
    if (pfe_config_validate(config, error, sizeof(error)) != PFE_OK) {
        return PFE_ERR_CONFIG;
    }
    node->config = *config;
    return PFE_OK;
}

pfe_status_t pfe_node_forward_frame(pfe_node_t *node,
                                    const uint8_t *frame,
                                    size_t frame_length,
                                    pfe_emit_fn emit,
                                    void *emit_context)
{
    pfe_frame_view_t view;
    pfe_status_t status;

    if (node == NULL || frame == NULL || emit == NULL) {
        return PFE_ERR_ARGUMENT;
    }
    ++node->stats.frames_received;
    status = pfe_frame_decode(frame, frame_length, &view);
    if (status != PFE_OK) {
        if (status == PFE_ERR_CRC) {
            ++node->stats.crc_errors;
        } else if (status == PFE_ERR_TTL) {
            ++node->stats.ttl_expired;
        } else {
            ++node->stats.malformed_frames;
        }
        return status;
    }
    return route_payload(node,
                         &view.header,
                         view.payload,
                         view.payload_length,
                         emit,
                         emit_context);
}

pfe_status_t pfe_node_origin_payload(pfe_node_t *node,
                                     uint16_t source_endpoint,
                                     uint16_t destination_service,
                                     uint16_t protocol_id,
                                     uint8_t qos,
                                     uint64_t timestamp_ns,
                                     const uint8_t *payload,
                                     size_t payload_length,
                                     pfe_emit_fn emit,
                                     void *emit_context)
{
    pfe_header_t header;

    if (node == NULL || emit == NULL || (payload == NULL && payload_length != 0u) ||
        qos > PFE_QOS_MIRROR) {
        return PFE_ERR_ARGUMENT;
    }
    memset(&header, 0, sizeof(header));
    header.source_node = node->config.node_id;
    header.source_endpoint = source_endpoint;
    header.destination_service = destination_service;
    header.protocol_id = protocol_id;
    header.route_epoch = node->config.epoch;
    header.sequence = node->next_sequence++;
    header.timestamp_ns = timestamp_ns;
    header.ttl = (uint8_t)(PFE_DEFAULT_TTL + 1u);
    header.qos = qos;
    ++node->stats.frames_originated;
    return route_payload(node, &header, payload, payload_length, emit, emit_context);
}

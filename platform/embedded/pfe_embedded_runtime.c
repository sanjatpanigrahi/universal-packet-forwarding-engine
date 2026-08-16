#include "pfe_embedded_runtime.h"

#include <string.h>

#include "pfe_board_port.h"

static pfe_status_t board_emit(void *context,
                               const pfe_route_t *route,
                               const uint8_t *frame,
                               size_t frame_length)
{
    (void)context;
    return pfe_board_send_frame(route->egress_endpoint, frame, frame_length);
}

pfe_status_t pfe_embedded_runtime_init(pfe_embedded_runtime_t *runtime,
                                       const pfe_node_config_t *config,
                                       uint32_t heartbeat_period_ms)
{
    char error[96];
    if (runtime == NULL || config == NULL) {
        return PFE_ERR_ARGUMENT;
    }
    if (pfe_config_validate(config, error, sizeof(error)) != PFE_OK) {
        return PFE_ERR_CONFIG;
    }
    memset(runtime, 0, sizeof(*runtime));
    pfe_node_init(&runtime->node, config);
    runtime->heartbeat_period_ms = heartbeat_period_ms;
    runtime->next_heartbeat_ns = pfe_board_now_ns() +
                                 ((uint64_t)heartbeat_period_ms * UINT64_C(1000000));
    return PFE_OK;
}

pfe_status_t pfe_embedded_runtime_step(pfe_embedded_runtime_t *runtime)
{
    uint8_t frame[PFE_MAX_FRAME_SIZE];
    size_t frame_length = 0u;
    pfe_status_t receive_status;
    uint64_t now;

    if (runtime == NULL) {
        return PFE_ERR_ARGUMENT;
    }
    receive_status = pfe_board_receive_frame(frame, sizeof(frame), &frame_length);
    if (receive_status == PFE_OK) {
        (void)pfe_node_forward_frame(&runtime->node,
                                     frame,
                                     frame_length,
                                     board_emit,
                                     runtime);
    } else if (receive_status != PFE_ERR_NOT_FOUND) {
        return receive_status;
    }

    now = pfe_board_now_ns();
    if (runtime->heartbeat_period_ms != 0u && now >= runtime->next_heartbeat_ns) {
        static const uint8_t heartbeat[] = "heartbeat";
        (void)pfe_node_origin_payload(&runtime->node,
                                      0u,
                                      1u,
                                      PFE_PROTOCOL_RAW,
                                      PFE_QOS_TELEMETRY,
                                      now,
                                      heartbeat,
                                      sizeof(heartbeat) - 1u,
                                      board_emit,
                                      runtime);
        runtime->next_heartbeat_ns = now +
                                     ((uint64_t)runtime->heartbeat_period_ms * UINT64_C(1000000));
    }
    pfe_board_idle();
    return PFE_OK;
}

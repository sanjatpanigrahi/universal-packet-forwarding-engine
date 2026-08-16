#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "pfe_cobs.h"
#include "pfe_config.h"
#include "pfe_crc32c.h"
#include "pfe_protocol.h"
#include "pfe_ring.h"
#include "pfe_route.h"
#include "pfe_node.h"

#define CHECK(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition); \
        return 1; \
    } \
} while (0)

static int test_crc32c(void)
{
    static const uint8_t vector[] = "123456789";
    CHECK(pfe_crc32c(vector, sizeof(vector) - 1u) == 0xE3069283u);
    return 0;
}

static int test_frame(void)
{
    const uint8_t payload[] = {0xAAu, 0x00u, 0x55u, 0x42u};
    uint8_t frame[PFE_MAX_FRAME_SIZE];
    size_t frame_length = 0u;
    pfe_header_t header = {
        .flags = PFE_FLAG_ACK_REQUESTED,
        .source_node = 10u,
        .source_endpoint = 2u,
        .destination_service = 99u,
        .protocol_id = PFE_PROTOCOL_UART,
        .route_epoch = 7u,
        .sequence = 1234u,
        .timestamp_ns = UINT64_C(9876543210),
        .ttl = PFE_DEFAULT_TTL,
        .qos = PFE_QOS_COMMAND
    };
    pfe_frame_view_t view;

    CHECK(pfe_frame_encode(&header, payload, sizeof(payload), frame, sizeof(frame), &frame_length) == PFE_OK);
    CHECK(frame_length == PFE_BASE_HEADER_SIZE + sizeof(payload) + PFE_CRC_TRAILER_SIZE);
    CHECK(pfe_frame_decode(frame, frame_length, &view) == PFE_OK);
    CHECK(view.header.source_node == header.source_node);
    CHECK(view.header.timestamp_ns == header.timestamp_ns);
    CHECK(view.payload_length == sizeof(payload));
    CHECK(memcmp(view.payload, payload, sizeof(payload)) == 0);

    frame[PFE_BASE_HEADER_SIZE + 1u] ^= 0x01u;
    CHECK(pfe_frame_decode(frame, frame_length, &view) == PFE_ERR_CRC);
    return 0;
}

static int test_cobs(void)
{
    const uint8_t input[] = {0u, 1u, 2u, 0u, 3u, 4u, 5u, 0u};
    uint8_t encoded[32];
    uint8_t decoded[32];
    size_t encoded_length = 0u;
    size_t decoded_length = 0u;

    CHECK(pfe_cobs_encode(input, sizeof(input), encoded, sizeof(encoded), &encoded_length) == PFE_OK);
    CHECK(pfe_cobs_decode(encoded, encoded_length, decoded, sizeof(decoded), &decoded_length) == PFE_OK);
    CHECK(decoded_length == sizeof(input));
    CHECK(memcmp(decoded, input, sizeof(input)) == 0);
    return 0;
}

static int test_ring(void)
{
    uint8_t storage[2u * 18u];
    uint8_t output[16];
    const uint8_t first[] = {1u, 2u};
    const uint8_t second[] = {3u, 4u, 5u};
    const uint8_t third[] = {6u};
    size_t output_length = 0u;
    pfe_ring_t ring;

    CHECK(pfe_ring_init(&ring, storage, 2u, 18u) == PFE_OK);
    CHECK(pfe_ring_push(&ring, first, sizeof(first), PFE_OVERFLOW_REJECT_NEW) == PFE_OK);
    CHECK(pfe_ring_push(&ring, second, sizeof(second), PFE_OVERFLOW_REJECT_NEW) == PFE_OK);
    CHECK(pfe_ring_push(&ring, third, sizeof(third), PFE_OVERFLOW_REJECT_NEW) == PFE_ERR_BUSY);
    CHECK(pfe_ring_push(&ring, third, sizeof(third), PFE_OVERFLOW_DROP_OLDEST) == PFE_OK);
    CHECK(ring.dropped_oldest == 1u);
    CHECK(pfe_ring_pop(&ring, output, sizeof(output), &output_length) == PFE_OK);
    CHECK(output_length == sizeof(second));
    CHECK(memcmp(output, second, sizeof(second)) == 0);
    CHECK(pfe_ring_pop(&ring, output, sizeof(output), &output_length) == PFE_OK);
    CHECK(output_length == sizeof(third));
    return 0;
}

static int test_routes(void)
{
    pfe_route_table_t table;
    pfe_route_t route = {
        .route_id = 1u,
        .source_node = 10u,
        .source_endpoint = PFE_ANY_U16,
        .protocol_id = PFE_PROTOCOL_CAN,
        .destination_service = PFE_ANY_U16,
        .egress_node = 20u,
        .egress_endpoint = 3u,
        .qos_override = PFE_QOS_KEEP,
        .flags = 0u
    };
    pfe_header_t header = {
        .source_node = 10u,
        .source_endpoint = 9u,
        .destination_service = 44u,
        .protocol_id = PFE_PROTOCOL_CAN
    };
    const pfe_route_t *matches[4];

    pfe_route_table_init(&table, 4u);
    CHECK(pfe_route_table_add(&table, &route) == PFE_OK);
    CHECK(pfe_route_table_add(&table, &route) == PFE_ERR_CONFIG);
    CHECK(pfe_route_collect(&table, &header, matches, 4u) == 1u);
    CHECK(matches[0]->egress_node == 20u);
    header.protocol_id = PFE_PROTOCOL_UART;
    CHECK(pfe_route_collect(&table, &header, matches, 4u) == 0u);
    return 0;
}

typedef struct {
    uint16_t egress_node;
    unsigned calls;
    uint8_t frame[PFE_MAX_FRAME_SIZE];
    size_t frame_length;
} emit_capture_t;

static pfe_status_t capture_emit(void *context,
                                 const pfe_route_t *route,
                                 const uint8_t *frame,
                                 size_t frame_length)
{
    emit_capture_t *capture = context;
    if (capture == NULL || route == NULL || frame_length > sizeof(capture->frame)) {
        return PFE_ERR_ARGUMENT;
    }
    capture->egress_node = route->egress_node;
    capture->calls++;
    memcpy(capture->frame, frame, frame_length);
    capture->frame_length = frame_length;
    return PFE_OK;
}

static int test_config_and_node(void)
{
    char text[] =
        "format=pfe-config-v1\n"
        "name=test-node\n"
        "hardware=host\n"
        "node_id=1\n"
        "epoch=3\n"
        "bind=127.0.0.1\n"
        "data_port=9001\n"
        "control_port=9101\n"
        "serial_path=\n"
        "serial_baud=115200\n"
        "serial_endpoint=1\n"
        "peer=2,127.0.0.1,9002\n"
        "route=1,1,5,1,65535,2,7,255,0\n";
    char error[128];
    pfe_node_config_t config;
    pfe_node_t node;
    emit_capture_t capture = {0};
    const uint8_t payload[] = {0x10u, 0x20u};
    pfe_frame_view_t view;

    CHECK(pfe_config_parse_text(text, &config, error, sizeof(error)) == PFE_OK);
    CHECK(config.node_id == 1u);
    CHECK(config.peer_count == 1u);
    CHECK(config.route_table.count == 1u);
    pfe_node_init(&node, &config);
    CHECK(pfe_node_origin_payload(&node,
                                  5u,
                                  33u,
                                  PFE_PROTOCOL_UART,
                                  PFE_QOS_COMMAND,
                                  UINT64_C(1000),
                                  payload,
                                  sizeof(payload),
                                  capture_emit,
                                  &capture) == PFE_OK);
    CHECK(capture.calls == 1u);
    CHECK(capture.egress_node == 2u);
    CHECK(pfe_frame_decode(capture.frame, capture.frame_length, &view) == PFE_OK);
    CHECK(view.header.ttl == PFE_DEFAULT_TTL);
    CHECK(view.header.route_epoch == 3u);
    CHECK(view.payload_length == sizeof(payload));
    return 0;
}

int main(void)
{
    int failures = 0;
    failures += test_crc32c();
    failures += test_frame();
    failures += test_cobs();
    failures += test_ring();
    failures += test_routes();
    failures += test_config_and_node();
    if (failures == 0) {
        puts("All PFE core tests passed.");
        return EXIT_SUCCESS;
    }
    fprintf(stderr, "%d test group(s) failed.\n", failures);
    return EXIT_FAILURE;
}

#include "pfe_protocol.h"

#include <string.h>

#include "pfe_crc32c.h"

static void put_u16(uint8_t *destination, uint16_t value)
{
    destination[0] = (uint8_t)(value >> 8u);
    destination[1] = (uint8_t)value;
}

static void put_u32(uint8_t *destination, uint32_t value)
{
    destination[0] = (uint8_t)(value >> 24u);
    destination[1] = (uint8_t)(value >> 16u);
    destination[2] = (uint8_t)(value >> 8u);
    destination[3] = (uint8_t)value;
}

static void put_u64(uint8_t *destination, uint64_t value)
{
    put_u32(destination, (uint32_t)(value >> 32u));
    put_u32(destination + 4u, (uint32_t)value);
}

static uint16_t get_u16(const uint8_t *source)
{
    return (uint16_t)(((uint16_t)source[0] << 8u) | (uint16_t)source[1]);
}

static uint32_t get_u32(const uint8_t *source)
{
    return ((uint32_t)source[0] << 24u) |
           ((uint32_t)source[1] << 16u) |
           ((uint32_t)source[2] << 8u) |
           (uint32_t)source[3];
}

static uint64_t get_u64(const uint8_t *source)
{
    return ((uint64_t)get_u32(source) << 32u) | (uint64_t)get_u32(source + 4u);
}

size_t pfe_frame_wire_size(size_t payload_length)
{
    if (payload_length > PFE_MAX_PAYLOAD_SIZE) {
        return 0u;
    }
    return PFE_BASE_HEADER_SIZE + payload_length + PFE_CRC_TRAILER_SIZE;
}

pfe_status_t pfe_frame_encode(const pfe_header_t *header,
                              const uint8_t *payload,
                              size_t payload_length,
                              uint8_t *output,
                              size_t output_capacity,
                              size_t *output_length)
{
    size_t wire_size;
    uint32_t crc;

    if (header == NULL || output == NULL || output_length == NULL ||
        (payload == NULL && payload_length != 0u)) {
        return PFE_ERR_ARGUMENT;
    }
    if (header->ttl == 0u) {
        return PFE_ERR_TTL;
    }
    wire_size = pfe_frame_wire_size(payload_length);
    if (wire_size == 0u || wire_size > output_capacity) {
        return PFE_ERR_CAPACITY;
    }

    memset(output, 0, PFE_BASE_HEADER_SIZE);
    put_u32(output + 0u, PFE_MAGIC_U32);
    output[4] = PFE_WIRE_VERSION;
    output[5] = PFE_BASE_HEADER_SIZE;
    put_u16(output + 6u, header->flags);
    put_u32(output + 8u, (uint32_t)wire_size);
    put_u16(output + 12u, header->source_node);
    put_u16(output + 14u, header->source_endpoint);
    put_u16(output + 16u, header->destination_service);
    put_u16(output + 18u, header->protocol_id);
    put_u32(output + 20u, header->route_epoch);
    put_u32(output + 24u, header->sequence);
    put_u64(output + 28u, header->timestamp_ns);
    output[36] = header->ttl;
    output[37] = header->qos;
    put_u16(output + 38u, 0u);
    crc = pfe_crc32c(output, 40u);
    put_u32(output + 40u, crc);

    if (payload_length != 0u) {
        memcpy(output + PFE_BASE_HEADER_SIZE, payload, payload_length);
    }
    crc = pfe_crc32c(payload, payload_length);
    put_u32(output + PFE_BASE_HEADER_SIZE + payload_length, crc);
    *output_length = wire_size;
    return PFE_OK;
}

pfe_status_t pfe_frame_decode(const uint8_t *frame,
                              size_t frame_length,
                              pfe_frame_view_t *view)
{
    uint32_t declared_length;
    uint32_t expected_crc;
    uint32_t actual_crc;
    size_t payload_length;

    if (frame == NULL || view == NULL) {
        return PFE_ERR_ARGUMENT;
    }
    if (frame_length < PFE_BASE_HEADER_SIZE + PFE_CRC_TRAILER_SIZE ||
        frame_length > PFE_MAX_FRAME_SIZE) {
        return PFE_ERR_FORMAT;
    }
    if (get_u32(frame + 0u) != PFE_MAGIC_U32) {
        return PFE_ERR_FORMAT;
    }
    if (frame[4] != PFE_WIRE_VERSION) {
        return PFE_ERR_VERSION;
    }
    if (frame[5] != PFE_BASE_HEADER_SIZE || get_u16(frame + 38u) != 0u) {
        return PFE_ERR_FORMAT;
    }
    declared_length = get_u32(frame + 8u);
    if ((size_t)declared_length != frame_length) {
        return PFE_ERR_FORMAT;
    }
    expected_crc = get_u32(frame + 40u);
    actual_crc = pfe_crc32c(frame, 40u);
    if (expected_crc != actual_crc) {
        return PFE_ERR_CRC;
    }
    if (frame[36] == 0u) {
        return PFE_ERR_TTL;
    }

    payload_length = frame_length - PFE_BASE_HEADER_SIZE - PFE_CRC_TRAILER_SIZE;
    expected_crc = get_u32(frame + PFE_BASE_HEADER_SIZE + payload_length);
    actual_crc = pfe_crc32c(frame + PFE_BASE_HEADER_SIZE, payload_length);
    if (expected_crc != actual_crc) {
        return PFE_ERR_CRC;
    }

    view->header.flags = get_u16(frame + 6u);
    view->header.source_node = get_u16(frame + 12u);
    view->header.source_endpoint = get_u16(frame + 14u);
    view->header.destination_service = get_u16(frame + 16u);
    view->header.protocol_id = get_u16(frame + 18u);
    view->header.route_epoch = get_u32(frame + 20u);
    view->header.sequence = get_u32(frame + 24u);
    view->header.timestamp_ns = get_u64(frame + 28u);
    view->header.ttl = frame[36];
    view->header.qos = frame[37];
    view->payload = frame + PFE_BASE_HEADER_SIZE;
    view->payload_length = payload_length;
    return PFE_OK;
}

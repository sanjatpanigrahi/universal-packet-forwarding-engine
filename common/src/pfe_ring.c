#include "pfe_ring.h"

#include <string.h>

static uint8_t *slot_pointer(pfe_ring_t *ring, size_t index)
{
    return ring->storage + (index * ring->slot_size);
}

static void slot_set_length(uint8_t *slot, size_t length)
{
    slot[0] = (uint8_t)(length >> 8u);
    slot[1] = (uint8_t)length;
}

static size_t slot_get_length(const uint8_t *slot)
{
    return ((size_t)slot[0] << 8u) | (size_t)slot[1];
}

pfe_status_t pfe_ring_init(pfe_ring_t *ring,
                           uint8_t *storage,
                           size_t capacity,
                           size_t slot_size)
{
    if (ring == NULL || storage == NULL || capacity == 0u || slot_size < 3u) {
        return PFE_ERR_ARGUMENT;
    }
    memset(ring, 0, sizeof(*ring));
    ring->storage = storage;
    ring->capacity = capacity;
    ring->slot_size = slot_size;
    return PFE_OK;
}

pfe_status_t pfe_ring_push(pfe_ring_t *ring,
                           const uint8_t *data,
                           size_t length,
                           pfe_overflow_policy_t policy)
{
    uint8_t *slot;

    if (ring == NULL || data == NULL || length == 0u) {
        return PFE_ERR_ARGUMENT;
    }
    if (length > ring->slot_size - 2u || length > 0xFFFFu) {
        return PFE_ERR_CAPACITY;
    }
    if (ring->count == ring->capacity) {
        if (policy == PFE_OVERFLOW_REJECT_NEW) {
            ++ring->rejected;
            return PFE_ERR_BUSY;
        }
        ring->tail = (ring->tail + 1u) % ring->capacity;
        --ring->count;
        ++ring->dropped_oldest;
    }

    slot = slot_pointer(ring, ring->head);
    slot_set_length(slot, length);
    memcpy(slot + 2u, data, length);
    ring->head = (ring->head + 1u) % ring->capacity;
    ++ring->count;
    ++ring->pushed;
    return PFE_OK;
}

pfe_status_t pfe_ring_pop(pfe_ring_t *ring,
                          uint8_t *output,
                          size_t output_capacity,
                          size_t *output_length)
{
    uint8_t *slot;
    size_t length;

    if (ring == NULL || output == NULL || output_length == NULL) {
        return PFE_ERR_ARGUMENT;
    }
    if (ring->count == 0u) {
        return PFE_ERR_NOT_FOUND;
    }
    slot = slot_pointer(ring, ring->tail);
    length = slot_get_length(slot);
    if (length > output_capacity || length > ring->slot_size - 2u) {
        return PFE_ERR_CAPACITY;
    }
    memcpy(output, slot + 2u, length);
    ring->tail = (ring->tail + 1u) % ring->capacity;
    --ring->count;
    ++ring->popped;
    *output_length = length;
    return PFE_OK;
}

size_t pfe_ring_count(const pfe_ring_t *ring)
{
    return ring == NULL ? 0u : ring->count;
}

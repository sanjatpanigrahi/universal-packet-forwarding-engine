#ifndef PFE_RING_H
#define PFE_RING_H

#include <stddef.h>
#include <stdint.h>

#include "pfe_status.h"

typedef enum {
    PFE_OVERFLOW_REJECT_NEW = 0,
    PFE_OVERFLOW_DROP_OLDEST = 1
} pfe_overflow_policy_t;

typedef struct {
    uint8_t *storage;
    size_t capacity;
    size_t slot_size;
    size_t head;
    size_t tail;
    size_t count;
    uint64_t pushed;
    uint64_t popped;
    uint64_t rejected;
    uint64_t dropped_oldest;
} pfe_ring_t;

pfe_status_t pfe_ring_init(pfe_ring_t *ring,
                           uint8_t *storage,
                           size_t capacity,
                           size_t slot_size);

pfe_status_t pfe_ring_push(pfe_ring_t *ring,
                           const uint8_t *data,
                           size_t length,
                           pfe_overflow_policy_t policy);

pfe_status_t pfe_ring_pop(pfe_ring_t *ring,
                          uint8_t *output,
                          size_t output_capacity,
                          size_t *output_length);

size_t pfe_ring_count(const pfe_ring_t *ring);

#endif

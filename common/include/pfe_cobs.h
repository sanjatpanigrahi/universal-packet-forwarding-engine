#ifndef PFE_COBS_H
#define PFE_COBS_H

#include <stddef.h>
#include <stdint.h>

#include "pfe_status.h"

pfe_status_t pfe_cobs_encode(const uint8_t *input,
                             size_t input_length,
                             uint8_t *output,
                             size_t output_capacity,
                             size_t *output_length);

pfe_status_t pfe_cobs_decode(const uint8_t *input,
                             size_t input_length,
                             uint8_t *output,
                             size_t output_capacity,
                             size_t *output_length);

#endif

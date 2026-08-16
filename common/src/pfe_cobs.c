#include "pfe_cobs.h"

pfe_status_t pfe_cobs_encode(const uint8_t *input,
                             size_t input_length,
                             uint8_t *output,
                             size_t output_capacity,
                             size_t *output_length)
{
    size_t read_index = 0u;
    size_t write_index = 1u;
    size_t code_index = 0u;
    uint8_t code = 1u;

    if ((input == NULL && input_length != 0u) || output == NULL || output_length == NULL) {
        return PFE_ERR_ARGUMENT;
    }
    if (output_capacity == 0u) {
        return PFE_ERR_CAPACITY;
    }

    while (read_index < input_length) {
        if (input[read_index] == 0u) {
            if (code_index >= output_capacity) {
                return PFE_ERR_CAPACITY;
            }
            output[code_index] = code;
            code = 1u;
            code_index = write_index;
            ++write_index;
            if (write_index > output_capacity) {
                return PFE_ERR_CAPACITY;
            }
        } else {
            if (write_index >= output_capacity) {
                return PFE_ERR_CAPACITY;
            }
            output[write_index++] = input[read_index];
            ++code;
            if (code == 0xFFu) {
                if (code_index >= output_capacity) {
                    return PFE_ERR_CAPACITY;
                }
                output[code_index] = code;
                code = 1u;
                code_index = write_index;
                ++write_index;
                if (write_index > output_capacity) {
                    return PFE_ERR_CAPACITY;
                }
            }
        }
        ++read_index;
    }

    if (code_index >= output_capacity) {
        return PFE_ERR_CAPACITY;
    }
    output[code_index] = code;
    *output_length = write_index;
    return PFE_OK;
}

pfe_status_t pfe_cobs_decode(const uint8_t *input,
                             size_t input_length,
                             uint8_t *output,
                             size_t output_capacity,
                             size_t *output_length)
{
    size_t read_index = 0u;
    size_t write_index = 0u;

    if (input == NULL || input_length == 0u || output == NULL || output_length == NULL) {
        return PFE_ERR_ARGUMENT;
    }

    while (read_index < input_length) {
        uint8_t code = input[read_index++];
        size_t copy_count;
        size_t index;

        if (code == 0u) {
            return PFE_ERR_FORMAT;
        }
        copy_count = (size_t)code - 1u;
        if (copy_count > (input_length - read_index)) {
            return PFE_ERR_FORMAT;
        }
        if (copy_count > (output_capacity - write_index)) {
            return PFE_ERR_CAPACITY;
        }
        for (index = 0u; index < copy_count; ++index) {
            output[write_index++] = input[read_index++];
        }
        if (code != 0xFFu && read_index < input_length) {
            if (write_index >= output_capacity) {
                return PFE_ERR_CAPACITY;
            }
            output[write_index++] = 0u;
        }
    }

    *output_length = write_index;
    return PFE_OK;
}

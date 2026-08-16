#include "pfe_uart_framer.h"

#include <string.h>

#include "pfe_cobs.h"

void pfe_uart_framer_init(pfe_uart_framer_t *framer)
{
    if (framer != NULL) {
        memset(framer, 0, sizeof(*framer));
    }
}

pfe_status_t pfe_uart_framer_poll(pfe_uart_framer_t *framer,
                                  pfe_uart_try_read_fn try_read,
                                  void *context,
                                  uint8_t *frame,
                                  size_t frame_capacity,
                                  size_t *frame_length)
{
    uint8_t byte;
    if (framer == NULL || try_read == NULL || frame == NULL || frame_length == NULL) {
        return PFE_ERR_ARGUMENT;
    }
    while (try_read(context, &byte) != 0) {
        if (byte == 0u) {
            pfe_status_t status;
            if (framer->encoded_length == 0u) {
                continue;
            }
            status = pfe_cobs_decode(framer->encoded,
                                     framer->encoded_length,
                                     frame,
                                     frame_capacity,
                                     frame_length);
            framer->encoded_length = 0u;
            if (status != PFE_OK) {
                ++framer->framing_errors;
            }
            return status;
        }
        if (framer->encoded_length >= sizeof(framer->encoded)) {
            framer->encoded_length = 0u;
            ++framer->framing_errors;
            return PFE_ERR_CAPACITY;
        }
        framer->encoded[framer->encoded_length++] = byte;
    }
    return PFE_ERR_NOT_FOUND;
}

pfe_status_t pfe_uart_framer_send(pfe_uart_write_fn write_bytes,
                                  void *context,
                                  const uint8_t *frame,
                                  size_t frame_length)
{
    uint8_t encoded[PFE_MAX_FRAME_SIZE + 32u];
    size_t encoded_length = 0u;
    pfe_status_t status;

    if (write_bytes == NULL || frame == NULL || frame_length == 0u) {
        return PFE_ERR_ARGUMENT;
    }
    status = pfe_cobs_encode(frame, frame_length, encoded, sizeof(encoded) - 1u, &encoded_length);
    if (status != PFE_OK) {
        return status;
    }
    encoded[encoded_length++] = 0u;
    return write_bytes(context, encoded, encoded_length) == 0 ? PFE_OK : PFE_ERR_IO;
}

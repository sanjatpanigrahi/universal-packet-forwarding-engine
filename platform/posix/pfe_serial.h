#ifndef PFE_SERIAL_H
#define PFE_SERIAL_H

#include <stddef.h>
#include <stdint.h>

#include "pfe_protocol.h"
#include "pfe_status.h"

typedef struct {
    int file_descriptor;
    uint8_t encoded_rx[PFE_MAX_FRAME_SIZE + 32u];
    size_t encoded_rx_length;
    uint64_t framing_errors;
} pfe_serial_t;

void pfe_serial_init(pfe_serial_t *serial);
pfe_status_t pfe_serial_open(pfe_serial_t *serial, const char *path, uint32_t baud);
void pfe_serial_close(pfe_serial_t *serial);
pfe_status_t pfe_serial_poll_frame(pfe_serial_t *serial,
                                   uint8_t *frame,
                                   size_t frame_capacity,
                                   size_t *frame_length);
pfe_status_t pfe_serial_send_frame(pfe_serial_t *serial,
                                   const uint8_t *frame,
                                   size_t frame_length);

#endif

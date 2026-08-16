#ifndef PFE_UART_FRAMER_H
#define PFE_UART_FRAMER_H

#include <stddef.h>
#include <stdint.h>

#include "pfe_protocol.h"
#include "pfe_status.h"

typedef int (*pfe_uart_try_read_fn)(void *context, uint8_t *byte);
typedef int (*pfe_uart_write_fn)(void *context, const uint8_t *bytes, size_t length);

typedef struct {
    uint8_t encoded[PFE_MAX_FRAME_SIZE + 32u];
    size_t encoded_length;
    uint32_t framing_errors;
} pfe_uart_framer_t;

void pfe_uart_framer_init(pfe_uart_framer_t *framer);
pfe_status_t pfe_uart_framer_poll(pfe_uart_framer_t *framer,
                                  pfe_uart_try_read_fn try_read,
                                  void *context,
                                  uint8_t *frame,
                                  size_t frame_capacity,
                                  size_t *frame_length);
pfe_status_t pfe_uart_framer_send(pfe_uart_write_fn write_bytes,
                                  void *context,
                                  const uint8_t *frame,
                                  size_t frame_length);

#endif

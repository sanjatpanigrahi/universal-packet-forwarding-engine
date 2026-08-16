#ifndef PFE_BOARD_PORT_H
#define PFE_BOARD_PORT_H

#include <stddef.h>
#include <stdint.h>

#include "pfe_status.h"

void pfe_board_init(void);
uint64_t pfe_board_now_ns(void);
pfe_status_t pfe_board_receive_frame(uint8_t *frame,
                                     size_t frame_capacity,
                                     size_t *frame_length);
pfe_status_t pfe_board_send_frame(uint16_t endpoint,
                                  const uint8_t *frame,
                                  size_t frame_length);
void pfe_board_idle(void);
const char *pfe_board_name(void);

#endif

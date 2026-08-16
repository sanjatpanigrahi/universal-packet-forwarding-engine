#ifndef PFE_RPI_PICO_BOARD_CONFIG_H
#define PFE_RPI_PICO_BOARD_CONFIG_H

#include "pfe_embedded_config.h"

#define PFE_HEARTBEAT_PERIOD_MS 1000u
#define PFE_BOARD_UART_BAUD 115200u

static inline pfe_status_t pfe_board_build_config(pfe_node_config_t *config)
{
    return pfe_make_embedded_config(config,
                                    30u,
                                    "pfe-rpi-pico",
                                    "raspberry-pi-pico-rp2040",
                                    1u);
}

#endif

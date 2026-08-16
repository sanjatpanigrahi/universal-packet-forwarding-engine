#ifndef PFE_MSP430FR5994_BOARD_CONFIG_H
#define PFE_MSP430FR5994_BOARD_CONFIG_H

#include "pfe_embedded_config.h"

#define PFE_HEARTBEAT_PERIOD_MS 2000u
#define PFE_BOARD_UART_BAUD 9600u

static inline pfe_status_t pfe_board_build_config(pfe_node_config_t *config)
{
    return pfe_make_embedded_config(config,
                                    40u,
                                    "pfe-msp430fr5994",
                                    "msp430fr5994-launchpad",
                                    1u);
}

#endif

#ifndef PFE_EMBEDDED_APP_H
#define PFE_EMBEDDED_APP_H

#include <stdint.h>

#include "pfe_config.h"

int pfe_embedded_app_run(const pfe_node_config_t *config,
                         uint32_t heartbeat_period_ms);

#endif

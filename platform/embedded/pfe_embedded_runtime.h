#ifndef PFE_EMBEDDED_RUNTIME_H
#define PFE_EMBEDDED_RUNTIME_H

#include "pfe_config.h"
#include "pfe_node.h"
#include "pfe_status.h"

typedef struct {
    pfe_node_t node;
    uint32_t heartbeat_period_ms;
    uint64_t next_heartbeat_ns;
} pfe_embedded_runtime_t;

pfe_status_t pfe_embedded_runtime_init(pfe_embedded_runtime_t *runtime,
                                       const pfe_node_config_t *config,
                                       uint32_t heartbeat_period_ms);
pfe_status_t pfe_embedded_runtime_step(pfe_embedded_runtime_t *runtime);

#endif

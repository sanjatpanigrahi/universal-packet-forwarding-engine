#include "pfe_embedded_app.h"

#include "pfe_board_port.h"
#include "pfe_embedded_runtime.h"

int pfe_embedded_app_run(const pfe_node_config_t *config,
                         uint32_t heartbeat_period_ms)
{
    pfe_embedded_runtime_t runtime;
    pfe_status_t status;
#ifdef PFE_HOST_STUB
    unsigned iterations = 0u;
#endif

    pfe_board_init();
    status = pfe_embedded_runtime_init(&runtime, config, heartbeat_period_ms);
    if (status != PFE_OK) {
        return 2;
    }
    for (;;) {
        status = pfe_embedded_runtime_step(&runtime);
        if (status != PFE_OK && status != PFE_ERR_NOT_FOUND) {
            return 3;
        }
#ifdef PFE_HOST_STUB
        if (++iterations >= 16u) {
            return 0;
        }
#endif
    }
}

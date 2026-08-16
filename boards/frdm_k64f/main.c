#include "pfe_embedded_app.h"
#ifdef PFE_CONFIG_HEADER
#include PFE_CONFIG_HEADER
#else
#include "board_config.h"
#endif

int main(void)
{
    pfe_node_config_t config;
    if (pfe_board_build_config(&config) != PFE_OK) {
        return 1;
    }
    return pfe_embedded_app_run(&config, PFE_HEARTBEAT_PERIOD_MS);
}

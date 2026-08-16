#ifndef PFE_EMBEDDED_CONFIG_H
#define PFE_EMBEDDED_CONFIG_H

#include <string.h>

#include "pfe_config.h"

static inline void pfe_embedded_copy_text(char *destination,
                                          size_t capacity,
                                          const char *source)
{
    size_t length = strlen(source);
    if (capacity == 0u) {
        return;
    }
    if (length >= capacity) {
        length = capacity - 1u;
    }
    memcpy(destination, source, length);
    destination[length] = '\0';
}

static inline pfe_status_t pfe_make_embedded_config(pfe_node_config_t *config,
                                                     uint16_t node_id,
                                                     const char *name,
                                                     const char *hardware,
                                                     uint16_t hub_node)
{
    pfe_route_t route;
    if (config == NULL || name == NULL || hardware == NULL || node_id == 0u || hub_node == 0u) {
        return PFE_ERR_ARGUMENT;
    }
    pfe_config_defaults(config);
    config->node_id = node_id;
    config->epoch = 1u;
    config->route_table.epoch = 1u;
    pfe_embedded_copy_text(config->name, sizeof(config->name), name);
    pfe_embedded_copy_text(config->hardware, sizeof(config->hardware), hardware);
    config->peer_count = 1u;
    config->peers[0].node_id = hub_node;
    config->peers[0].data_port = 1u;
    pfe_embedded_copy_text(config->peers[0].host,
                           sizeof(config->peers[0].host),
                           "uart-parent");
    memset(&route, 0, sizeof(route));
    route.route_id = 1u;
    route.source_node = node_id;
    route.source_endpoint = PFE_ANY_U16;
    route.protocol_id = PFE_ANY_U16;
    route.destination_service = PFE_ANY_U16;
    route.egress_node = hub_node;
    route.egress_endpoint = 1u;
    route.qos_override = PFE_QOS_KEEP;
    return pfe_route_table_add(&config->route_table, &route);
}

#endif

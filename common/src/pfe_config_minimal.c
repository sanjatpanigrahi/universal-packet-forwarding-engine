#ifdef PFE_EMBEDDED_MINIMAL

#include "pfe_config.h"

#include <string.h>

static void copy_text(char *destination, size_t capacity, const char *source)
{
    size_t length;
    if (destination == NULL || capacity == 0u || source == NULL) {
        return;
    }
    length = strlen(source);
    if (length >= capacity) {
        length = capacity - 1u;
    }
    memcpy(destination, source, length);
    destination[length] = '\0';
}

void pfe_config_defaults(pfe_node_config_t *config)
{
    if (config == NULL) {
        return;
    }
    memset(config, 0, sizeof(*config));
    copy_text(config->name, sizeof(config->name), "embedded-node");
    copy_text(config->hardware, sizeof(config->hardware), "embedded");
    config->epoch = 1u;
    config->serial_baud = 115200u;
    config->serial_endpoint = 1u;
    pfe_route_table_init(&config->route_table, config->epoch);
}

const pfe_peer_t *pfe_config_find_peer(const pfe_node_config_t *config, uint16_t node_id)
{
    size_t index;
    if (config == NULL) {
        return NULL;
    }
    for (index = 0u; index < config->peer_count; ++index) {
        if (config->peers[index].node_id == node_id) {
            return &config->peers[index];
        }
    }
    return NULL;
}

pfe_status_t pfe_config_validate(const pfe_node_config_t *config,
                                 char *error,
                                 size_t error_capacity)
{
    size_t index;
    if (config == NULL || config->node_id == 0u || config->epoch == 0u) {
        if (error != NULL && error_capacity != 0u) {
            copy_text(error, error_capacity, "invalid embedded configuration");
        }
        return PFE_ERR_CONFIG;
    }
    for (index = 0u; index < config->route_table.count; ++index) {
        if (config->route_table.routes[index].route_id == 0u) {
            return PFE_ERR_CONFIG;
        }
    }
    if (error != NULL && error_capacity != 0u) {
        copy_text(error, error_capacity, "ok");
    }
    return PFE_OK;
}

pfe_status_t pfe_config_parse_text(char *text,
                                   pfe_node_config_t *config,
                                   char *error,
                                   size_t error_capacity)
{
    (void)text;
    (void)config;
    (void)error;
    (void)error_capacity;
    return PFE_ERR_CONFIG;
}

pfe_status_t pfe_config_load_file(const char *path,
                                  pfe_node_config_t *config,
                                  char *scratch,
                                  size_t scratch_capacity,
                                  char *error,
                                  size_t error_capacity)
{
    (void)path;
    (void)config;
    (void)scratch;
    (void)scratch_capacity;
    (void)error;
    (void)error_capacity;
    return PFE_ERR_CONFIG;
}

#else

typedef int pfe_config_minimal_translation_unit_not_empty_t;

#endif

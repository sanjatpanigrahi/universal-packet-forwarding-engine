#ifndef PFE_CONFIG_H
#define PFE_CONFIG_H

#include <stddef.h>
#include <stdint.h>

#include "pfe_route.h"
#include "pfe_status.h"

#ifndef PFE_MAX_PEERS
#define PFE_MAX_PEERS 32u
#endif
#ifndef PFE_CONFIG_TEXT_MAX
#define PFE_CONFIG_TEXT_MAX 16384u
#endif
#ifndef PFE_NAME_MAX
#define PFE_NAME_MAX 48u
#endif
#ifndef PFE_HOST_MAX
#define PFE_HOST_MAX 64u
#endif
#ifndef PFE_PATH_MAX
#define PFE_PATH_MAX 160u
#endif

typedef struct {
    uint16_t node_id;
    char host[PFE_HOST_MAX];
    uint16_t data_port;
} pfe_peer_t;

typedef struct {
    char name[PFE_NAME_MAX];
    char hardware[PFE_NAME_MAX];
    uint16_t node_id;
    uint32_t epoch;
    char bind_address[PFE_HOST_MAX];
    uint16_t data_port;
    uint16_t control_port;
    char serial_path[PFE_PATH_MAX];
    uint32_t serial_baud;
    uint16_t serial_endpoint;
    pfe_peer_t peers[PFE_MAX_PEERS];
    size_t peer_count;
    pfe_route_table_t route_table;
} pfe_node_config_t;

void pfe_config_defaults(pfe_node_config_t *config);
pfe_status_t pfe_config_parse_text(char *text,
                                   pfe_node_config_t *config,
                                   char *error,
                                   size_t error_capacity);
pfe_status_t pfe_config_load_file(const char *path,
                                  pfe_node_config_t *config,
                                  char *scratch,
                                  size_t scratch_capacity,
                                  char *error,
                                  size_t error_capacity);
pfe_status_t pfe_config_validate(const pfe_node_config_t *config,
                                 char *error,
                                 size_t error_capacity);
const pfe_peer_t *pfe_config_find_peer(const pfe_node_config_t *config, uint16_t node_id);

#endif

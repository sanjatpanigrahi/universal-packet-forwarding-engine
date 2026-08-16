#ifndef PFE_ROUTE_H
#define PFE_ROUTE_H

#include <stddef.h>
#include <stdint.h>

#include "pfe_protocol.h"
#include "pfe_status.h"

#define PFE_ANY_U16 0xFFFFu
#define PFE_QOS_KEEP 0xFFu
#ifndef PFE_MAX_ROUTES
#define PFE_MAX_ROUTES 64u
#endif
#ifndef PFE_MAX_ROUTE_MATCHES
#define PFE_MAX_ROUTE_MATCHES 16u
#endif

#define PFE_ROUTE_FLAG_DROP 0x0001u
#define PFE_ROUTE_FLAG_MIRROR 0x0002u

typedef struct {
    uint16_t route_id;
    uint16_t source_node;
    uint16_t source_endpoint;
    uint16_t protocol_id;
    uint16_t destination_service;
    uint16_t egress_node;
    uint16_t egress_endpoint;
    uint8_t qos_override;
    uint16_t flags;
} pfe_route_t;

typedef struct {
    pfe_route_t routes[PFE_MAX_ROUTES];
    size_t count;
    uint32_t epoch;
} pfe_route_table_t;

void pfe_route_table_init(pfe_route_table_t *table, uint32_t epoch);
pfe_status_t pfe_route_table_add(pfe_route_table_t *table, const pfe_route_t *route);
int pfe_route_matches(const pfe_route_t *route, const pfe_header_t *header);
size_t pfe_route_collect(const pfe_route_table_t *table,
                         const pfe_header_t *header,
                         const pfe_route_t **matches,
                         size_t matches_capacity);

#endif

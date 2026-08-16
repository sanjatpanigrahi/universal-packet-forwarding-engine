#include "pfe_route.h"

#include <string.h>

static int match_u16(uint16_t configured, uint16_t actual)
{
    return configured == PFE_ANY_U16 || configured == actual;
}

void pfe_route_table_init(pfe_route_table_t *table, uint32_t epoch)
{
    if (table != NULL) {
        memset(table, 0, sizeof(*table));
        table->epoch = epoch;
    }
}

pfe_status_t pfe_route_table_add(pfe_route_table_t *table, const pfe_route_t *route)
{
    size_t index;

    if (table == NULL || route == NULL || route->route_id == 0u) {
        return PFE_ERR_ARGUMENT;
    }
    if (table->count >= PFE_MAX_ROUTES) {
        return PFE_ERR_CAPACITY;
    }
    for (index = 0u; index < table->count; ++index) {
        if (table->routes[index].route_id == route->route_id) {
            return PFE_ERR_CONFIG;
        }
    }
    table->routes[table->count++] = *route;
    return PFE_OK;
}

int pfe_route_matches(const pfe_route_t *route, const pfe_header_t *header)
{
    if (route == NULL || header == NULL) {
        return 0;
    }
    return match_u16(route->source_node, header->source_node) &&
           match_u16(route->source_endpoint, header->source_endpoint) &&
           match_u16(route->protocol_id, header->protocol_id) &&
           match_u16(route->destination_service, header->destination_service);
}

size_t pfe_route_collect(const pfe_route_table_t *table,
                         const pfe_header_t *header,
                         const pfe_route_t **matches,
                         size_t matches_capacity)
{
    size_t index;
    size_t count = 0u;

    if (table == NULL || header == NULL || matches == NULL || matches_capacity == 0u) {
        return 0u;
    }
    for (index = 0u; index < table->count && count < matches_capacity; ++index) {
        if (pfe_route_matches(&table->routes[index], header)) {
            matches[count++] = &table->routes[index];
        }
    }
    return count;
}

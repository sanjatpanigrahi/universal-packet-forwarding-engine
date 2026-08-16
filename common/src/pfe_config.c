#include "pfe_config.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void set_error(char *error, size_t capacity, const char *message)
{
    if (error != NULL && capacity != 0u) {
        (void)snprintf(error, capacity, "%s", message == NULL ? "configuration error" : message);
    }
}

static char *trim(char *text)
{
    char *end;
    while (*text == ' ' || *text == '\t' || *text == '\r') {
        ++text;
    }
    end = text + strlen(text);
    while (end > text && (end[-1] == ' ' || end[-1] == '\t' || end[-1] == '\r')) {
        --end;
    }
    *end = '\0';
    return text;
}

static pfe_status_t parse_u32(const char *text, uint32_t maximum, uint32_t *value)
{
    char *end = NULL;
    unsigned long parsed;

    if (text == NULL || *text == '\0' || value == NULL) {
        return PFE_ERR_ARGUMENT;
    }
    errno = 0;
    parsed = strtoul(text, &end, 0);
    if (errno != 0 || end == text || *trim(end) != '\0' || parsed > maximum) {
        return PFE_ERR_FORMAT;
    }
    *value = (uint32_t)parsed;
    return PFE_OK;
}

static size_t split_csv(char *text, char **fields, size_t capacity)
{
    size_t count = 0u;
    char *cursor = text;

    while (cursor != NULL && count < capacity) {
        char *comma = strchr(cursor, ',');
        fields[count++] = trim(cursor);
        if (comma == NULL) {
            break;
        }
        *comma = '\0';
        cursor = comma + 1;
    }
    return count;
}

static pfe_status_t parse_peer(char *value, pfe_node_config_t *config)
{
    char *fields[3];
    uint32_t node_id;
    uint32_t port;

    if (config->peer_count >= PFE_MAX_PEERS || split_csv(value, fields, 3u) != 3u) {
        return PFE_ERR_CONFIG;
    }
    if (parse_u32(fields[0], 65534u, &node_id) != PFE_OK || node_id == 0u ||
        parse_u32(fields[2], 65535u, &port) != PFE_OK || port == 0u ||
        fields[1][0] == '\0') {
        return PFE_ERR_FORMAT;
    }
    config->peers[config->peer_count].node_id = (uint16_t)node_id;
    config->peers[config->peer_count].data_port = (uint16_t)port;
    (void)snprintf(config->peers[config->peer_count].host,
                   sizeof(config->peers[config->peer_count].host), "%s", fields[1]);
    ++config->peer_count;
    return PFE_OK;
}

static pfe_status_t parse_route(char *value, pfe_node_config_t *config)
{
    char *fields[9];
    uint32_t values[9];
    size_t index;
    pfe_route_t route;

    if (split_csv(value, fields, 9u) != 9u) {
        return PFE_ERR_FORMAT;
    }
    for (index = 0u; index < 9u; ++index) {
        uint32_t maximum = (index == 7u) ? 255u : 65535u;
        if (parse_u32(fields[index], maximum, &values[index]) != PFE_OK) {
            return PFE_ERR_FORMAT;
        }
    }
    memset(&route, 0, sizeof(route));
    route.route_id = (uint16_t)values[0];
    route.source_node = (uint16_t)values[1];
    route.source_endpoint = (uint16_t)values[2];
    route.protocol_id = (uint16_t)values[3];
    route.destination_service = (uint16_t)values[4];
    route.egress_node = (uint16_t)values[5];
    route.egress_endpoint = (uint16_t)values[6];
    route.qos_override = (uint8_t)values[7];
    route.flags = (uint16_t)values[8];
    return pfe_route_table_add(&config->route_table, &route);
}

void pfe_config_defaults(pfe_node_config_t *config)
{
    if (config == NULL) {
        return;
    }
    memset(config, 0, sizeof(*config));
    (void)snprintf(config->name, sizeof(config->name), "pfe-node");
    (void)snprintf(config->hardware, sizeof(config->hardware), "generic");
    (void)snprintf(config->bind_address, sizeof(config->bind_address), "0.0.0.0");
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
    size_t other;

    if (config == NULL) {
        set_error(error, error_capacity, "null configuration");
        return PFE_ERR_ARGUMENT;
    }
    if (config->node_id == 0u || config->node_id == PFE_ANY_U16) {
        set_error(error, error_capacity, "node_id must be 1..65534");
        return PFE_ERR_CONFIG;
    }
    if (config->data_port == 0u || config->control_port == 0u ||
        config->data_port == config->control_port) {
        set_error(error, error_capacity, "data/control ports must be non-zero and different");
        return PFE_ERR_CONFIG;
    }
    if (config->epoch == 0u) {
        set_error(error, error_capacity, "epoch must be non-zero");
        return PFE_ERR_CONFIG;
    }
    for (index = 0u; index < config->peer_count; ++index) {
        if (config->peers[index].node_id == config->node_id) {
            set_error(error, error_capacity, "peer cannot have the local node_id");
            return PFE_ERR_CONFIG;
        }
        for (other = index + 1u; other < config->peer_count; ++other) {
            if (config->peers[index].node_id == config->peers[other].node_id) {
                set_error(error, error_capacity, "duplicate peer node_id");
                return PFE_ERR_CONFIG;
            }
        }
    }
    for (index = 0u; index < config->route_table.count; ++index) {
        const pfe_route_t *route = &config->route_table.routes[index];
        if ((route->flags & PFE_ROUTE_FLAG_DROP) == 0u &&
            route->egress_node != config->node_id &&
            pfe_config_find_peer(config, route->egress_node) == NULL) {
            set_error(error, error_capacity, "route references an undefined egress peer");
            return PFE_ERR_CONFIG;
        }
        if (route->qos_override != PFE_QOS_KEEP && route->qos_override > PFE_QOS_MIRROR) {
            set_error(error, error_capacity, "route has invalid qos_override");
            return PFE_ERR_CONFIG;
        }
    }
    set_error(error, error_capacity, "ok");
    return PFE_OK;
}

pfe_status_t pfe_config_parse_text(char *text,
                                   pfe_node_config_t *config,
                                   char *error,
                                   size_t error_capacity)
{
    char *line;
    unsigned line_number = 0u;

    if (text == NULL || config == NULL) {
        set_error(error, error_capacity, "invalid parser argument");
        return PFE_ERR_ARGUMENT;
    }
    pfe_config_defaults(config);
    line = text;
    while (line != NULL && *line != '\0') {
        char *next = strchr(line, '\n');
        char *key;
        char *value;
        char *equals;
        uint32_t parsed = 0u;
        pfe_status_t status = PFE_OK;

        ++line_number;
        if (next != NULL) {
            *next = '\0';
            ++next;
        }
        key = trim(line);
        if (*key == '\0' || *key == '#') {
            line = next;
            continue;
        }
        equals = strchr(key, '=');
        if (equals == NULL) {
            char message[96];
            (void)snprintf(message, sizeof(message), "line %u: expected key=value", line_number);
            set_error(error, error_capacity, message);
            return PFE_ERR_FORMAT;
        }
        *equals = '\0';
        value = trim(equals + 1);
        key = trim(key);

        if (strcmp(key, "format") == 0) {
            if (strcmp(value, "pfe-config-v1") != 0) {
                status = PFE_ERR_VERSION;
            }
        } else if (strcmp(key, "name") == 0) {
            (void)snprintf(config->name, sizeof(config->name), "%s", value);
        } else if (strcmp(key, "hardware") == 0) {
            (void)snprintf(config->hardware, sizeof(config->hardware), "%s", value);
        } else if (strcmp(key, "bind") == 0) {
            (void)snprintf(config->bind_address, sizeof(config->bind_address), "%s", value);
        } else if (strcmp(key, "serial_path") == 0) {
            (void)snprintf(config->serial_path, sizeof(config->serial_path), "%s", value);
        } else if (strcmp(key, "peer") == 0) {
            status = parse_peer(value, config);
        } else if (strcmp(key, "route") == 0) {
            status = parse_route(value, config);
        } else if (strcmp(key, "node_id") == 0) {
            status = parse_u32(value, 65534u, &parsed);
            config->node_id = (uint16_t)parsed;
        } else if (strcmp(key, "epoch") == 0) {
            status = parse_u32(value, UINT32_MAX, &config->epoch);
            config->route_table.epoch = config->epoch;
        } else if (strcmp(key, "data_port") == 0) {
            status = parse_u32(value, 65535u, &parsed);
            config->data_port = (uint16_t)parsed;
        } else if (strcmp(key, "control_port") == 0) {
            status = parse_u32(value, 65535u, &parsed);
            config->control_port = (uint16_t)parsed;
        } else if (strcmp(key, "serial_baud") == 0) {
            status = parse_u32(value, 4000000u, &config->serial_baud);
        } else if (strcmp(key, "serial_endpoint") == 0) {
            status = parse_u32(value, 65534u, &parsed);
            config->serial_endpoint = (uint16_t)parsed;
        } else {
            status = PFE_ERR_CONFIG;
        }

        if (status != PFE_OK) {
            char message[128];
            (void)snprintf(message, sizeof(message), "line %u: invalid '%s'", line_number, key);
            set_error(error, error_capacity, message);
            return status;
        }
        line = next;
    }
    config->route_table.epoch = config->epoch;
    return pfe_config_validate(config, error, error_capacity);
}

pfe_status_t pfe_config_load_file(const char *path,
                                  pfe_node_config_t *config,
                                  char *scratch,
                                  size_t scratch_capacity,
                                  char *error,
                                  size_t error_capacity)
{
    FILE *stream;
    size_t length;

    if (path == NULL || config == NULL || scratch == NULL || scratch_capacity < 2u) {
        set_error(error, error_capacity, "invalid file loader argument");
        return PFE_ERR_ARGUMENT;
    }
    stream = fopen(path, "rb");
    if (stream == NULL) {
        set_error(error, error_capacity, "cannot open configuration file");
        return PFE_ERR_IO;
    }
    length = fread(scratch, 1u, scratch_capacity - 1u, stream);
    if (ferror(stream) != 0) {
        (void)fclose(stream);
        set_error(error, error_capacity, "cannot read configuration file");
        return PFE_ERR_IO;
    }
    if (feof(stream) == 0) {
        (void)fclose(stream);
        set_error(error, error_capacity, "configuration file is too large");
        return PFE_ERR_CAPACITY;
    }
    (void)fclose(stream);
    scratch[length] = '\0';
    return pfe_config_parse_text(scratch, config, error, error_capacity);
}

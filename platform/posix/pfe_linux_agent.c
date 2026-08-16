#include <arpa/inet.h>
#include <errno.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include "pfe_board_profile.h"
#include "pfe_config.h"
#include "pfe_node.h"
#include "pfe_posix.h"
#include "pfe_serial.h"
#include "pfe_status.h"

typedef struct {
    pfe_node_t node;
    int udp_fd;
    int control_fd;
    pfe_serial_t serial;
    pfe_node_config_t staged_config;
    int staged_ready;
} agent_context_t;

static volatile sig_atomic_t running = 1;

static void signal_handler(int signal_number)
{
    (void)signal_number;
    running = 0;
}

static pfe_status_t emit_frame(void *opaque,
                               const pfe_route_t *route,
                               const uint8_t *frame,
                               size_t frame_length)
{
    agent_context_t *context = opaque;
    const pfe_peer_t *peer;

    if (context == NULL || route == NULL) {
        return PFE_ERR_ARGUMENT;
    }
    if (route->egress_node == context->node.config.node_id) {
        if (context->serial.file_descriptor >= 0 &&
            route->egress_endpoint == context->node.config.serial_endpoint) {
            return pfe_serial_send_frame(&context->serial, frame, frame_length);
        }
        return PFE_ERR_NOT_FOUND;
    }
    peer = pfe_config_find_peer(&context->node.config, route->egress_node);
    if (peer == NULL) {
        return PFE_ERR_NOT_FOUND;
    }
    return pfe_posix_udp_send(context->udp_fd, peer->host, peer->data_port, frame, frame_length);
}

static int read_line(int file_descriptor, char *buffer, size_t capacity)
{
    size_t length = 0u;
    while (length + 1u < capacity) {
        char byte;
        ssize_t count = recv(file_descriptor, &byte, 1u, 0);
        if (count < 0) {
            if (errno == EINTR) {
                continue;
            }
            return -1;
        }
        if (count == 0) {
            return -1;
        }
        if (byte == '\n') {
            buffer[length] = '\0';
            return 0;
        }
        if (byte != '\r') {
            buffer[length++] = byte;
        }
    }
    return -1;
}

static int recv_exact(int file_descriptor, char *buffer, size_t length)
{
    size_t offset = 0u;
    while (offset < length) {
        ssize_t count = recv(file_descriptor, buffer + offset, length - offset, 0);
        if (count < 0) {
            if (errno == EINTR) {
                continue;
            }
            return -1;
        }
        if (count == 0) {
            return -1;
        }
        offset += (size_t)count;
    }
    return 0;
}

static void reply_text(int file_descriptor, const char *text)
{
    (void)pfe_posix_write_all(file_descriptor, text, strlen(text));
}

static void handle_prepare(agent_context_t *context, int client, const char *command)
{
    unsigned long requested_length;
    char *end = NULL;
    char config_text[PFE_CONFIG_TEXT_MAX];
    char error[160];
    pfe_status_t status;

    errno = 0;
    requested_length = strtoul(command + 8u, &end, 10);
    if (errno != 0 || end == command + 8u || *end != '\0' ||
        requested_length == 0u || requested_length >= sizeof(config_text)) {
        reply_text(client, "ERROR invalid PREPARE length\n");
        return;
    }
    if (recv_exact(client, config_text, (size_t)requested_length) != 0) {
        reply_text(client, "ERROR incomplete configuration\n");
        return;
    }
    config_text[requested_length] = '\0';
    status = pfe_config_parse_text(config_text,
                                   &context->staged_config,
                                   error,
                                   sizeof(error));
    if (status != PFE_OK) {
        char response[224];
        (void)snprintf(response, sizeof(response), "ERROR %s\n", error);
        reply_text(client, response);
        return;
    }
    if (context->staged_config.node_id != context->node.config.node_id ||
        context->staged_config.data_port != context->node.config.data_port ||
        context->staged_config.control_port != context->node.config.control_port ||
        strcmp(context->staged_config.bind_address, context->node.config.bind_address) != 0 ||
        strcmp(context->staged_config.serial_path, context->node.config.serial_path) != 0 ||
        context->staged_config.serial_baud != context->node.config.serial_baud) {
        reply_text(client, "ERROR listener or serial changes require restart\n");
        return;
    }
    context->staged_ready = 1;
    {
        char response[64];
        (void)snprintf(response, sizeof(response), "READY %u\n", context->staged_config.epoch);
        reply_text(client, response);
    }
}

static void handle_control(agent_context_t *context, int client)
{
    char command[128];
    if (read_line(client, command, sizeof(command)) != 0) {
        return;
    }
    if (strcmp(command, "PING") == 0) {
        reply_text(client, "PONG\n");
    } else if (strcmp(command, "STATUS") == 0) {
        char response[640];
        const pfe_node_stats_t *stats = &context->node.stats;
        (void)snprintf(response,
                       sizeof(response),
                       "{\"name\":\"%s\",\"hardware\":\"%s\",\"node_id\":%u,"
                       "\"epoch\":%u,\"received\":%llu,\"originated\":%llu,"
                       "\"forwarded\":%llu,\"bytes_forwarded\":%llu,"
                       "\"route_misses\":%llu,\"crc_errors\":%llu,"
                       "\"malformed\":%llu,\"ttl_expired\":%llu,"
                       "\"emit_errors\":%llu,\"serial_errors\":%llu}\n",
                       context->node.config.name,
                       context->node.config.hardware,
                       (unsigned)context->node.config.node_id,
                       context->node.config.epoch,
                       (unsigned long long)stats->frames_received,
                       (unsigned long long)stats->frames_originated,
                       (unsigned long long)stats->frames_forwarded,
                       (unsigned long long)stats->bytes_forwarded,
                       (unsigned long long)stats->route_misses,
                       (unsigned long long)stats->crc_errors,
                       (unsigned long long)stats->malformed_frames,
                       (unsigned long long)stats->ttl_expired,
                       (unsigned long long)stats->emit_errors,
                       (unsigned long long)context->serial.framing_errors);
        reply_text(client, response);
    } else if (strncmp(command, "PREPARE ", 8u) == 0) {
        handle_prepare(context, client, command);
    } else if (strcmp(command, "COMMIT") == 0) {
        if (context->staged_ready == 0) {
            reply_text(client, "ERROR no prepared configuration\n");
        } else if (pfe_node_apply_config(&context->node, &context->staged_config) != PFE_OK) {
            reply_text(client, "ERROR commit failed\n");
        } else {
            context->staged_ready = 0;
            reply_text(client, "COMMITTED\n");
        }
    } else if (strcmp(command, "ABORT") == 0) {
        context->staged_ready = 0;
        reply_text(client, "ABORTED\n");
    } else {
        reply_text(client, "ERROR unknown command\n");
    }
}

static int run_agent(agent_context_t *context)
{
    uint8_t frame[PFE_MAX_FRAME_SIZE];
    while (running != 0) {
        struct pollfd poll_fds[3];
        nfds_t count = 2u;
        int result;

        poll_fds[0].fd = context->udp_fd;
        poll_fds[0].events = POLLIN;
        poll_fds[0].revents = 0;
        poll_fds[1].fd = context->control_fd;
        poll_fds[1].events = POLLIN;
        poll_fds[1].revents = 0;
        if (context->serial.file_descriptor >= 0) {
            poll_fds[2].fd = context->serial.file_descriptor;
            poll_fds[2].events = POLLIN;
            poll_fds[2].revents = 0;
            count = 3u;
        }
        result = poll(poll_fds, count, 500);
        if (result < 0) {
            if (errno == EINTR) {
                continue;
            }
            perror("poll");
            return 1;
        }
        if ((poll_fds[0].revents & POLLIN) != 0) {
            ssize_t received = recv(context->udp_fd, frame, sizeof(frame), 0);
            if (received > 0) {
                (void)pfe_node_forward_frame(&context->node,
                                             frame,
                                             (size_t)received,
                                             emit_frame,
                                             context);
            }
        }
        if ((poll_fds[1].revents & POLLIN) != 0) {
            int client = accept(context->control_fd, NULL, NULL);
            if (client >= 0) {
                handle_control(context, client);
                (void)close(client);
            }
        }
        if (count == 3u && (poll_fds[2].revents & POLLIN) != 0) {
            size_t frame_length = 0u;
            if (pfe_serial_poll_frame(&context->serial,
                                      frame,
                                      sizeof(frame),
                                      &frame_length) == PFE_OK) {
                (void)pfe_node_forward_frame(&context->node,
                                             frame,
                                             frame_length,
                                             emit_frame,
                                             context);
            }
        }
    }
    return 0;
}

static void usage(const char *program, const pfe_board_profile_t *profile)
{
    (void)fprintf(stderr,
                  "Usage: %s [--config PATH] [--validate]\n"
                  "Board profile: %s (%s)\nDefault config: %s\n",
                  program,
                  profile->name,
                  profile->hardware,
                  profile->default_config);
}

int main(int argc, char **argv)
{
    const pfe_board_profile_t *profile = pfe_board_profile();
    const char *config_path = profile->default_config;
    int validate_only = 0;
    int index;
    char scratch[PFE_CONFIG_TEXT_MAX];
    char error[160];
    pfe_node_config_t config;
    agent_context_t context;
    pfe_status_t status;

    for (index = 1; index < argc; ++index) {
        if (strcmp(argv[index], "--config") == 0 && index + 1 < argc) {
            config_path = argv[++index];
        } else if (strcmp(argv[index], "--validate") == 0) {
            validate_only = 1;
        } else if (strcmp(argv[index], "--help") == 0) {
            usage(argv[0], profile);
            return 0;
        } else {
            usage(argv[0], profile);
            return 2;
        }
    }

    status = pfe_config_load_file(config_path,
                                  &config,
                                  scratch,
                                  sizeof(scratch),
                                  error,
                                  sizeof(error));
    if (status != PFE_OK) {
        (void)fprintf(stderr, "Configuration error: %s (%s)\n", error, pfe_status_string(status));
        return 2;
    }
    if (validate_only != 0) {
        (void)printf("Configuration valid: node=%u epoch=%u routes=%zu peers=%zu\n",
                     (unsigned)config.node_id,
                     config.epoch,
                     config.route_table.count,
                     config.peer_count);
        return 0;
    }

    memset(&context, 0, sizeof(context));
    context.udp_fd = -1;
    context.control_fd = -1;
    pfe_serial_init(&context.serial);
    pfe_node_init(&context.node, &config);
    context.udp_fd = pfe_posix_udp_bind(config.bind_address, config.data_port);
    context.control_fd = pfe_posix_tcp_listen(config.bind_address, config.control_port, 8);
    if (context.udp_fd < 0 || context.control_fd < 0) {
        perror("socket setup");
        return 1;
    }
    if (config.serial_path[0] != '\0') {
        status = pfe_serial_open(&context.serial, config.serial_path, config.serial_baud);
        if (status != PFE_OK) {
            (void)fprintf(stderr, "Cannot open serial adapter '%s': %s\n",
                          config.serial_path, pfe_status_string(status));
            return 1;
        }
    }

    (void)signal(SIGINT, signal_handler);
    (void)signal(SIGTERM, signal_handler);
    (void)printf("%s running: node=%u data=%s:%u control=%u routes=%zu features=0x%08x\n",
                 profile->name,
                 (unsigned)config.node_id,
                 config.bind_address,
                 (unsigned)config.data_port,
                 (unsigned)config.control_port,
                 config.route_table.count,
                 profile->features);
    index = run_agent(&context);
    pfe_serial_close(&context.serial);
    (void)close(context.control_fd);
    (void)close(context.udp_fd);
    return index;
}

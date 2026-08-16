#include <stdio.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <unistd.h>

#include "pfe_posix.h"
#include "pfe_protocol.h"
#include "pfe_status.h"

int main(int argc, char **argv)
{
    uint8_t frame[PFE_MAX_FRAME_SIZE];
    int socket_fd;
    unsigned long port;
    char *end = NULL;
    ssize_t received;
    pfe_frame_view_t view;
    size_t index;

    if (argc != 2) {
        (void)fprintf(stderr, "Usage: %s PORT\n", argv[0]);
        return 2;
    }
    port = strtoul(argv[1], &end, 10);
    if (end == argv[1] || *end != '\0' || port == 0u || port > 65535u) {
        (void)fprintf(stderr, "Invalid port\n");
        return 2;
    }
    socket_fd = pfe_posix_udp_bind("0.0.0.0", (uint16_t)port);
    if (socket_fd < 0) {
        perror("bind");
        return 1;
    }
    received = recv(socket_fd, frame, sizeof(frame), 0);
    (void)close(socket_fd);
    if (received <= 0) {
        perror("recv");
        return 1;
    }
    if (pfe_frame_decode(frame, (size_t)received, &view) != PFE_OK) {
        (void)fprintf(stderr, "Invalid PFE frame\n");
        return 1;
    }
    (void)printf("source=%u endpoint=%u service=%u protocol=%u qos=%u ttl=%u payload=%zu\n",
                 (unsigned)view.header.source_node,
                 (unsigned)view.header.source_endpoint,
                 (unsigned)view.header.destination_service,
                 (unsigned)view.header.protocol_id,
                 (unsigned)view.header.qos,
                 (unsigned)view.header.ttl,
                 view.payload_length);
    for (index = 0u; index < view.payload_length; ++index) {
        (void)printf("%02x", view.payload[index]);
    }
    (void)putchar('\n');
    return 0;
}

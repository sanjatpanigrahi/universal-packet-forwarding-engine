#include <errno.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include "pfe_posix.h"
#include "pfe_protocol.h"
#include "pfe_status.h"

static unsigned long parse_number(const char *text, unsigned long maximum, const char *name)
{
    char *end = NULL;
    unsigned long value;
    errno = 0;
    value = strtoul(text, &end, 0);
    if (errno != 0 || end == text || *end != '\0' || value > maximum) {
        (void)fprintf(stderr, "Invalid %s: %s\n", name, text);
        exit(2);
    }
    return value;
}

int main(int argc, char **argv)
{
    pfe_header_t header;
    uint8_t frame[PFE_MAX_FRAME_SIZE];
    size_t frame_length = 0u;
    int socket_fd;
    pfe_status_t status;

    if (argc != 9) {
        (void)fprintf(stderr,
                      "Usage: %s HOST PORT SOURCE_NODE SOURCE_ENDPOINT DEST_SERVICE PROTOCOL QOS TEXT\n",
                      argv[0]);
        return 2;
    }
    memset(&header, 0, sizeof(header));
    header.source_node = (uint16_t)parse_number(argv[3], 65534u, "source node");
    header.source_endpoint = (uint16_t)parse_number(argv[4], 65534u, "source endpoint");
    header.destination_service = (uint16_t)parse_number(argv[5], 65534u, "destination service");
    header.protocol_id = (uint16_t)parse_number(argv[6], 65535u, "protocol");
    header.qos = (uint8_t)parse_number(argv[7], PFE_QOS_MIRROR, "qos");
    header.route_epoch = 1u;
    header.sequence = 1u;
    header.timestamp_ns = pfe_posix_now_ns();
    header.ttl = PFE_DEFAULT_TTL;
    status = pfe_frame_encode(&header,
                              (const uint8_t *)argv[8],
                              strlen(argv[8]),
                              frame,
                              sizeof(frame),
                              &frame_length);
    if (status != PFE_OK) {
        (void)fprintf(stderr, "Encode failed: %s\n", pfe_status_string(status));
        return 1;
    }
    socket_fd = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (socket_fd < 0) {
        perror("socket");
        return 1;
    }
    status = pfe_posix_udp_send(socket_fd,
                                argv[1],
                                (uint16_t)parse_number(argv[2], 65535u, "port"),
                                frame,
                                frame_length);
    (void)close(socket_fd);
    if (status != PFE_OK) {
        (void)fprintf(stderr, "Send failed: %s\n", pfe_status_string(status));
        return 1;
    }
    (void)printf("Sent %zu-byte PFE frame carrying %zu payload bytes.\n", frame_length, strlen(argv[8]));
    return 0;
}

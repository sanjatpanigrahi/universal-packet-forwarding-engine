#include "pfe_posix.h"

#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

uint64_t pfe_posix_now_ns(void)
{
    struct timespec value;
    if (clock_gettime(CLOCK_MONOTONIC, &value) != 0) {
        return 0u;
    }
    return ((uint64_t)value.tv_sec * UINT64_C(1000000000)) + (uint64_t)value.tv_nsec;
}

int pfe_posix_set_nonblocking(int file_descriptor)
{
    int flags = fcntl(file_descriptor, F_GETFL, 0);
    if (flags < 0) {
        return -1;
    }
    return fcntl(file_descriptor, F_SETFL, flags | O_NONBLOCK);
}

static int bind_socket(const char *address, uint16_t port, int type, int protocol)
{
    struct addrinfo hints;
    struct addrinfo *results = NULL;
    struct addrinfo *candidate;
    char service[16];
    int socket_fd = -1;
    int option = 1;

    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = type;
    hints.ai_protocol = protocol;
    hints.ai_flags = AI_PASSIVE;
    (void)snprintf(service, sizeof(service), "%u", (unsigned)port);

    if (getaddrinfo((address == NULL || strcmp(address, "0.0.0.0") == 0 ||
                     strcmp(address, "::") == 0) ? NULL : address,
                    service,
                    &hints,
                    &results) != 0) {
        return -1;
    }
    for (candidate = results; candidate != NULL; candidate = candidate->ai_next) {
        socket_fd = socket(candidate->ai_family, candidate->ai_socktype, candidate->ai_protocol);
        if (socket_fd < 0) {
            continue;
        }
        (void)setsockopt(socket_fd, SOL_SOCKET, SO_REUSEADDR, &option, sizeof(option));
        if (bind(socket_fd, candidate->ai_addr, candidate->ai_addrlen) == 0) {
            break;
        }
        (void)close(socket_fd);
        socket_fd = -1;
    }
    freeaddrinfo(results);
    return socket_fd;
}

int pfe_posix_udp_bind(const char *address, uint16_t port)
{
    return bind_socket(address, port, SOCK_DGRAM, IPPROTO_UDP);
}

pfe_status_t pfe_posix_udp_send(int socket_fd,
                                const char *host,
                                uint16_t port,
                                const uint8_t *data,
                                size_t length)
{
    struct addrinfo hints;
    struct addrinfo *results = NULL;
    struct addrinfo *candidate;
    char service[16];
    pfe_status_t status = PFE_ERR_IO;

    if (socket_fd < 0 || host == NULL || data == NULL || length == 0u || port == 0u) {
        return PFE_ERR_ARGUMENT;
    }
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_DGRAM;
    hints.ai_protocol = IPPROTO_UDP;
    (void)snprintf(service, sizeof(service), "%u", (unsigned)port);
    if (getaddrinfo(host, service, &hints, &results) != 0) {
        return PFE_ERR_IO;
    }
    for (candidate = results; candidate != NULL; candidate = candidate->ai_next) {
        ssize_t sent = sendto(socket_fd,
                              data,
                              length,
                              0,
                              candidate->ai_addr,
                              candidate->ai_addrlen);
        if (sent == (ssize_t)length) {
            status = PFE_OK;
            break;
        }
    }
    freeaddrinfo(results);
    return status;
}

int pfe_posix_tcp_listen(const char *address, uint16_t port, int backlog)
{
    int socket_fd = bind_socket(address, port, SOCK_STREAM, IPPROTO_TCP);
    if (socket_fd < 0) {
        return -1;
    }
    if (listen(socket_fd, backlog) != 0) {
        (void)close(socket_fd);
        return -1;
    }
    return socket_fd;
}

int pfe_posix_write_all(int file_descriptor, const void *data, size_t length)
{
    const uint8_t *bytes = data;
    size_t offset = 0u;
    while (offset < length) {
        ssize_t written = write(file_descriptor, bytes + offset, length - offset);
        if (written < 0) {
            if (errno == EINTR) {
                continue;
            }
            return -1;
        }
        if (written == 0) {
            return -1;
        }
        offset += (size_t)written;
    }
    return 0;
}

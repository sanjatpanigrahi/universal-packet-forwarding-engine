#ifndef PFE_POSIX_H
#define PFE_POSIX_H

#include <stddef.h>
#include <stdint.h>

#include "pfe_status.h"

uint64_t pfe_posix_now_ns(void);
int pfe_posix_udp_bind(const char *address, uint16_t port);
pfe_status_t pfe_posix_udp_send(int socket_fd,
                                const char *host,
                                uint16_t port,
                                const uint8_t *data,
                                size_t length);
int pfe_posix_tcp_listen(const char *address, uint16_t port, int backlog);
int pfe_posix_set_nonblocking(int file_descriptor);
int pfe_posix_write_all(int file_descriptor, const void *data, size_t length);

#endif

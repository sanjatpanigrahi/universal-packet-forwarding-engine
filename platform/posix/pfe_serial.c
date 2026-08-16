#include "pfe_serial.h"

#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <termios.h>
#include <unistd.h>

#include "pfe_cobs.h"
#include "pfe_posix.h"

static speed_t baud_to_speed(uint32_t baud)
{
    switch (baud) {
    case 9600u: return B9600;
    case 19200u: return B19200;
    case 38400u: return B38400;
    case 57600u: return B57600;
    case 115200u: return B115200;
#ifdef B230400
    case 230400u: return B230400;
#endif
#ifdef B460800
    case 460800u: return B460800;
#endif
#ifdef B921600
    case 921600u: return B921600;
#endif
    default: return (speed_t)0;
    }
}

void pfe_serial_init(pfe_serial_t *serial)
{
    if (serial != NULL) {
        memset(serial, 0, sizeof(*serial));
        serial->file_descriptor = -1;
    }
}

pfe_status_t pfe_serial_open(pfe_serial_t *serial, const char *path, uint32_t baud)
{
    struct termios settings;
    speed_t speed;

    if (serial == NULL || path == NULL || *path == '\0') {
        return PFE_ERR_ARGUMENT;
    }
    speed = baud_to_speed(baud);
    if (speed == (speed_t)0) {
        return PFE_ERR_CONFIG;
    }
    serial->file_descriptor = open(path, O_RDWR | O_NOCTTY | O_NONBLOCK);
    if (serial->file_descriptor < 0) {
        return PFE_ERR_IO;
    }
    if (tcgetattr(serial->file_descriptor, &settings) != 0) {
        pfe_serial_close(serial);
        return PFE_ERR_IO;
    }
    cfmakeraw(&settings);
    (void)cfsetispeed(&settings, speed);
    (void)cfsetospeed(&settings, speed);
    settings.c_cflag |= CLOCAL | CREAD;
    settings.c_cflag &= ~(PARENB | CSTOPB | CSIZE);
    settings.c_cflag |= CS8;
    if (tcsetattr(serial->file_descriptor, TCSANOW, &settings) != 0) {
        pfe_serial_close(serial);
        return PFE_ERR_IO;
    }
    serial->encoded_rx_length = 0u;
    return PFE_OK;
}

void pfe_serial_close(pfe_serial_t *serial)
{
    if (serial != NULL && serial->file_descriptor >= 0) {
        (void)close(serial->file_descriptor);
        serial->file_descriptor = -1;
    }
}

pfe_status_t pfe_serial_poll_frame(pfe_serial_t *serial,
                                   uint8_t *frame,
                                   size_t frame_capacity,
                                   size_t *frame_length)
{
    uint8_t bytes[256];
    ssize_t count;
    size_t index;

    if (serial == NULL || serial->file_descriptor < 0 || frame == NULL || frame_length == NULL) {
        return PFE_ERR_ARGUMENT;
    }
    count = read(serial->file_descriptor, bytes, sizeof(bytes));
    if (count < 0) {
        if (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR) {
            return PFE_ERR_NOT_FOUND;
        }
        return PFE_ERR_IO;
    }
    if (count == 0) {
        return PFE_ERR_NOT_FOUND;
    }
    for (index = 0u; index < (size_t)count; ++index) {
        if (bytes[index] == 0u) {
            pfe_status_t status;
            if (serial->encoded_rx_length == 0u) {
                continue;
            }
            status = pfe_cobs_decode(serial->encoded_rx,
                                     serial->encoded_rx_length,
                                     frame,
                                     frame_capacity,
                                     frame_length);
            serial->encoded_rx_length = 0u;
            if (status != PFE_OK) {
                ++serial->framing_errors;
            }
            return status;
        }
        if (serial->encoded_rx_length >= sizeof(serial->encoded_rx)) {
            serial->encoded_rx_length = 0u;
            ++serial->framing_errors;
            return PFE_ERR_CAPACITY;
        }
        serial->encoded_rx[serial->encoded_rx_length++] = bytes[index];
    }
    return PFE_ERR_NOT_FOUND;
}

pfe_status_t pfe_serial_send_frame(pfe_serial_t *serial,
                                   const uint8_t *frame,
                                   size_t frame_length)
{
    uint8_t encoded[PFE_MAX_FRAME_SIZE + 32u];
    size_t encoded_length = 0u;
    pfe_status_t status;

    if (serial == NULL || serial->file_descriptor < 0 || frame == NULL || frame_length == 0u) {
        return PFE_ERR_ARGUMENT;
    }
    status = pfe_cobs_encode(frame, frame_length, encoded, sizeof(encoded) - 1u, &encoded_length);
    if (status != PFE_OK) {
        return status;
    }
    encoded[encoded_length++] = 0u;
    return pfe_posix_write_all(serial->file_descriptor, encoded, encoded_length) == 0 ? PFE_OK : PFE_ERR_IO;
}

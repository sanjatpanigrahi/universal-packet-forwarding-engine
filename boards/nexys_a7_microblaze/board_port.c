#include "pfe_board_port.h"

#include "pfe_uart_framer.h"
#ifdef PFE_CONFIG_HEADER
#include PFE_CONFIG_HEADER
#else
#include "board_config.h"
#endif

static pfe_uart_framer_t framer;
static uint64_t time_ns;

#ifdef PFE_HOST_STUB
static int uart_try_read(void *context, uint8_t *byte)
{
    (void)context;
    (void)byte;
    return 0;
}
static int uart_write(void *context, const uint8_t *bytes, size_t length)
{
    (void)context;
    (void)bytes;
    (void)length;
    return 0;
}
#else
#include "sleep.h"
#include "xparameters.h"
#include "xuartlite.h"

#ifndef PFE_UART_DEVICE_ID
#define PFE_UART_DEVICE_ID XPAR_UARTLITE_0_DEVICE_ID
#endif

static XUartLite uart_instance;

static int uart_try_read(void *context, uint8_t *byte)
{
    (void)context;
    return XUartLite_Recv(&uart_instance, byte, 1u) == 1u ? 1 : 0;
}

static int uart_write(void *context, const uint8_t *bytes, size_t length)
{
    size_t sent = 0u;
    (void)context;
    while (sent < length) {
        sent += XUartLite_Send(&uart_instance,
                              (uint8_t *)(uintptr_t)(bytes + sent),
                              (unsigned)(length - sent));
    }
    while (XUartLite_IsSending(&uart_instance) != 0) {
    }
    return 0;
}
#endif

void pfe_board_init(void)
{
    pfe_uart_framer_init(&framer);
    time_ns = 0u;
#ifndef PFE_HOST_STUB
    (void)XUartLite_Initialize(&uart_instance, PFE_UART_DEVICE_ID);
    XUartLite_ResetFifos(&uart_instance);
#endif
}

uint64_t pfe_board_now_ns(void)
{
    return time_ns;
}

pfe_status_t pfe_board_receive_frame(uint8_t *frame,
                                     size_t frame_capacity,
                                     size_t *frame_length)
{
    return pfe_uart_framer_poll(&framer,
                                uart_try_read,
                                NULL,
                                frame,
                                frame_capacity,
                                frame_length);
}

pfe_status_t pfe_board_send_frame(uint16_t endpoint,
                                  const uint8_t *frame,
                                  size_t frame_length)
{
    (void)endpoint;
    return pfe_uart_framer_send(uart_write, NULL, frame, frame_length);
}

void pfe_board_idle(void)
{
#ifdef PFE_HOST_STUB
    time_ns += UINT64_C(100000000);
#else
    usleep(1000u);
    time_ns += UINT64_C(1000000);
#endif
}

const char *pfe_board_name(void)
{
    return "Digilent Nexys A7 / MicroBlaze";
}

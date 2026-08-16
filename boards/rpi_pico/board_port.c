#include "pfe_board_port.h"

#include "pfe_uart_framer.h"
#ifdef PFE_CONFIG_HEADER
#include PFE_CONFIG_HEADER
#else
#include "board_config.h"
#endif

static pfe_uart_framer_t framer;

#ifdef PFE_HOST_STUB
static uint64_t stub_time_ns;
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
#include "hardware/uart.h"
#include "pico/stdlib.h"

#ifndef PFE_PICO_UART
#define PFE_PICO_UART uart0
#endif
#ifndef PFE_PICO_UART_TX_PIN
#define PFE_PICO_UART_TX_PIN 0u
#endif
#ifndef PFE_PICO_UART_RX_PIN
#define PFE_PICO_UART_RX_PIN 1u
#endif

static int uart_try_read(void *context, uint8_t *byte)
{
    (void)context;
    if (!uart_is_readable(PFE_PICO_UART)) {
        return 0;
    }
    *byte = uart_getc(PFE_PICO_UART);
    return 1;
}

static int uart_write(void *context, const uint8_t *bytes, size_t length)
{
    (void)context;
    uart_write_blocking(PFE_PICO_UART, bytes, length);
    return 0;
}
#endif

void pfe_board_init(void)
{
    pfe_uart_framer_init(&framer);
#ifdef PFE_HOST_STUB
    stub_time_ns = 0u;
#else
    stdio_init_all();
    (void)uart_init(PFE_PICO_UART, PFE_BOARD_UART_BAUD);
    gpio_set_function(PFE_PICO_UART_TX_PIN, GPIO_FUNC_UART);
    gpio_set_function(PFE_PICO_UART_RX_PIN, GPIO_FUNC_UART);
#endif
}

uint64_t pfe_board_now_ns(void)
{
#ifdef PFE_HOST_STUB
    return stub_time_ns;
#else
    return time_us_64() * UINT64_C(1000);
#endif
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
    stub_time_ns += UINT64_C(100000000);
#else
    tight_loop_contents();
#endif
}

const char *pfe_board_name(void)
{
    return "Raspberry Pi Pico (RP2040)";
}

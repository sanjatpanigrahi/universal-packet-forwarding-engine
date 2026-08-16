#include "pfe_board_port.h"

#include "pfe_uart_framer.h"
#ifdef PFE_CONFIG_HEADER
#include PFE_CONFIG_HEADER
#else
#include "board_config.h"
#endif

static pfe_uart_framer_t framer;
static uint64_t fallback_time_ns;

#ifdef PFE_HOST_STUB
static int hardware_try_read(uint8_t *byte)
{
    (void)byte;
    return 0;
}

static int hardware_write(const uint8_t *bytes, size_t length)
{
    (void)bytes;
    (void)length;
    return 0;
}

static void hardware_init(void) {}
static void hardware_idle(void) { fallback_time_ns += UINT64_C(100000000); }
#else
/*
 * These hooks deliberately isolate the portable PFE code from a particular
 * MCUXpresso SDK release and UART instance.  mcux_uart_hooks.c provides a
 * debug-console example; replace it with ENET/CAN/UART DMA hooks as needed.
 */
extern void pfe_frk64f_hardware_init(void);
extern int pfe_frk64f_uart_try_read(uint8_t *byte);
extern int pfe_frk64f_uart_write(const uint8_t *bytes, size_t length);
extern uint64_t pfe_frk64f_time_ns(void);
extern void pfe_frk64f_idle(void);

static int hardware_try_read(uint8_t *byte) { return pfe_frk64f_uart_try_read(byte); }
static int hardware_write(const uint8_t *bytes, size_t length) { return pfe_frk64f_uart_write(bytes, length); }
static void hardware_init(void) { pfe_frk64f_hardware_init(); }
static void hardware_idle(void) { pfe_frk64f_idle(); }
#endif

static int framer_read(void *context, uint8_t *byte)
{
    (void)context;
    return hardware_try_read(byte);
}

static int framer_write(void *context, const uint8_t *bytes, size_t length)
{
    (void)context;
    return hardware_write(bytes, length);
}

void pfe_board_init(void)
{
    pfe_uart_framer_init(&framer);
    fallback_time_ns = 0u;
    hardware_init();
}

uint64_t pfe_board_now_ns(void)
{
#ifdef PFE_HOST_STUB
    return fallback_time_ns;
#else
    return pfe_frk64f_time_ns();
#endif
}

pfe_status_t pfe_board_receive_frame(uint8_t *frame,
                                     size_t frame_capacity,
                                     size_t *frame_length)
{
    return pfe_uart_framer_poll(&framer,
                                framer_read,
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
    return pfe_uart_framer_send(framer_write, NULL, frame, frame_length);
}

void pfe_board_idle(void)
{
    hardware_idle();
}

const char *pfe_board_name(void)
{
    return "FRDM-K64F";
}

#include "pfe_board_port.h"

#include "pfe_uart_framer.h"
#ifdef PFE_CONFIG_HEADER
#include PFE_CONFIG_HEADER
#else
#include "board_config.h"
#endif

#if PFE_BOARD_UART_BAUD != 9600u
#error "MSP430 reference clock setup currently supports PFE_BOARD_UART_BAUD=9600 only"
#endif

static pfe_uart_framer_t framer;

#ifdef PFE_HOST_STUB
static uint64_t milliseconds;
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
#include <msp430.h>

static volatile uint64_t milliseconds;

static int uart_try_read(void *context, uint8_t *byte)
{
    (void)context;
    if ((UCA0IFG & UCRXIFG) == 0u) {
        return 0;
    }
    *byte = UCA0RXBUF;
    return 1;
}

static int uart_write(void *context, const uint8_t *bytes, size_t length)
{
    size_t index;
    (void)context;
    for (index = 0u; index < length; ++index) {
        while ((UCA0IFG & UCTXIFG) == 0u) {
        }
        UCA0TXBUF = bytes[index];
    }
    return 0;
}

void __attribute__((interrupt(TIMER0_A0_VECTOR))) pfe_timer0_a0_isr(void)
{
    ++milliseconds;
}
#endif

void pfe_board_init(void)
{
    pfe_uart_framer_init(&framer);
    milliseconds = 0u;
#ifndef PFE_HOST_STUB
    WDTCTL = WDTPW | WDTHOLD;
    PM5CTL0 &= (uint16_t)~LOCKLPM5;

    /* DCO/SMCLK = 8 MHz. */
    CSCTL0_H = CSKEY_H;
    CSCTL1 = DCOFSEL_3;
    CSCTL2 = SELA__VLOCLK | SELS__DCOCLK | SELM__DCOCLK;
    CSCTL3 = DIVA__1 | DIVS__1 | DIVM__1;
    CSCTL0_H = 0u;

    /* LaunchPad backchannel UART: P2.0 TX, P2.1 RX. Verify jumpers/revision. */
    P2SEL0 |= BIT0 | BIT1;
    P2SEL1 &= (uint8_t)~(BIT0 | BIT1);
    UCA0CTLW0 = UCSWRST | UCSSEL__SMCLK;
    /* 9600 baud at 8 MHz using 16x oversampling. */
    UCA0BRW = 52u;
    UCA0MCTLW = UCOS16 | UCBRF_1 | 0x4900u;
    UCA0CTLW0 &= (uint16_t)~UCSWRST;

    TA0CCR0 = 7999u;
    TA0CCTL0 = CCIE;
    TA0CTL = TASSEL__SMCLK | MC__UP | TACLR;
    __bis_SR_register(GIE);
#endif
}

uint64_t pfe_board_now_ns(void)
{
    uint64_t snapshot;
#ifndef PFE_HOST_STUB
    __disable_interrupt();
#endif
    snapshot = milliseconds;
#ifndef PFE_HOST_STUB
    __enable_interrupt();
#endif
    return snapshot * UINT64_C(1000000);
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
    milliseconds += 100u;
#else
    __no_operation();
#endif
}

const char *pfe_board_name(void)
{
    return "MSP430FR5994 LaunchPad";
}

/* Optional MCUXpresso SDK debug-console hooks for board_port.c. */
#include <stddef.h>
#include <stdint.h>

#include "board.h"
#include "clock_config.h"
#include "fsl_debug_console.h"
#include "pin_mux.h"

static volatile uint64_t coarse_time_ns;

void pfe_frk64f_hardware_init(void)
{
    BOARD_InitBootPins();
    BOARD_InitBootClocks();
    BOARD_InitDebugConsole();
    coarse_time_ns = 0u;
}

int pfe_frk64f_uart_try_read(uint8_t *byte)
{
    char value;
    if (byte == NULL) {
        return 0;
    }
    if (DbgConsole_TryGetchar(&value) != kStatus_Success) {
        return 0;
    }
    *byte = (uint8_t)value;
    return 1;
}

int pfe_frk64f_uart_write(const uint8_t *bytes, size_t length)
{
    size_t index;
    for (index = 0u; index < length; ++index) {
        if (DbgConsole_Putchar((char)bytes[index]) != kStatus_Success) {
            return -1;
        }
    }
    return 0;
}

uint64_t pfe_frk64f_time_ns(void)
{
    return coarse_time_ns;
}

void pfe_frk64f_idle(void)
{
    /* Replace with a hardware timer or RTOS delay for production. */
    SDK_DelayAtLeastUs(1000u, CLOCK_GetFreq(kCLOCK_CoreSysClk));
    coarse_time_ns += UINT64_C(1000000);
}

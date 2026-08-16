#include "pfe_board_profile.h"

const pfe_board_profile_t *pfe_board_profile(void)
{
    static const pfe_board_profile_t profile = {
        "pfe-rpi4", "raspberry-pi-4", "/etc/pfe/rpi4.pfe",
        PFE_FEATURE_ETHERNET | PFE_FEATURE_UART | PFE_FEATURE_SPI |
        PFE_FEATURE_I2C | PFE_FEATURE_GPIO
    };
    return &profile;
}

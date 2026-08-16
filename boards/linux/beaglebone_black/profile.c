#include "pfe_board_profile.h"

const pfe_board_profile_t *pfe_board_profile(void)
{
    static const pfe_board_profile_t profile = {
        "pfe-beaglebone-black", "beaglebone-black", "/etc/pfe/beaglebone-black.pfe",
        PFE_FEATURE_ETHERNET | PFE_FEATURE_UART | PFE_FEATURE_SPI |
        PFE_FEATURE_I2C | PFE_FEATURE_GPIO | PFE_FEATURE_CAN | PFE_FEATURE_PRU
    };
    return &profile;
}

#include "pfe_board_profile.h"

const pfe_board_profile_t *pfe_board_profile(void)
{
    static const pfe_board_profile_t profile = {
        "pfe-stm32mp135", "stm32mp135", "/etc/pfe/stm32mp135.pfe",
        PFE_FEATURE_ETHERNET | PFE_FEATURE_DUAL_ETH | PFE_FEATURE_UART |
        PFE_FEATURE_SPI | PFE_FEATURE_I2C | PFE_FEATURE_GPIO | PFE_FEATURE_CAN
    };
    return &profile;
}

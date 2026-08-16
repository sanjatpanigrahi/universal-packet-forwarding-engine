#ifndef PFE_BOARD_PROFILE_H
#define PFE_BOARD_PROFILE_H

#include <stdint.h>

#define PFE_FEATURE_ETHERNET (UINT32_C(1) << 0)
#define PFE_FEATURE_UART     (UINT32_C(1) << 1)
#define PFE_FEATURE_SPI      (UINT32_C(1) << 2)
#define PFE_FEATURE_I2C      (UINT32_C(1) << 3)
#define PFE_FEATURE_GPIO     (UINT32_C(1) << 4)
#define PFE_FEATURE_CAN      (UINT32_C(1) << 5)
#define PFE_FEATURE_PRU      (UINT32_C(1) << 6)
#define PFE_FEATURE_PCIE     (UINT32_C(1) << 7)
#define PFE_FEATURE_DUAL_ETH (UINT32_C(1) << 8)

typedef struct {
    const char *name;
    const char *hardware;
    const char *default_config;
    uint32_t features;
} pfe_board_profile_t;

const pfe_board_profile_t *pfe_board_profile(void);

#endif

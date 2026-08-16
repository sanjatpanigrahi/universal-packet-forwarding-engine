#ifndef PFE_STATUS_H
#define PFE_STATUS_H

typedef enum {
    PFE_OK = 0,
    PFE_ERR_ARGUMENT = -1,
    PFE_ERR_CAPACITY = -2,
    PFE_ERR_FORMAT = -3,
    PFE_ERR_VERSION = -4,
    PFE_ERR_CRC = -5,
    PFE_ERR_TTL = -6,
    PFE_ERR_NOT_FOUND = -7,
    PFE_ERR_IO = -8,
    PFE_ERR_CONFIG = -9,
    PFE_ERR_BUSY = -10
} pfe_status_t;

const char *pfe_status_string(pfe_status_t status);

#endif

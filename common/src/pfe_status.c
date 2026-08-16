#include "pfe_status.h"

const char *pfe_status_string(pfe_status_t status)
{
    switch (status) {
    case PFE_OK: return "ok";
    case PFE_ERR_ARGUMENT: return "invalid argument";
    case PFE_ERR_CAPACITY: return "capacity exceeded";
    case PFE_ERR_FORMAT: return "malformed data";
    case PFE_ERR_VERSION: return "unsupported version";
    case PFE_ERR_CRC: return "crc mismatch";
    case PFE_ERR_TTL: return "ttl expired";
    case PFE_ERR_NOT_FOUND: return "not found";
    case PFE_ERR_IO: return "i/o error";
    case PFE_ERR_CONFIG: return "configuration error";
    case PFE_ERR_BUSY: return "busy";
    default: return "unknown error";
    }
}

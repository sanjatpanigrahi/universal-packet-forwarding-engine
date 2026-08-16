#ifndef PFE_CRC32C_H
#define PFE_CRC32C_H

#include <stddef.h>
#include <stdint.h>

uint32_t pfe_crc32c_update(uint32_t crc, const uint8_t *data, size_t length);
uint32_t pfe_crc32c(const uint8_t *data, size_t length);

#endif

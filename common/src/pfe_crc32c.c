#include "pfe_crc32c.h"

uint32_t pfe_crc32c_update(uint32_t crc, const uint8_t *data, size_t length)
{
    size_t index;
    int bit;

    if (data == NULL && length != 0u) {
        return 0u;
    }

    crc = ~crc;
    for (index = 0u; index < length; ++index) {
        crc ^= (uint32_t)data[index];
        for (bit = 0; bit < 8; ++bit) {
            const uint32_t mask = (uint32_t)(-(int32_t)(crc & 1u));
            crc = (crc >> 1u) ^ (0x82F63B78u & mask);
        }
    }
    return ~crc;
}

uint32_t pfe_crc32c(const uint8_t *data, size_t length)
{
    return pfe_crc32c_update(0u, data, length);
}

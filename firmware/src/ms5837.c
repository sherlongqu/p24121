#include "ms5837.h"

#include <string.h>

#define MS5837_CMD_RESET 0x1Eu
#define MS5837_CMD_ADC_READ 0x00u
#define MS5837_CMD_PROM_READ 0xA0u
#define MS5837_CMD_CONVERT_D1 0x4Au
#define MS5837_CMD_CONVERT_D2 0x5Au

uint8_t ms5837_crc4(const uint16_t prom[7])
{
    uint16_t words[8];
    uint16_t remainder = 0;
    uint8_t byte_index;
    uint8_t bit;

    if (prom == NULL) {
        return 0;
    }

    memcpy(words, prom, 7 * sizeof(uint16_t));
    words[0] &= 0x0FFFu;
    words[7] = 0;

    for (byte_index = 0; byte_index < 16; ++byte_index) {
        if ((byte_index & 1u) != 0u) {
            remainder ^= (uint16_t)(words[byte_index >> 1] & 0x00FFu);
        } else {
            remainder ^= (uint16_t)(words[byte_index >> 1] >> 8);
        }
        for (bit = 0; bit < 8; ++bit) {
            if ((remainder & 0x8000u) != 0u) {
                remainder = (uint16_t)((remainder << 1) ^ 0x3000u);
            } else {
                remainder = (uint16_t)(remainder << 1);
            }
        }
    }

    return (uint8_t)((remainder >> 12) & 0x000Fu);
}

static int send_command(ms5837_t *sensor, uint8_t command)
{
    if (sensor->transfer(sensor->context, sensor->address, &command, 1, NULL, 0) != 0) {
        sensor->errors++;
        return -1;
    }
    return 0;
}

static int read_adc(ms5837_t *sensor, uint32_t *value)
{
    uint8_t command = MS5837_CMD_ADC_READ;
    uint8_t buffer[3];

    if (sensor->transfer(sensor->context, sensor->address, &command, 1, buffer, 3) != 0) {
        sensor->errors++;
        return -1;
    }

    *value = ((uint32_t)buffer[0] << 16)
             | ((uint32_t)buffer[1] << 8)
             | (uint32_t)buffer[2];
    return 0;
}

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

static ms5837_model_t detect_model(const ms5837_t *sensor)
{
    const uint16_t sensitivity = sensor->prom[1];

    if (sensitivity < 26000u || sensitivity > 49000u) {
        return MS5837_MODEL_UNKNOWN;
    }
    if (sensitivity > 37000u) {
        return MS5837_MODEL_02BA;
    }
    return MS5837_MODEL_30BA;
}

int ms5837_init(ms5837_t *sensor,
                ms5837_transfer_fn transfer,
                void *context,
                uint8_t address,
                ms5837_model_t model,
                ms5837_delay_fn delay_ms)
{
    uint8_t i;
    uint8_t command;
    uint8_t buffer[2];
    uint8_t crc_read;
    uint8_t crc_calculated;

    if (sensor == NULL || transfer == NULL) {
        return -1;
    }

    memset(sensor, 0, sizeof(*sensor));
    sensor->transfer = transfer;
    sensor->context = context;
    sensor->address = address;
    sensor->model = model;
    sensor->delay_ms = delay_ms;

    if (send_command(sensor, MS5837_CMD_RESET) != 0) {
        return -1;
    }
    if (sensor->delay_ms != NULL) {
        sensor->delay_ms(10);
    }

    for (i = 0; i < 7; ++i) {
        command = (uint8_t)(MS5837_CMD_PROM_READ + i * 2u);
        if (sensor->transfer(sensor->context, sensor->address, &command, 1,
                             buffer, 2) != 0) {
            sensor->errors++;
            return -2;
        }
        sensor->prom[i] = (uint16_t)(((uint16_t)buffer[0] << 8) | buffer[1]);
    }

    crc_read = (uint8_t)((sensor->prom[0] >> 12) & 0x000Fu);
    crc_calculated = ms5837_crc4(sensor->prom);
    if (crc_read != crc_calculated) {
        sensor->errors++;
        return -3;
    }

    if (sensor->model == MS5837_MODEL_AUTO) {
        sensor->model = detect_model(sensor);
    }

    return 0;
}

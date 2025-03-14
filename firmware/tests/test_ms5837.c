#include "test_util.h"

#include "ms5837.h"

#include <string.h>

typedef struct {
    uint16_t prom[7];
    uint32_t d1;
    uint32_t d2;
    uint32_t adc;
    int reads;
} fake_bus_t;

static int fake_transfer(void *context,
                         uint8_t address,
                         const uint8_t *tx,
                         size_t tx_length,
                         uint8_t *rx,
                         size_t rx_length)
{
    fake_bus_t *bus = (fake_bus_t *)context;
    uint8_t command;

    (void)address;
    if (tx == NULL || tx_length != 1) {
        return -1;
    }
    command = tx[0];
    bus->reads++;

    if (command == 0x1E) {
        return 0;
    }
    if (command >= 0xA0 && command <= 0xAC) {
        int index = (command - 0xA0) / 2;
        if (rx == NULL || rx_length != 2) {
            return -1;
        }
        rx[0] = (uint8_t)(bus->prom[index] >> 8);
        rx[1] = (uint8_t)(bus->prom[index] & 0xFF);
        return 0;
    }
    if (command == 0x4A) {
        bus->adc = bus->d1;
        return 0;
    }
    if (command == 0x5A) {
        bus->adc = bus->d2;
        return 0;
    }
    if (command == 0x00) {
        if (rx == NULL || rx_length != 3) {
            return -1;
        }
        rx[0] = (uint8_t)((bus->adc >> 16) & 0xFF);
        rx[1] = (uint8_t)((bus->adc >> 8) & 0xFF);
        rx[2] = (uint8_t)(bus->adc & 0xFF);
        return 0;
    }
    return -1;
}

static void make_sensor(ms5837_t *sensor, fake_bus_t *bus, ms5837_model_t model)
{
    uint8_t crc;

    memset(bus, 0, sizeof(*bus));
    bus->prom[0] = 0x0A00;
    bus->prom[1] = 40000;
    bus->prom[2] = 35000;
    bus->prom[3] = 30000;
    bus->prom[4] = 25000;
    bus->prom[5] = 20000;
    bus->prom[6] = 15000;
    crc = ms5837_crc4(bus->prom);
    bus->prom[0] = (uint16_t)((bus->prom[0] & 0x0FFF) | ((uint16_t)crc << 12));
    bus->d1 = 8000000;
    bus->d2 = 20000u * 256u;
    ms5837_init(sensor, fake_transfer, bus, 0x76, model, NULL);
}

void test_ms5837(void)
{
    fake_bus_t bus;
    ms5837_t sensor;
    uint8_t crc;

    memset(&bus, 0, sizeof(bus));
    bus.prom[0] = 0x0A00;
    bus.prom[1] = 40000;
    bus.prom[2] = 35000;
    bus.prom[3] = 30000;
    bus.prom[4] = 25000;
    bus.prom[5] = 20000;
    bus.prom[6] = 15000;
    crc = ms5837_crc4(bus.prom);
    bus.prom[0] = (uint16_t)((bus.prom[0] & 0x0FFF) | ((uint16_t)crc << 12));
    CHECK(ms5837_crc4(bus.prom) == crc);

    make_sensor(&sensor, &bus, MS5837_MODEL_AUTO);
    CHECK(sensor.model == MS5837_MODEL_02BA);
    CHECK(strcmp(ms5837_model_name(sensor.model), "MS5837-02BA") == 0);
    CHECK(ms5837_read(&sensor) == 0);
    CHECK_NEAR(sensor.temperature_c, 20.0f, 0.2f);
    CHECK(sensor.pressure_mbar > 1500.0f);
    CHECK(sensor.pressure_mbar < 1800.0f);

    /* Bad CRC is rejected. */
    make_sensor(&sensor, &bus, MS5837_MODEL_02BA);
    bus.prom[1] ^= 0x0001;
    CHECK(ms5837_init(&sensor, fake_transfer, &bus, 0x76,
                      MS5837_MODEL_02BA, NULL) == -3);

    /* 30BA scaling. */
    make_sensor(&sensor, &bus, MS5837_MODEL_30BA);
    bus.prom[1] = 30000;
    bus.prom[0] = (uint16_t)((bus.prom[0] & 0x0FFF) | ((uint16_t)ms5837_crc4(bus.prom) << 12));
    CHECK(ms5837_init(&sensor, fake_transfer, &bus, 0x76, MS5837_MODEL_30BA, NULL) == 0);
    CHECK(ms5837_read(&sensor) == 0);
    CHECK(sensor.temperature_c > -20.0f && sensor.temperature_c < 60.0f);
}

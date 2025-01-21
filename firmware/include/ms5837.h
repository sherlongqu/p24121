#ifndef MS5837_H
#define MS5837_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef int (*ms5837_transfer_fn)(void *context,
                                  uint8_t address,
                                  const uint8_t *tx,
                                  size_t tx_length,
                                  uint8_t *rx,
                                  size_t rx_length);

typedef void (*ms5837_delay_fn)(uint32_t milliseconds);

typedef enum {
    MS5837_MODEL_AUTO = 0,
    MS5837_MODEL_02BA = 1,
    MS5837_MODEL_30BA = 2,
    MS5837_MODEL_UNKNOWN = 3
} ms5837_model_t;

typedef struct {
    ms5837_transfer_fn transfer;
    ms5837_delay_fn delay_ms;
    void *context;
    uint8_t address;
    ms5837_model_t model;
    uint16_t prom[7];
    float pressure_mbar;
    float temperature_c;
    uint32_t errors;
} ms5837_t;

/*
 * Reset the sensor, read and CRC-check the PROM and detect the model.
 * Returns 0 on success, -1 on I2C failure, -2 on short read, -3 on CRC error.
 */
int ms5837_init(ms5837_t *sensor,
                ms5837_transfer_fn transfer,
                void *context,
                uint8_t address,
                ms5837_model_t model,
                ms5837_delay_fn delay_ms);

/* Perform one D1/D2 conversion. Returns 0 on success, negative on failure. */
int ms5837_read(ms5837_t *sensor);

uint8_t ms5837_crc4(const uint16_t prom[7]);

const char *ms5837_model_name(ms5837_model_t model);

#ifdef __cplusplus
}
#endif

#endif /* MS5837_H */

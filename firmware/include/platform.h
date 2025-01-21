#ifndef PLATFORM_H
#define PLATFORM_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

int platform_init(void);
void platform_shutdown(void);

uint64_t platform_monotonic_us(void);
uint64_t platform_epoch_us(void);
uint32_t platform_uptime_ms(void);
void platform_sleep_ms(uint32_t milliseconds);

int platform_i2c_transfer(uint8_t bus,
                          uint8_t address,
                          const uint8_t *tx,
                          size_t tx_length,
                          uint8_t *rx,
                          size_t rx_length);

/* Reads both pressure ports and the water temperature. */
int platform_sensor_read(float *water_mbar, float *air_mbar, float *temperature_c);

float platform_winch_line_m(void);
float platform_winch_current_a(void);
int platform_winch_set_pwm(float duty);

int platform_link_open(void);
int platform_link_read(uint8_t *buffer, size_t capacity, int timeout_ms);
int platform_link_write(const uint8_t *buffer, size_t length);
bool platform_link_connected(void);

uint16_t platform_battery_mv(void);
int8_t platform_cpu_temp_c(void);
int8_t platform_rssi_dbm(void);

void platform_log(const char *format, ...)
    __attribute__((format(printf, 1, 2)));

#ifdef __cplusplus
}
#endif

#endif /* PLATFORM_H */

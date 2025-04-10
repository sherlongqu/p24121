/*
 * RV1103 target platform — integration stubs.
 *
 * The portable payload application only depends on platform.h. This file is the
 * place where the real Linux drivers are bound:
 *
 *   - /dev/i2c-1 for the two MS5837 sensors (0x76 water, 0x77 air)
 *   - /dev/ttyS2 for the ZED-F9P NMEA stream and PPS GPIO
 *   - /dev/ttyS3 for the DJI MSDK/PSDK bridge
 *   - /dev/ttyS4 for the SX1262 radio byte pipe
 *   - PWM sysfs + quadrature encoder GPIO for the winch
 *
 * The stubs compile and fail closed, so an accidental target build cannot
 * command a winch or transmit on the radio.
 */
#define _POSIX_C_SOURCE 200809L

#include "platform.h"

#include <stdarg.h>
#include <stdio.h>
#include <time.h>
#include <unistd.h>

static uint64_t monotonic_us(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000ULL + (uint64_t)ts.tv_nsec / 1000ULL;
}

static uint64_t realtime_us(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    return (uint64_t)ts.tv_sec * 1000000ULL + (uint64_t)ts.tv_nsec / 1000ULL;
}

int platform_init(void)
{
    platform_log("RV1103 target stubs active; no hardware will be driven");
    return 0;
}

void platform_shutdown(void)
{
}

uint64_t platform_monotonic_us(void)
{
    return monotonic_us();
}

uint64_t platform_epoch_us(void)
{
    return realtime_us();
}

uint32_t platform_uptime_ms(void)
{
    return (uint32_t)(monotonic_us() / 1000u);
}

void platform_sleep_ms(uint32_t milliseconds)
{
    struct timespec request;
    request.tv_sec = (time_t)(milliseconds / 1000u);
    request.tv_nsec = (long)(milliseconds % 1000u) * 1000000L;
    nanosleep(&request, NULL);
}

int platform_i2c_transfer(uint8_t bus,
                          uint8_t address,
                          const uint8_t *tx,
                          size_t tx_length,
                          uint8_t *rx,
                          size_t rx_length)
{
    (void)bus;
    (void)address;
    (void)tx;
    (void)tx_length;
    (void)rx;
    (void)rx_length;
    return -1;
}

int platform_sensor_read(float *water_mbar, float *air_mbar, float *temperature_c)
{
    (void)water_mbar;
    (void)air_mbar;
    (void)temperature_c;
    return -1;
}

float platform_winch_line_m(void)
{
    return 0.0f;
}

float platform_winch_current_a(void)
{
    return 0.0f;
}

int platform_winch_set_pwm(float duty)
{
    (void)duty;
    return -1;
}

int platform_link_open(void)
{
    return -1;
}

int platform_link_read(uint8_t *buffer, size_t capacity, int timeout_ms)
{
    (void)buffer;
    (void)capacity;
    (void)timeout_ms;
    return -1;
}

int platform_link_write(const uint8_t *buffer, size_t length)
{
    (void)buffer;
    (void)length;
    return -1;
}

bool platform_link_connected(void)
{
    return false;
}

uint16_t platform_battery_mv(void)
{
    return 24000;
}

int8_t platform_cpu_temp_c(void)
{
    return 0;
}

int8_t platform_rssi_dbm(void)
{
    return -127;
}

void platform_log(const char *format, ...)
{
    va_list args;
    va_start(args, format);
    fprintf(stderr, "[payload] ");
    vfprintf(stderr, format, args);
    fprintf(stderr, "\n");
    va_end(args);
}

/*
 * Host platform for the AeroDepth payload simulator.
 *
 * It provides a virtual winch, pressure ports and a TCP server that speaks the
 * real AeroLink framing. The ground station can connect exactly as it would to
 * the radio dongle.
 */
#define _POSIX_C_SOURCE 200809L

#include "fw_config.h"
#include "platform.h"

#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <math.h>
#include <netinet/in.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

static int listen_fd = -1;
static int client_fd = -1;
static uint16_t listen_port = FW_TCP_PORT;
static uint64_t start_us = 0;
static uint64_t last_sim_us = 0;
static float sim_line_m = 0.0f;
static float sim_pwm = 0.0f;
static uint32_t rng_state = 0x24121u;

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

static float noise(void)
{
    rng_state ^= rng_state << 13;
    rng_state ^= rng_state >> 17;
    rng_state ^= rng_state << 5;
    return ((float)(rng_state & 0xFFFFu) / 32768.0f) - 1.0f;
}

static void sim_update(void)
{
    uint64_t now = monotonic_us();
    float dt;

    if (last_sim_us == 0) {
        last_sim_us = now;
        return;
    }
    dt = (float)(now - last_sim_us) / 1000000.0f;
    last_sim_us = now;
    if (dt <= 0.0f || dt > 0.2f) {
        dt = 0.02f;
    }

    sim_line_m += sim_pwm * 0.8f * dt;
    if (sim_line_m < 0.0f) {
        sim_line_m = 0.0f;
    }
    if (sim_line_m > 30.0f) {
        sim_line_m = 30.0f;
    }
}

static void accept_client(void)
{
    int fd;

    if (client_fd >= 0 || listen_fd < 0) {
        return;
    }
    fd = accept(listen_fd, NULL, NULL);
    if (fd < 0) {
        return;
    }
    fcntl(fd, F_SETFL, fcntl(fd, F_GETFL, 0) | O_NONBLOCK);
    client_fd = fd;
    platform_log("simulator client connected");
}

static void close_client(void)
{
    if (client_fd >= 0) {
        close(client_fd);
        client_fd = -1;
        platform_log("simulator client disconnected");
    }
}

int platform_init(void)
{
    struct sockaddr_in address;
    int reuse = 1;
    const char *port_text = getenv("AERODEPTH_PORT");

    start_us = monotonic_us();
    last_sim_us = start_us;
    if (port_text != NULL) {
        int port = atoi(port_text);
        if (port > 0 && port < 65536) {
            listen_port = (uint16_t)port;
        }
    }

    listen_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (listen_fd < 0) {
        perror("socket");
        return -1;
    }
    setsockopt(listen_fd, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));

    memset(&address, 0, sizeof(address));
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    address.sin_port = htons(listen_port);

    if (bind(listen_fd, (struct sockaddr *)&address, sizeof(address)) != 0) {
        perror("bind");
        close(listen_fd);
        listen_fd = -1;
        return -1;
    }
    if (listen(listen_fd, 1) != 0) {
        perror("listen");
        close(listen_fd);
        listen_fd = -1;
        return -1;
    }
    fcntl(listen_fd, F_SETFL, fcntl(listen_fd, F_GETFL, 0) | O_NONBLOCK);

    platform_log("AeroDepth simulator listening on 127.0.0.1:%u", listen_port);
    return 0;
}

void platform_shutdown(void)
{
    close_client();
    if (listen_fd >= 0) {
        close(listen_fd);
        listen_fd = -1;
    }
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
    return (uint32_t)((monotonic_us() - start_us) / 1000u);
}

void platform_sleep_ms(uint32_t milliseconds)
{
    struct timespec request;
    request.tv_sec = (time_t)(milliseconds / 1000u);
    request.tv_nsec = (long)(milliseconds % 1000u) * 1000000L;
    nanosleep(&request, NULL);
    sim_update();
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
    float t;
    float depth;
    float air;
    float rho;

    if (water_mbar == NULL || air_mbar == NULL || temperature_c == NULL) {
        return -1;
    }

    sim_update();
    t = (float)(monotonic_us() - start_us) / 1000000.0f;

    depth = sim_line_m > 0.22f ? sim_line_m - 0.15f : 0.0f;
    if (depth > 0.0f) {
        depth += 0.008f * sinf(2.0f * (float)M_PI * 0.42f * t)
                 + 0.004f * sinf(2.0f * (float)M_PI * 0.17f * t + 1.1f)
                 + 0.0015f * noise();
        if (depth < 0.0f) {
            depth = 0.0f;
        }
    }

    air = 1013.25f + 0.28f * sinf(2.0f * (float)M_PI * 0.09f * t)
          + 0.02f * noise();
    *temperature_c = 18.4f + 0.25f * sinf(2.0f * (float)M_PI * 0.01f * t)
                     + 0.02f * noise();
    rho = 998.2f;
    *air_mbar = air;
    *water_mbar = air + rho * 9.80665f * depth * 0.01f;
    return 0;
}

float platform_winch_line_m(void)
{
    sim_update();
    return sim_line_m;
}

float platform_winch_current_a(void)
{
    return fabsf(sim_pwm) > 0.1f ? 0.9f : 0.15f;
}

int platform_winch_set_pwm(float duty)
{
    if (!isfinite(duty)) {
        duty = 0.0f;
    }
    if (duty > 1.0f) {
        duty = 1.0f;
    }
    if (duty < -1.0f) {
        duty = -1.0f;
    }
    sim_pwm = duty;
    return 0;
}

int platform_link_open(void)
{
    return listen_fd >= 0 ? 0 : -1;
}

int platform_link_read(uint8_t *buffer, size_t capacity, int timeout_ms)
{
    ssize_t received;

    (void)timeout_ms;
    if (buffer == NULL || capacity == 0) {
        return -1;
    }

    accept_client();
    if (client_fd < 0) {
        return 0;
    }

    received = recv(client_fd, buffer, capacity, 0);
    if (received > 0) {
        return (int)received;
    }
    if (received == 0) {
        close_client();
        return -1;
    }
    if (errno == EAGAIN || errno == EWOULDBLOCK) {
        return 0;
    }
    close_client();
    return -1;
}

int platform_link_write(const uint8_t *buffer, size_t length)
{
    size_t sent = 0;

    if (client_fd < 0 || buffer == NULL) {
        return -1;
    }

    while (sent < length) {
        ssize_t written = send(client_fd, buffer + sent, length - sent,
                               MSG_NOSIGNAL);
        if (written > 0) {
            sent += (size_t)written;
            continue;
        }
        if (written < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
            continue;
        }
        close_client();
        return -1;
    }
    return (int)sent;
}

bool platform_link_connected(void)
{
    accept_client();
    return client_fd >= 0;
}

uint16_t platform_battery_mv(void)
{
    return 24600;
}

int8_t platform_cpu_temp_c(void)
{
    return 44;
}

int8_t platform_rssi_dbm(void)
{
    return -63;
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

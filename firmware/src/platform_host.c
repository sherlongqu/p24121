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

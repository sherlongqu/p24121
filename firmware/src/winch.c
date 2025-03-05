#include "winch.h"

#include <math.h>
#include <stddef.h>

#define WINCH_MAX_LINE_M 30.0f
#define WINCH_MIN_LINE_M 0.0f
#define WINCH_STALL_TIME_MS 1000u

void winch_init(winch_controller_t *winch)
{
    if (winch == NULL) {
        return;
    }
    winch->kp = 1.2f;
    winch->ki = 0.25f;
    winch->kd = 0.05f;
    winch->integral = 0.0f;
    winch->last_error = 0.0f;
    winch->target_line_m = 0.0f;
    winch->output_limit = 1.0f;
    winch->stall_current_a = 2.5f;
    winch->last_line_m = 0.0f;
    winch->stall_ms = 0;
    winch->fault = 0;
    winch->initialized = true;
}

void winch_set_target(winch_controller_t *winch, float line_m)
{
    if (winch == NULL) {
        return;
    }
    if (line_m < WINCH_MIN_LINE_M) {
        line_m = WINCH_MIN_LINE_M;
    }
    if (line_m > WINCH_MAX_LINE_M) {
        line_m = WINCH_MAX_LINE_M;
    }
    winch->target_line_m = line_m;
}

void winch_stop(winch_controller_t *winch)
{
    if (winch == NULL) {
        return;
    }
    winch->target_line_m = winch->last_line_m;
    winch->integral = 0.0f;
    winch->last_error = 0.0f;
    winch->stall_ms = 0;
}

int winch_update(winch_controller_t *winch,
                 float line_m,
                 float current_a,
                 float dt_s,
                 float *pwm_out)
{
    float error;
    float derivative;
    float output;
    float movement;
    float dt;

    if (winch == NULL || pwm_out == NULL) {
        return 0;
    }
    if (!winch->initialized) {
        winch_init(winch);
    }

    dt = dt_s;
    if (!isfinite(dt) || dt <= 0.0f || dt > 0.5f) {
        dt = 0.05f;
    }

    *pwm_out = 0.0f;
    if (winch->fault != 0) {
        return 1;
    }

    if (!isfinite(line_m)) {
        winch->fault = 1;
        return 1;
    }

    error = winch->target_line_m - line_m;
    derivative = (error - winch->last_error) / dt;

    if (fabsf(error) > 0.05f) {
        winch->integral += winch->ki * error * dt;
        if (winch->integral > 0.5f) {
            winch->integral = 0.5f;
        }
        if (winch->integral < -0.5f) {
            winch->integral = -0.5f;
        }
    } else {
        /* Bleed the integrator near the target to avoid limit-cycle hunting. */
        winch->integral *= 0.8f;
    }

    output = winch->kp * error + winch->integral + winch->kd * derivative;
    if (output > winch->output_limit) {
        output = winch->output_limit;
    }
    if (output < -winch->output_limit) {
        output = -winch->output_limit;
    }
    if (fabsf(error) < 0.02f) {
        output = 0.0f;
    }

    movement = fabsf(line_m - winch->last_line_m);
    if (fabsf(output) > 0.2f && movement < 0.001f
        && current_a > winch->stall_current_a) {
        winch->stall_ms += (uint32_t)(dt * 1000.0f);
    } else {
        winch->stall_ms = 0;
    }

    if (winch->stall_ms >= WINCH_STALL_TIME_MS) {
        winch->fault = 1;
        winch->integral = 0.0f;
        *pwm_out = 0.0f;
        return 1;
    }

    winch->last_line_m = line_m;
    winch->last_error = error;
    *pwm_out = output;
    return 0;
}

const char *winch_fault_name(uint8_t fault)
{
    switch (fault) {
    case 1:
        return "stall";
    default:
        return "none";
    }
}

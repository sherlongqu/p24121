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

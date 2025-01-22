#ifndef WINCH_H
#define WINCH_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    float kp;
    float ki;
    float kd;
    float integral;
    float last_error;
    float target_line_m;
    float output_limit;
    float stall_current_a;
    float last_line_m;
    uint32_t stall_ms;
    uint8_t fault; /* 0 none, 1 stall */
    bool initialized;
} winch_controller_t;

void winch_init(winch_controller_t *winch);
void winch_set_target(winch_controller_t *winch, float line_m);
void winch_stop(winch_controller_t *winch);

/*
 * Update the controller.
 *
 * line_m is the measured line length, current_a the motor current and dt_s the
 * control period. pwm_out receives a command in [-1, 1], positive paying out.
 *
 * Returns 0 normally, 1 when a stall fault is latched.
 */
int winch_update(winch_controller_t *winch,
                 float line_m,
                 float current_a,
                 float dt_s,
                 float *pwm_out);

const char *winch_fault_name(uint8_t fault);

#ifdef __cplusplus
}
#endif

#endif /* WINCH_H */

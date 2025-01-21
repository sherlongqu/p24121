#ifndef MISSION_H
#define MISSION_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    MISSION_IDLE = 0,
    MISSION_ARMED = 1,
    MISSION_DEPLOYING = 2,
    MISSION_SETTLING = 3,
    MISSION_MEASURING = 4,
    MISSION_RETRACTING = 5,
    MISSION_COMPLETE = 6,
    MISSION_FAULT = 7
} mission_state_t;

typedef struct {
    float line_m;
    float depth_m;
    bool depth_stable;
    bool winch_stall;
    uint16_t battery_mv;
} mission_inputs_t;

typedef struct {
    uint16_t code;
    uint8_t severity;
    float argument;
} mission_event_t;

#define MISSION_EVENT_QUEUE 8

typedef struct {
    mission_state_t state;
    uint64_t state_enter_us;
    uint64_t stable_since_us;
    uint64_t mission_start_us;
    float target_line_m;
    float settle_time_s;
    float measure_time_s;
    float deploy_timeout_s;
    float settle_timeout_s;
    float retract_timeout_s;
    uint16_t low_battery_mv;
    uint16_t fault_code;
    mission_event_t events[MISSION_EVENT_QUEUE];
    uint8_t event_head;
    uint8_t event_count;
} mission_t;

void mission_init(mission_t *mission);

int mission_start(mission_t *mission,
                  float target_line_m,
                  float measure_time_s,
                  uint64_t now_us);
int mission_stop(mission_t *mission, uint64_t now_us);
int mission_abort(mission_t *mission, uint64_t now_us);
int mission_clear_fault(mission_t *mission, uint64_t now_us);

void mission_update(mission_t *mission,
                    const mission_inputs_t *inputs,
                    uint64_t now_us);

bool mission_pop_event(mission_t *mission, mission_event_t *event);

const char *mission_state_name(mission_state_t state);

#ifdef __cplusplus
}
#endif

#endif /* MISSION_H */

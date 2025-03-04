#include "mission.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

static void emit_event(mission_t *mission,
                       uint16_t code,
                       uint8_t severity,
                       float argument)
{
    uint8_t index;

    if (mission->event_count >= MISSION_EVENT_QUEUE) {
        return;
    }
    index = (uint8_t)((mission->event_head + mission->event_count) % MISSION_EVENT_QUEUE);
    mission->events[index].code = code;
    mission->events[index].severity = severity;
    mission->events[index].argument = argument;
    mission->event_count++;
}

static void enter_state(mission_t *mission, mission_state_t state, uint64_t now_us)
{
    mission->state = state;
    mission->state_enter_us = now_us;
    if (state == MISSION_SETTLING) {
        mission->stable_since_us = 0;
    }
}

static void enter_fault(mission_t *mission,
                        uint16_t code,
                        uint64_t now_us,
                        float argument)
{
    uint8_t severity = 2;
    mission->fault_code = code;
    enter_state(mission, MISSION_FAULT, now_us);
    emit_event(mission, code, severity, argument);
}

static float elapsed_s(const mission_t *mission, uint64_t now_us)
{
    if (now_us <= mission->state_enter_us) {
        return 0.0f;
    }
    return (float)(now_us - mission->state_enter_us) / 1000000.0f;
}

void mission_init(mission_t *mission)
{
    if (mission == NULL) {
        return;
    }
    memset(mission, 0, sizeof(*mission));
    mission->state = MISSION_IDLE;
    mission->target_line_m = 12.0f;
    mission->settle_time_s = 2.0f;
    mission->measure_time_s = 5.0f;
    mission->deploy_timeout_s = 60.0f;
    mission->settle_timeout_s = 20.0f;
    mission->retract_timeout_s = 60.0f;
    mission->low_battery_mv = 21000;
}

int mission_start(mission_t *mission,
                  float target_line_m,
                  float measure_time_s,
                  uint64_t now_us)
{
    if (mission == NULL) {
        return -1;
    }
    if (mission->state != MISSION_IDLE && mission->state != MISSION_COMPLETE) {
        return -1;
    }

    if (isfinite(target_line_m) && target_line_m >= 0.2f) {
        mission->target_line_m = target_line_m;
    }
    if (isfinite(measure_time_s) && measure_time_s >= 1.0f) {
        mission->measure_time_s = measure_time_s;
    }

    mission->fault_code = 0;
    mission->mission_start_us = now_us;
    enter_state(mission, MISSION_DEPLOYING, now_us);
    emit_event(mission, 1, 0, mission->target_line_m);
    emit_event(mission, 2, 0, mission->target_line_m);
    return 0;
}

int mission_stop(mission_t *mission, uint64_t now_us)
{
    if (mission == NULL) {
        return -1;
    }

    switch (mission->state) {
    case MISSION_IDLE:
        return 0;
    case MISSION_COMPLETE:
    case MISSION_FAULT:
        enter_state(mission, MISSION_IDLE, now_us);
        return 0;
    case MISSION_RETRACTING:
        return 0;
    default:
        enter_state(mission, MISSION_RETRACTING, now_us);
        emit_event(mission, 6, 0, mission->target_line_m);
        return 0;
    }
}

int mission_abort(mission_t *mission, uint64_t now_us)
{
    if (mission == NULL) {
        return -1;
    }
    if (mission->state == MISSION_IDLE) {
        return 0;
    }
    enter_state(mission, MISSION_FAULT, now_us);
    mission->fault_code = 8;
    emit_event(mission, 8, 1, 0.0f);
    return 0;
}

int mission_clear_fault(mission_t *mission, uint64_t now_us)
{
    if (mission == NULL) {
        return -1;
    }
    if (mission->state != MISSION_FAULT && mission->state != MISSION_COMPLETE) {
        return -1;
    }
    mission->fault_code = 0;
    enter_state(mission, MISSION_IDLE, now_us);
    return 0;
}

void mission_update(mission_t *mission,
                    const mission_inputs_t *inputs,
                    uint64_t now_us)
{
    float elapsed;

    if (mission == NULL || inputs == NULL) {
        return;
    }

    if (mission->state == MISSION_IDLE || mission->state == MISSION_COMPLETE) {
        return;
    }

    if (mission->state != MISSION_FAULT) {
        if (inputs->battery_mv > 0 && inputs->battery_mv < mission->low_battery_mv) {
            enter_fault(mission, 11, now_us, (float)inputs->battery_mv);
            return;
        }
        if (inputs->winch_stall) {
            enter_fault(mission, 9, now_us, inputs->line_m);
            return;
        }
    }

    elapsed = elapsed_s(mission, now_us);

    switch (mission->state) {
    case MISSION_ARMED:
        enter_state(mission, MISSION_DEPLOYING, now_us);
        emit_event(mission, 2, 0, mission->target_line_m);
        break;

    case MISSION_DEPLOYING:
        if (inputs->line_m >= mission->target_line_m - 0.05f
            || (inputs->line_m > 1.0f && inputs->depth_stable
                && inputs->depth_m > 0.5f)) {
            enter_state(mission, MISSION_SETTLING, now_us);
            emit_event(mission, 3, 0, inputs->depth_m);
        } else if (elapsed > mission->deploy_timeout_s) {
            enter_fault(mission, 10, now_us, inputs->line_m);
        }
        break;

    case MISSION_SETTLING:
        if (inputs->depth_stable) {
            if (mission->stable_since_us == 0) {
                mission->stable_since_us = now_us;
            }
            if ((float)(now_us - mission->stable_since_us) / 1000000.0f
                >= mission->settle_time_s) {
                enter_state(mission, MISSION_MEASURING, now_us);
                emit_event(mission, 4, 0, inputs->depth_m);
            }
        } else {
            mission->stable_since_us = 0;
        }
        if (elapsed > mission->settle_timeout_s) {
            enter_fault(mission, 10, now_us, inputs->depth_m);
        }
        break;

    case MISSION_MEASURING:
        if (elapsed >= mission->measure_time_s) {
            enter_state(mission, MISSION_RETRACTING, now_us);
            emit_event(mission, 5, 0, inputs->depth_m);
            emit_event(mission, 6, 0, mission->target_line_m);
        }
        break;

    case MISSION_RETRACTING:
        if (inputs->line_m <= 0.2f) {
            enter_state(mission, MISSION_COMPLETE, now_us);
            emit_event(mission, 7, 0, inputs->depth_m);
        } else if (elapsed > mission->retract_timeout_s) {
            enter_fault(mission, 10, now_us, inputs->line_m);
        }
        break;

    default:
        break;
    }
}

bool mission_pop_event(mission_t *mission, mission_event_t *event)
{
    if (mission == NULL || event == NULL || mission->event_count == 0) {
        return false;
    }
    *event = mission->events[mission->event_head];
    mission->event_head = (uint8_t)((mission->event_head + 1u) % MISSION_EVENT_QUEUE);
    mission->event_count--;
    return true;
}

const char *mission_state_name(mission_state_t state)
{
    switch (state) {
    case MISSION_IDLE:
        return "IDLE";
    case MISSION_ARMED:
        return "ARMED";
    case MISSION_DEPLOYING:
        return "DEPLOYING";
    case MISSION_SETTLING:
        return "SETTLING";
    case MISSION_MEASURING:
        return "MEASURING";
    case MISSION_RETRACTING:
        return "RETRACTING";
    case MISSION_COMPLETE:
        return "COMPLETE";
    case MISSION_FAULT:
        return "FAULT";
    default:
        return "UNKNOWN";
    }
}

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

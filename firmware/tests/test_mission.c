#include "test_util.h"

#include "mission.h"

static void drain_events(mission_t *mission)
{
    mission_event_t event;
    while (mission_pop_event(mission, &event)) {
    }
}

#include "test_util.h"

#include "mission.h"

static void drain_events(mission_t *mission)
{
    mission_event_t event;
    while (mission_pop_event(mission, &event)) {
    }
}

void test_mission(void)
{
    mission_t mission;
    mission_inputs_t inputs;
    mission_event_t event;
    uint64_t t = 1000000;

    mission_init(&mission);
    CHECK(mission.state == MISSION_IDLE);
    CHECK(mission_start(&mission, 12.0f, 5.0f, t) == 0);
    CHECK(mission.state == MISSION_DEPLOYING);
    CHECK(mission.target_line_m == 12.0f);
    CHECK(mission_pop_event(&mission, &event));
    CHECK(event.code == 1);
    CHECK(mission_pop_event(&mission, &event));
    CHECK(event.code == 2);

    inputs.line_m = 0.0f;
    inputs.depth_m = 0.0f;
    inputs.depth_stable = false;
    inputs.winch_stall = false;
    inputs.battery_mv = 24000;

    t += 1000000;
    mission_update(&mission, &inputs, t);
    CHECK(mission.state == MISSION_DEPLOYING);

    inputs.line_m = 12.0f;
    t += 1000000;
    mission_update(&mission, &inputs, t);
    CHECK(mission.state == MISSION_SETTLING);
    CHECK(mission_pop_event(&mission, &event));
    CHECK(event.code == 3);

    inputs.depth_stable = true;
    inputs.depth_m = 11.8f;
    t += 1000000;
    mission_update(&mission, &inputs, t);
    CHECK(mission.state == MISSION_SETTLING);

    t += 2100000;
    mission_update(&mission, &inputs, t);
    CHECK(mission.state == MISSION_MEASURING);
    CHECK(mission_pop_event(&mission, &event));
    CHECK(event.code == 4);

    t += 5100000;
    mission_update(&mission, &inputs, t);
    CHECK(mission.state == MISSION_RETRACTING);
    CHECK(mission_pop_event(&mission, &event));
    CHECK(event.code == 5);
    CHECK(mission_pop_event(&mission, &event));
    CHECK(event.code == 6);

    inputs.line_m = 0.1f;
    t += 1000000;
    mission_update(&mission, &inputs, t);
    CHECK(mission.state == MISSION_COMPLETE);
    CHECK(mission_pop_event(&mission, &event));
    CHECK(event.code == 7);

    /* A second mission can start from COMPLETE. */
    CHECK(mission_start(&mission, 6.0f, 3.0f, t) == 0);
    CHECK(mission.state == MISSION_DEPLOYING);

    /* Abort latches FAULT; clear returns to IDLE. */
    CHECK(mission_abort(&mission, t) == 0);
    CHECK(mission.state == MISSION_FAULT);
    CHECK(mission_clear_fault(&mission, t) == 0);
    CHECK(mission.state == MISSION_IDLE);

    /* Early bottom contact: stable depth before the line target. */
    drain_events(&mission);
    CHECK(mission_start(&mission, 12.0f, 5.0f, t) == 0);
    inputs.line_m = 5.0f;
    inputs.depth_m = 4.8f;
    inputs.depth_stable = true;
    t += 1000000;
    mission_update(&mission, &inputs, t);
    CHECK(mission.state == MISSION_SETTLING);

    /* Deploy timeout. */
    mission_init(&mission);
    inputs.line_m = 0.0f;
    inputs.depth_stable = false;
    t = 1000000;
    CHECK(mission_start(&mission, 12.0f, 5.0f, t) == 0);
    t += 61000000;
    mission_update(&mission, &inputs, t);
    CHECK(mission.state == MISSION_FAULT);
    CHECK(mission.fault_code == 10);

    /* Low battery. */
    mission_init(&mission);
    inputs.battery_mv = 20000;
    t = 1000000;
    CHECK(mission_start(&mission, 12.0f, 5.0f, t) == 0);
    t += 1000000;
    mission_update(&mission, &inputs, t);
    CHECK(mission.state == MISSION_FAULT);
    CHECK(mission.fault_code == 11);

    /* Winch stall. */
    mission_init(&mission);
    inputs.battery_mv = 24000;
    inputs.winch_stall = true;
    t = 1000000;
    CHECK(mission_start(&mission, 12.0f, 5.0f, t) == 0);
    t += 1000000;
    mission_update(&mission, &inputs, t);
    CHECK(mission.state == MISSION_FAULT);
    CHECK(mission.fault_code == 9);
}

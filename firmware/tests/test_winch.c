#include "test_util.h"

#include "winch.h"

void test_winch(void)
{
    winch_controller_t winch;
    float line = 0.0f;
    float pwm = 0.0f;
    int rc = 0;
    int i;

    winch_init(&winch);
    winch_set_target(&winch, 5.0f);
    CHECK_NEAR(winch.target_line_m, 5.0f, 1e-6f);

    for (i = 0; i < 1500; ++i) {
        rc = winch_update(&winch, line, 0.5f, 0.02f, &pwm);
        line += pwm * 0.8f * 0.02f;
        if (line < 0.0f) {
            line = 0.0f;
        }
    }
    CHECK(rc == 0);
    CHECK_NEAR(line, 5.0f, 0.15f);
    CHECK_NEAR(pwm, 0.0f, 0.15f);

    winch_set_target(&winch, 100.0f);
    CHECK_NEAR(winch.target_line_m, 30.0f, 1e-6f);
    winch_set_target(&winch, -3.0f);
    CHECK_NEAR(winch.target_line_m, 0.0f, 1e-6f);

    /* Stall: commanded payout, no movement, high current. */
    winch_init(&winch);
    winch_set_target(&winch, 10.0f);
    for (i = 0; i < 60; ++i) {
        rc = winch_update(&winch, 0.0f, 3.0f, 0.02f, &pwm);
    }
    CHECK(rc == 1);
    CHECK(winch.fault == 1);
    CHECK_NEAR(pwm, 0.0f, 1e-6f);

    /* Once latched, the fault stays latched and the output stays at zero. */
    rc = winch_update(&winch, 0.0f, 0.0f, 0.02f, &pwm);
    CHECK(rc == 1);
    CHECK_NEAR(pwm, 0.0f, 1e-6f);
}

#include "test_util.h"

#include <stdio.h>

int g_checks = 0;
int g_failures = 0;

void test_crc(void);
void test_cobs(void);
void test_frame_roundtrip(void);
void test_stream(void);
void test_payloads(void);
void test_golden_frame(void);
void test_nmea(void);
void test_dji_link(void);
void test_ms5837(void);
void test_winch(void);
void test_mission(void);
void test_depth_service(void);

int main(void)
{
    printf("firmware test suite\n");
    RUN_TEST(test_crc);
    RUN_TEST(test_cobs);
    RUN_TEST(test_frame_roundtrip);
    RUN_TEST(test_stream);
    RUN_TEST(test_payloads);
    RUN_TEST(test_golden_frame);
    RUN_TEST(test_nmea);
    RUN_TEST(test_dji_link);
    RUN_TEST(test_ms5837);
    RUN_TEST(test_winch);
    RUN_TEST(test_mission);
    RUN_TEST(test_depth_service);

    printf("\n%d checks, %d failure(s)\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}

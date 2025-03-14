#include "test_util.h"

#include "nmea.h"

#include <stdio.h>
#include <string.h>

void test_nmea(void)
{
    nmea_fix_t fix;
    nmea_rmc_t rmc;
    const char *gga =
        "$GPGGA,123519,4807.038,N,01131.000,E,1,08,0.9,545.4,M,46.9,M,,*47";
    const char *rtk_gga =
        "$GNGGA,082736.00,3113.82500,N,12128.42200,E,4,31,0.6,12.345,M,0.0,M,1.2,0001*55";
    const char *no_fix =
        "$GPGGA,123519,,,,,0,00,99.9,,,,,,*7C";
    const char *rmc_north =
        "$GPRMC,123519,A,4807.038,N,01131.000,E,022.4,084.4,230394,003.1,W*6A";
    const char *rmc_south =
        "$GNRMC,082736.00,A,3352.12345,S,15112.54321,E,0.02,180.0,020725,,,A*6D";

    CHECK(nmea_checksum_valid(gga));
    CHECK(nmea_checksum_valid(rtk_gga));
    CHECK(!nmea_checksum_valid("$GPGGA,123519*00"));
    CHECK(!nmea_checksum_valid("no dollar at all"));
    CHECK(nmea_checksum(gga) == 0x47);

    memset(&fix, 0, sizeof(fix));
    CHECK(nmea_parse_gga(gga, &fix) == 0);
    CHECK(fix.valid);
    CHECK(fix.fix_quality == 1);
    CHECK(fix.satellites == 8);
    CHECK_NEAR(fix.latitude_deg, 48.1173, 1e-4);
    CHECK_NEAR(fix.longitude_deg, 11.5166667, 1e-5);
    CHECK_NEAR(fix.altitude_msl_m, 545.4f, 1e-3f);
    CHECK_NEAR(fix.geoid_separation_m, 46.9f, 1e-3f);
    CHECK_NEAR(fix.hdop, 0.9f, 1e-4f);

    CHECK(nmea_parse_gga(rtk_gga, &fix) == 0);
    CHECK(fix.valid);
    CHECK(fix.fix_quality == 4);
    CHECK(fix.satellites == 31);
    CHECK_NEAR(fix.latitude_deg, 31.2304167, 1e-5);
    CHECK_NEAR(fix.longitude_deg, 121.4737, 1e-5);

    CHECK(nmea_parse_gga(no_fix, &fix) == 0);
    CHECK(!fix.valid);
    CHECK(fix.fix_quality == 0);

    {
        char broken[128];
        snprintf(broken, sizeof(broken), "%s", gga);
        broken[strlen(broken) - 1] = '0';
        CHECK(nmea_parse_gga(broken, &fix) == -1);
    }

    memset(&rmc, 0, sizeof(rmc));
    CHECK(nmea_parse_rmc(rmc_north, &rmc) == 0);
    CHECK(rmc.valid);
    CHECK_NEAR(rmc.latitude_deg, 48.1173, 1e-4);
    CHECK_NEAR(rmc.longitude_deg, 11.5166667, 1e-5);
    CHECK_NEAR(rmc.speed_knots, 22.4f, 1e-3f);
    CHECK_NEAR(rmc.course_deg, 84.4f, 1e-3f);
    CHECK(rmc.utc.hour == 12 && rmc.utc.minute == 35 && rmc.utc.second == 19);
    CHECK(rmc.utc.day == 23 && rmc.utc.month == 3 && rmc.utc.year == 1994);

    CHECK(nmea_parse_rmc(rmc_south, &rmc) == 0);
    CHECK_NEAR(rmc.latitude_deg, -33.8687242, 1e-5);
    CHECK_NEAR(rmc.longitude_deg, 151.2090535, 1e-5);
}

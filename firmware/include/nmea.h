#ifndef NMEA_H
#define NMEA_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    double latitude_deg;
    double longitude_deg;
    float altitude_msl_m;
    float geoid_separation_m;
    float hdop;
    uint8_t fix_quality;
    uint8_t satellites;
    bool valid;
} nmea_fix_t;

typedef struct {
    uint16_t year;
    uint8_t month;
    uint8_t day;
    uint8_t hour;
    uint8_t minute;
    uint8_t second;
    bool valid;
} nmea_utc_t;

typedef struct {
    nmea_utc_t utc;
    double latitude_deg;
    double longitude_deg;
    float speed_knots;
    float course_deg;
    bool valid;
} nmea_rmc_t;

/* XOR checksum between '$' and '*'. */
uint8_t nmea_checksum(const char *sentence);
bool nmea_checksum_valid(const char *sentence);

/* Parse a GGA sentence. Returns 0 on success, -1 on malformed input. */
int nmea_parse_gga(const char *sentence, nmea_fix_t *fix);

/* Parse an RMC sentence. Returns 0 on success, -1 on malformed input. */
int nmea_parse_rmc(const char *sentence, nmea_rmc_t *rmc);

#ifdef __cplusplus
}
#endif

#endif /* NMEA_H */

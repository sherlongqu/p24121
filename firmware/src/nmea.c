#include "nmea.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#define NMEA_MAX_BODY 160

static int hex_value(char c)
{
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'A' && c <= 'F') {
        return c - 'A' + 10;
    }
    if (c >= 'a' && c <= 'f') {
        return c - 'a' + 10;
    }
    return -1;
}

uint8_t nmea_checksum(const char *sentence)
{
    const char *start;
    const char *cursor;
    uint8_t checksum = 0;

    if (sentence == NULL) {
        return 0;
    }
    start = strchr(sentence, '$');
    if (start == NULL) {
        start = sentence;
    } else {
        start++;
    }

    for (cursor = start; *cursor != '\0' && *cursor != '*'; ++cursor) {
        checksum ^= (uint8_t)*cursor;
    }
    return checksum;
}

bool nmea_checksum_valid(const char *sentence)
{
    const char *star;
    int high;
    int low;

    if (sentence == NULL) {
        return false;
    }
    star = strchr(sentence, '*');
    if (star == NULL || star[1] == '\0' || star[2] == '\0') {
        return false;
    }
    high = hex_value(star[1]);
    low = hex_value(star[2]);
    if (high < 0 || low < 0) {
        return false;
    }
    return nmea_checksum(sentence) == (uint8_t)((high << 4) | low);
}

static int copy_body(const char *sentence, char *body, size_t capacity)
{
    const char *start = strchr(sentence, '$');
    const char *star;
    size_t length;

    if (start == NULL || capacity == 0) {
        return -1;
    }
    start++;
    star = strchr(start, '*');
    if (star == NULL) {
        return -1;
    }
    length = (size_t)(star - start);
    if (length == 0 || length >= capacity) {
        return -1;
    }
    memcpy(body, start, length);
    body[length] = '\0';
    return 0;
}

static void copy_text(char *destination, size_t capacity, const char *source)
{
    size_t length;

    if (destination == NULL || capacity == 0 || source == NULL) {
        return;
    }
    length = strlen(source);
    if (length >= capacity) {
        length = capacity - 1;
    }
    memcpy(destination, source, length);
    destination[length] = '\0';
}

static int next_field(const char **cursor, char *out, size_t capacity)
{
    const char *start;
    const char *comma;
    size_t length;

    if (cursor == NULL || *cursor == NULL || out == NULL || capacity == 0) {
        return -1;
    }

    start = *cursor;
    comma = strchr(start, ',');
    length = comma != NULL ? (size_t)(comma - start) : strlen(start);
    if (length >= capacity) {
        return -1;
    }
    memcpy(out, start, length);
    out[length] = '\0';
    *cursor = comma != NULL ? comma + 1 : start + length;
    return 0;
}

static int parse_degrees(const char *value, const char *hemisphere, double *result)
{
    char *end = NULL;
    double raw;
    double degrees;
    double minutes;

    if (value == NULL || value[0] == '\0' || result == NULL) {
        return -1;
    }

    raw = strtod(value, &end);
    if (end == value || !isfinite(raw) || raw < 0.0) {
        return -1;
    }

    degrees = floor(raw / 100.0);
    minutes = raw - degrees * 100.0;
    if (minutes < 0.0 || minutes >= 60.0) {
        return -1;
    }

    *result = degrees + minutes / 60.0;
    if (hemisphere != NULL) {
        if (hemisphere[0] == 'S' || hemisphere[0] == 'W') {
            *result = -*result;
        } else if (hemisphere[0] != 'N' && hemisphere[0] != 'E') {
            return -1;
        }
    }
    return 0;
}

static int parse_utc(const char *value, nmea_utc_t *utc)
{
    double raw;
    char *end = NULL;
    int hours;
    int minutes;
    int seconds;

    if (value == NULL || value[0] == '\0' || utc == NULL) {
        return -1;
    }
    raw = strtod(value, &end);
    if (end == value || !isfinite(raw) || raw < 0.0) {
        return -1;
    }
    hours = (int)(raw / 10000.0);
    minutes = (int)((raw - hours * 10000.0) / 100.0);
    seconds = (int)(raw - hours * 10000.0 - minutes * 100.0);
    if (hours > 23 || minutes > 59 || seconds > 60) {
        return -1;
    }
    utc->hour = (uint8_t)hours;
    utc->minute = (uint8_t)minutes;
    utc->second = (uint8_t)seconds;
    utc->valid = true;
    return 0;
}

static int parse_date(const char *value, nmea_utc_t *utc)
{
    char *end = NULL;
    long raw;

    if (value == NULL || value[0] == '\0' || utc == NULL) {
        return -1;
    }
    raw = strtol(value, &end, 10);
    if (end == value || raw < 0) {
        return -1;
    }
    utc->day = (uint8_t)(raw / 10000);
    utc->month = (uint8_t)((raw / 100) % 100);
    utc->year = (uint16_t)(raw % 100);
    utc->year = (uint16_t)(utc->year >= 70 ? 1900 + utc->year : 2000 + utc->year);
    return 0;
}

int nmea_parse_gga(const char *sentence, nmea_fix_t *fix)
{
    char body[NMEA_MAX_BODY];
    char field[32];
    char lat[16];
    char lat_hemi[4];
    char lon[16];
    char lon_hemi[4];
    const char *cursor;
    nmea_fix_t parsed;
    int index = 0;
    int quality = 0;
    int satellites = 0;
    double latitude = 0.0;
    double longitude = 0.0;

    if (sentence == NULL || fix == NULL || !nmea_checksum_valid(sentence)) {
        return -1;
    }
    if (copy_body(sentence, body, sizeof(body)) != 0) {
        return -1;
    }

    memset(&parsed, 0, sizeof(parsed));
    memset(lat, 0, sizeof(lat));
    memset(lat_hemi, 0, sizeof(lat_hemi));
    memset(lon, 0, sizeof(lon));
    memset(lon_hemi, 0, sizeof(lon_hemi));
    cursor = body;

    while (next_field(&cursor, field, sizeof(field)) == 0) {
        switch (index) {
        case 0:
            if (strstr(field, "GGA") == NULL) {
                return -1;
            }
            break;
        case 1:
            /* Time is optional for position fixes; not stored here. */
            break;
        case 2:
            copy_text(lat, sizeof(lat), field);
            break;
        case 3:
            copy_text(lat_hemi, sizeof(lat_hemi), field);
            break;
        case 4:
            copy_text(lon, sizeof(lon), field);
            break;
        case 5:
            copy_text(lon_hemi, sizeof(lon_hemi), field);
            break;
        case 6:
            quality = atoi(field);
            break;
        case 7:
            satellites = atoi(field);
            break;
        case 8:
            parsed.hdop = (float)atof(field);
            break;
        case 9:
            parsed.altitude_msl_m = (float)atof(field);
            break;
        case 11:
            parsed.geoid_separation_m = (float)atof(field);
            break;
        default:
            break;
        }
        index++;
        if (*cursor == '\0') {
            break;
        }
    }

    if (index < 10) {
        return -1;
    }
    if (quality > 0) {
        if (parse_degrees(lat, lat_hemi, &latitude) != 0
            || parse_degrees(lon, lon_hemi, &longitude) != 0) {
            return -1;
        }
        if (latitude < -90.0 || latitude > 90.0 || longitude < -180.0
            || longitude > 180.0) {
            return -1;
        }
    }

    parsed.latitude_deg = latitude;
    parsed.longitude_deg = longitude;
    parsed.fix_quality = (uint8_t)(quality < 0 ? 0 : quality);
    parsed.satellites = (uint8_t)(satellites < 0 ? 0 : satellites);
    parsed.valid = quality > 0;
    *fix = parsed;
    return 0;
}

int nmea_parse_rmc(const char *sentence, nmea_rmc_t *rmc)
{
    char body[NMEA_MAX_BODY];
    char field[32];
    char lat[16];
    char lat_hemi[4];
    char lon[16];
    char lon_hemi[4];
    const char *cursor;
    nmea_rmc_t parsed;
    int index = 0;
    bool status_ok = false;

    if (sentence == NULL || rmc == NULL || !nmea_checksum_valid(sentence)) {
        return -1;
    }
    if (copy_body(sentence, body, sizeof(body)) != 0) {
        return -1;
    }

    memset(&parsed, 0, sizeof(parsed));
    memset(lat, 0, sizeof(lat));
    memset(lat_hemi, 0, sizeof(lat_hemi));
    memset(lon, 0, sizeof(lon));
    memset(lon_hemi, 0, sizeof(lon_hemi));
    cursor = body;

    while (next_field(&cursor, field, sizeof(field)) == 0) {
        switch (index) {
        case 0:
            if (strstr(field, "RMC") == NULL) {
                return -1;
            }
            break;
        case 1:
            if (parse_utc(field, &parsed.utc) != 0 && field[0] != '\0') {
                return -1;
            }
            break;
        case 2:
            status_ok = field[0] == 'A';
            break;
        case 3:
            copy_text(lat, sizeof(lat), field);
            break;
        case 4:
            copy_text(lat_hemi, sizeof(lat_hemi), field);
            break;
        case 5:
            copy_text(lon, sizeof(lon), field);
            break;
        case 6:
            copy_text(lon_hemi, sizeof(lon_hemi), field);
            break;
        case 7:
            parsed.speed_knots = (float)atof(field);
            break;
        case 8:
            parsed.course_deg = (float)atof(field);
            break;
        case 9:
            if (parse_date(field, &parsed.utc) != 0) {
                return -1;
            }
            break;
        default:
            break;
        }
        index++;
        if (*cursor == '\0') {
            break;
        }
    }

    if (index < 10) {
        return -1;
    }
    if (status_ok) {
        if (parse_degrees(lat, lat_hemi, &parsed.latitude_deg) != 0
            || parse_degrees(lon, lon_hemi, &parsed.longitude_deg) != 0) {
            return -1;
        }
        parsed.utc.valid = true;
    }
    parsed.valid = status_ok;
    *rmc = parsed;
    return 0;
}

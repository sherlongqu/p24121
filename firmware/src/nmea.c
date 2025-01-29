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

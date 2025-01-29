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

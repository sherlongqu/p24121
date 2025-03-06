#include "test_util.h"

#include "dji_link.h"

#include <string.h>

static void pack_i16(uint8_t *out, int value)
{
    int16_t v = (int16_t)value;
    out[0] = (uint8_t)((uint16_t)v & 0xFFu);
    out[1] = (uint8_t)(((uint16_t)v >> 8) & 0xFFu);
}

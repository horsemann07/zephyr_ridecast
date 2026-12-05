/* RideCast LOC1 line validation shared by ESP and STM32 applications. */
#ifndef RC_DEMO_LOCATION_H
#define RC_DEMO_LOCATION_H

#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define RC_DEMO_LINE_MAX 96U
#define RC_LOC1_MAX_AGE_MS 3000U

/*
 * LOC1,<lat_e7>,<lon_e7>,<speed_cm_s>,<heading_cdeg>,<accuracy_cm>,<age_ms>
 * Ranges match the Android/Python RideCast sender.
 */
static inline bool rc_demo_location_valid(const uint8_t *data, uint16_t length)
{
    static const long long low[6] = {
        -900000000LL, -1800000000LL, 0LL, 0LL, 0LL, 0LL
    };
    static const long long high[6] = {
        900000000LL, 1800000000LL, 10000LL, 35999LL, 100000LL, RC_LOC1_MAX_AGE_MS
    };

    char line[RC_DEMO_LINE_MAX + 1U];
    const char *cursor;

    if(data == NULL || length < 6U || length > RC_DEMO_LINE_MAX)
    {
        return false;
    }

    if(memchr(data, '\0', length) != NULL)
    {
        return false;
    }

    memcpy(line, data, length);
    line[length] = '\0';

    if(strncmp(line, "LOC1,", 5U) != 0)
    {
        return false;
    }

    cursor = line + 5U;

    for(size_t i = 0U; i < 6U; ++i)
    {
        char *end = NULL;
        long long value;

        /* strtoll accepts leading whitespace, including CR/LF. LOC1 does not. */
        const char *digits = cursor;
        if(*digits == '+' || *digits == '-') ++digits;
        if(*digits < '0' || *digits > '9')
        {
            return false;
        }

        errno = 0;
        value = strtoll(cursor, &end, 10);

        if(errno == ERANGE || end == cursor || value < low[i] || value > high[i])
        {
            return false;
        }

        if(i < 5U)
        {
            if(*end != ',')
            {
                return false;
            }
            cursor = end + 1;
        }
        else if(*end != '\0')
        {
            return false;
        }
    }

    return true;
}

#endif /* RC_DEMO_LOCATION_H */

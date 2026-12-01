/* Portable validation and actual shared RC framing tests. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "rc_demo_location.h"
#include "rc_protocol.h"

static bool valid(const char *line)
{
    return rc_demo_location_valid((const uint8_t *)line, strlen(line));
}

int main(void)
{
    const char *sample = "LOC1,129716000,775946000,0,0,500,0";
    assert(valid(sample));
    assert(valid("LOC1,-900000000,-1800000000,10000,35999,100000,3000"));
    assert(valid("LOC1,900000000,1800000000,0,0,0,0"));
    assert(!valid("LOC1,900000001,0,0,0,0,0"));
    assert(!valid("LOC1,0,-1800000001,0,0,0,0"));
    assert(!valid("LOC1,0,0,-1,0,0,0"));
    assert(!valid("LOC1,0,0,10001,0,0,0"));
    assert(!valid("LOC1,0,0,0,36000,0,0"));
    assert(!valid("LOC1,0,0,0,0,100001,0"));
    assert(!valid("LOC1,0,0,0,0,0,3001"));
    assert(!valid("LOC1,999999999999999999999,0,0,0,0,0"));
    assert(!valid("LOC1,,0,0,0,0,0"));
    assert(!valid("LOC1,-,0,0,0,0,0"));
    assert(!valid("LOC1,0,0,0,0,0"));
    assert(!valid("LOC1,0,0,0,0,0,0,7"));
    assert(!valid("LOC1,0,0,0,0,0,0\n"));
    assert(!valid("LOC2,0,0,0,0,0,0"));
    assert(!rc_demo_location_valid(NULL, 0));
    const uint8_t embedded_nul[] = "LOC1,0,0,0,0,0,0\0junk";
    assert(!rc_demo_location_valid(embedded_nul, sizeof(embedded_nul) - 1));
    uint8_t large[97];
    memset(large, '0', sizeof(large));
    assert(!rc_demo_location_valid(large, sizeof(large)));

    uint8_t bytes[128];
    rc_frame_t decoded;
    uint16_t length = rc_encode_data(bytes, sizeof(bytes), RC_TRANSPORT_WIFI,
        0x1234, (const uint8_t *)sample, (uint16_t)strlen(sample));
    assert(length == strlen(sample) + RC_FRAME_MIN_LEN);
    assert(rc_frame_decode(bytes, length, &decoded) == RC_OK);
    assert(decoded.type == eRcTypeData && decoded.messageId == eRcMsgSendData);
    assert(decoded.transport == RC_TRANSPORT_WIFI && decoded.sequence == 0x1234);
    assert(memcmp(decoded.payload, sample, decoded.payloadLen) == 0);
    bytes[8] ^= 1;
    assert(rc_frame_decode(bytes, length, &decoded) != RC_OK);
    assert(rc_frame_decode(bytes, length - 1, &decoded) != RC_OK);
    assert(rc_crc16((const uint8_t *)"123456789", 9) == 0x29B1);
    puts("Location bounds, malformed input, CRC and shared frame tests passed.");
    return 0;
}

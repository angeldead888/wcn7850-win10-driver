#include "bss.h"
#include <string.h>

WcnResult WcnDecodeBss(WcnSpan frame, WcnBss *out)
{
    WcnBss result = {0};
    const uint8_t *p = frame.bytes;
    size_t i;
    if (!out)
        return WcnInvalid;
    *out = result;
    if (!p || frame.size < 36 || (p[0] != 0x80 && p[0] != 0x50))
        return WcnInvalid;
    /* Standard management header, no DS flags, More Fragments,
       protected body, or optional HT Control. */
    if ((p[1] & 0xc7u) || (p[22] & 15u))
        return WcnInvalid;
    memcpy(result.bssid, p + 16, sizeof(result.bssid));
    for (i = 0; i < 8; ++i)
        result.timestamp |= (uint64_t)p[24 + i] << (8 * i);
    result.beacon_interval = (uint16_t)(p[32] | (p[33] << 8));
    result.capability = (uint16_t)(p[34] | (p[35] << 8));
    result.information_elements.bytes = p + 36;
    result.information_elements.size = frame.size - 36;
    i = 36;
    while (i < frame.size) {
        uint8_t tag, len;
        if (frame.size - i < 2)
            return WcnInvalid;
        tag = p[i++];
        len = p[i++];
        if (frame.size - i < len)
            return WcnInvalid;
        if (tag == 0) {
            if (len > 32 || result.ssid.bytes)
                return WcnInvalid;
            result.ssid.bytes = p + i;
            result.ssid.size = len;
        }
        i += len;
    }
    if (!result.ssid.bytes)
        return WcnMissing;
    *out = result;
    return WcnOk;
}

#include "ndis_m5c.h"
#include <string.h>

unsigned WcnSsidFromUtf16(const uint16_t *text, size_t count, uint8_t out[WcnSsidMax])
{
    unsigned n = 0;
    memset(out, 0, WcnSsidMax);
    for (size_t i = 0; i < count; ++i) {
        uint32_t c = text[i];
        uint8_t b[4];
        unsigned k;
        if (!c) return 0;
        if (c >= 0xD800 && c <= 0xDFFF) {
            if (c > 0xDBFF || i + 1 == count || text[i + 1] < 0xDC00 || text[i + 1] > 0xDFFF) return 0;
            c = 0x10000 + ((c - 0xD800) << 10) + (text[++i] - 0xDC00u);
        }
        if (c < 0x80) {
            k = 1;
            b[0] = (uint8_t)c;
        } else if (c < 0x800) {
            k = 2;
            b[0] = (uint8_t)(0xC0 | c >> 6);
        } else if (c < 0x10000) {
            k = 3;
            b[0] = (uint8_t)(0xE0 | c >> 12);
        } else {
            k = 4;
            b[0] = (uint8_t)(0xF0 | c >> 18);
        }
        for (unsigned j = 1; j < k; ++j) b[j] = (uint8_t)(0x80 | (c >> (6 * (k - 1 - j)) & 0x3F));
        if (n + k > WcnSsidMax) return 0;
        memcpy(out + n, b, k);
        n += k;
    }
    return n;
}

int WcnEthFilter(const uint8_t dst[6], const uint8_t mac[6], uint32_t filter, const uint8_t *list, unsigned count)
{
    static const uint8_t broadcast[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
    if (!memcmp(dst, broadcast, 6)) return filter & WcnFilterBroadcast ? WcnEthBroadcast : WcnEthDrop;
    if (!(dst[0] & 1)) return (filter & WcnFilterDirected) && !memcmp(dst, mac, 6) ? WcnEthUnicast : WcnEthDrop;
    if (filter & WcnFilterAllMulticast) return WcnEthMulticast;
    if (filter & WcnFilterMulticast)
        for (unsigned i = 0; i < count; ++i)
            if (!memcmp(dst, list + (size_t)i * 6, 6)) return WcnEthMulticast;
    return WcnEthDrop;
}

#include "wmi_m6.h"
#include "wmi_m5b.h"
#include <string.h>

static void Put32(uint8_t *p, uint32_t value)
{
    for (unsigned i = 0; i < 4; ++i) p[i] = (uint8_t)(value >> (i * 8));
}

static uint32_t Get32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

size_t WcnInstallKeyBody(uint32_t vdev, const uint8_t peer[6], uint32_t idx, uint32_t flags, const uint8_t *rsc,
                         const uint8_t key[WcnCcmpKeyBytes], uint8_t *out, size_t capacity)
{
    uint8_t *c = out + 4;
    if (!peer || !key || !out || capacity < WcnInstallKeyBodyBytes || idx > 3 ||
        (flags == WcnWmiKeyPairwise ? idx != 0 : flags != WcnWmiKeyGroup || idx == 0)) return 0;
    memset(out, 0, WcnInstallKeyBodyBytes);
    Put32(out, WcnWmiCmdInstallKey);
    Put32(c, (uint32_t)WcnWmiTagInstallKey << 16 | (WcnInstallKeyCmdBytes - 4));
    Put32(c + 4, vdev);
    memcpy(c + 8, peer, 6);
    Put32(c + 16, idx);
    Put32(c + 20, flags);
    Put32(c + 24, WcnWmiCipherCcm);
    if (rsc) memcpy(c + 28, rsc, 8);
    Put32(c + 84, WcnCcmpKeyBytes);
    Put32(c + WcnInstallKeyCmdBytes, (uint32_t)WcnWmiTagArrayByte << 16 | WcnCcmpKeyBytes);
    memcpy(c + WcnInstallKeyCmdBytes + 4, key, WcnCcmpKeyBytes);
    return WcnInstallKeyBodyBytes;
}

int WcnInstallKeyCompl(const uint8_t *body, size_t bytes, WcnInstallKeyDone *d)
{
    memset(d, 0, sizeof(*d));
    if (!body) return 0;
    for (size_t off = 4; off + 4 <= bytes;) {
        uint32_t h = Get32(body + off);
        size_t len = h & 0xFFFF;
        const uint8_t *v = body + off + 4;
        if (bytes - off - 4 < len) return 0;
        if (h >> 16 == WcnWmiTagInstallKeyCompl) {
            if (len < WcnInstallKeyComplBytes) return 0;
            d->vdev = Get32(v);
            memcpy(d->mac, v + 4, 6);
            d->idx = Get32(v + 12);
            d->flags = Get32(v + 16);
            d->status = Get32(v + 20);
            return 1;
        }
        off += 4 + len;
    }
    return 0;
}

void WcnKeyWaitArm(WcnKeyWait *w, uint32_t vdev, const uint8_t peer[6], uint32_t idx, uint32_t flags)
{
    memset(&w->want, 0, sizeof(w->want));
    w->want.vdev = vdev;
    memcpy(w->want.mac, peer, 6);
    w->want.idx = idx;
    w->want.flags = flags;
    w->armed = 1;
}

int WcnKeyWaitTake(WcnKeyWait *w, const WcnInstallKeyDone *got)
{
    if (!w->armed || got->vdev != w->want.vdev || memcmp(got->mac, w->want.mac, 6) || got->idx != w->want.idx ||
        got->flags != w->want.flags) {
        ++w->foreign;
        return 0;
    }
    w->armed = 0;
    return 1;
}

size_t WcnKeyedLoggedBytes(const uint8_t *event, size_t bytes)
{
    if (bytes >= 4 && (Get32(event) & 0xFFFFFF) == WcnWmiEvInstallKeyCompl) return bytes;
    return bytes < WcnKeyedRawBytes ? bytes : WcnKeyedRawBytes;
}

size_t WcnRawLoggedBytes(int keyed, int wmi, const uint8_t *body, size_t bytes, size_t cap)
{
    size_t n = bytes > cap ? cap : bytes;
    if (!keyed) return n;
    if (wmi) return WcnKeyedLoggedBytes(body, n);
    return n < WcnKeyedRawBytes ? n : WcnKeyedRawBytes;
}

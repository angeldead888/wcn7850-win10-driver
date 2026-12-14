#include "rx_pn.h"
#include <string.h>

static uint32_t Get32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static uint64_t Get48(const uint8_t *p) { return (uint64_t)(Get32(p + 4) & 0xFFFF) << 32 | Get32(p); }

void WcnPnReset(WcnPn *p)
{
    memset(p, 0, sizeof(*p));
    memset(p->last_ring, 0xFF, sizeof(p->last_ring));
}

void WcnPnKey(WcnPn *p, unsigned index, const uint8_t *rsc)
{
    if (index >= WcnPnKeys) return;
    /* Key RSC is little endian in the EAPOL frame, as the number in the descriptor */
    for (unsigned t = 0; t < WcnPnSlots; ++t) p->last[index][t] = rsc ? Get48(rsc) : 0;
    memset(p->last_ring[index], 0xFF, sizeof(p->last_ring[index]));
    memset(p->off[index], 0, sizeof(p->off[index]));
    p->live[index] = 1;
}

/* First or only MSDU of an MPDU: mpdu_start is valid in its descriptor. */
static int First(WcnPn *p, unsigned ring, const uint8_t *b, const WcnRxFrame *f, WcnPnSeen *s)
{
    uint32_t key = Get32(b + WcnRxInfo5Mpdu) & 0xFF, info4 = Get32(b + WcnRxInfo4);
    int group = b[WcnRxAddr1] & 1, bad = 0;
    unsigned slot = (Get32(b + WcnRxInfo6Mpdu) & WcnRxNonQos) ? WcnPnNonQos : (unsigned)(f->tid & 0xF);
    uint64_t v = Get48(b + WcnRxPn);
    memcpy(s->raw, b + WcnRxPn, WcnPnBytes);
    s->key = (uint8_t)key;
    s->slot = (uint8_t)slot;
    s->retry = (uint8_t)((info4 & WcnRxMpduRetry) != 0);
    s->last_ring = 0xFF;
    /* a unicast frame under the group key is refused, too; the key id must name one of ours to close a slot */
    if (key >= WcnPnKeys || (key != WcnPnPairwise) != group) return WcnPnFormat;
    if (!(info4 & WcnRxEncryptInfoValid) || ((Get32(b + WcnRxInfo2) >> 2) & 0xF) != WcnRxEncCcmp128 || !v) bad = 1;
    for (unsigned i = WcnPnBytes; i < 16; ++i)
        if (b[WcnRxPn + i]) bad = 1;
    if (!p->live[key]) return WcnPnNoKey;
    if (bad) {
        p->off[key][slot] = 1;
        return WcnPnFormat;
    }
    if (p->off[key][slot]) return WcnPnOff;
    s->before = p->last[key][slot];
    s->last_ring = p->last_ring[key][slot];
    if (v <= p->last[key][slot]) return group || slot == WcnPnNonQos ? WcnPnReplay : WcnPnCandidate;
    p->last[key][slot] = v;
    p->last_ring[key][slot] = (uint8_t)ring;
    return WcnPnOk;
}

int WcnPnCheck(WcnPn *p, unsigned ring, const uint8_t *desc, size_t bytes, const WcnRxFrame *f, WcnPnSeen *seen)
{
    WcnPnSeen none;
    int kind, group;
    if (!seen) seen = &none;
    memset(seen, 0, sizeof(*seen));
    group = f->dst[0] & 1;
    if (ring >= WcnPnRings || bytes < WcnRxDescBytes || f->decrypt != WcnRxDecryptOk) {
        ++p->count[group][WcnPnFormat];
        return WcnPnFormat;
    }
    if (f->first) {
        /* the Protected bit is not looked at: the card decrypted it, the descriptor has the number */
        kind = First(p, ring, desc, f, seen);
    } else {
        /* the other MSDUs of an A-MSDU follow on the same ring and share its number */
        kind = p->open[ring] ? p->verdict[ring] : WcnPnFormat;
    }
    p->verdict[ring] = (uint8_t)kind;
    p->open[ring] = (uint8_t)!f->last;
    ++p->count[group][kind];
    return kind;
}

int WcnPnPass(int kind) { return kind == WcnPnOk || kind == WcnPnCandidate; }

uint64_t WcnPnLast(const WcnPn *p, unsigned index)
{
    uint64_t v = 0;
    if (index >= WcnPnKeys || !p->live[index]) return 0;
    for (unsigned t = 0; t < WcnPnSlots; ++t)
        if (p->last[index][t] > v) v = p->last[index][t];
    return v;
}

const char *WcnPnName(int kind)
{
    static const char *const names[WcnPnKinds] = {"Ok", "Replay", "NoKey", "Format", "Off", "Candidate"};
    return kind >= 0 && kind < WcnPnKinds ? names[kind] : "?";
}

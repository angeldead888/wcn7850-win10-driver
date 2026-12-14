#include "rsn.h"
#include <string.h>

static const uint8_t Oui[3] = {0x00, 0x0F, 0xAC};

static uint16_t Le16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }
static uint16_t Be16(const uint8_t *p) { return (uint16_t)(p[0] << 8 | p[1]); }

static int IsSuite(const uint8_t *p, uint8_t type) { return !memcmp(p, Oui, 3) && p[3] == type; }

/* ieee80211_parse_rsn_body (input.c:1495): all fields after the version are optional; a missing AKM means 802.1X,
   which is not for us, so everything up to the AKM list has to be there. */
int WcnRsnCheck(const uint8_t *ie, size_t bytes)
{
    const uint8_t *p, *end;
    unsigned n;
    int ccmp = 0, psk = 0;
    if (!ie || !bytes) return WcnRsnNone;
    if (bytes < 4 || bytes > WcnRsnIeMax || ie[0] != 48 || (size_t)ie[1] + 2 != bytes) return WcnRsnMalformed;
    p = ie + 2;
    end = ie + bytes;
    if (Le16(p) != 1) return WcnRsnMalformed;
    p += 2;
    if (end - p < 4) return WcnRsnNoPsk;
    if (!IsSuite(p, 4)) return WcnRsnNoCcmp;
    p += 4;
    if (end - p < 2) return WcnRsnNoPsk;
    n = Le16(p);
    p += 2;
    if (n > (unsigned)(end - p) / 4) return WcnRsnMalformed;
    for (; n; --n, p += 4) ccmp |= IsSuite(p, 4);
    if (!ccmp) return WcnRsnNoCcmp;
    if (end - p < 2) return WcnRsnNoPsk;
    n = Le16(p);
    p += 2;
    if (n > (unsigned)(end - p) / 4) return WcnRsnMalformed;
    for (; n; --n, p += 4) psk |= IsSuite(p, 2);
    if (!psk) return WcnRsnNoPsk;
    if (end - p >= 2 && (Le16(p) & 0x40)) return WcnRsnPmfRequired;   /* MFPR */
    return WcnRsnOk;
}

void WcnRsnBuild(uint8_t ie[WcnRsnIeBytes])
{
    static const uint8_t own[WcnRsnIeBytes] = {
        48, 20, 1, 0, 0x00, 0x0F, 0xAC, 4, 1, 0, 0x00, 0x0F, 0xAC, 4, 1, 0, 0x00, 0x0F, 0xAC, 2, 0, 0};
    memcpy(ie, own, sizeof(own));
}

const char *WcnRsnName(int result)
{
    static const char *const names[WcnRsnResults] = {
        "Ok", "NoRsn", "Malformed", "NoAkmPsk", "NoCcmp", "PmfRequired"};
    return result >= 0 && result < WcnRsnResults ? names[result] : "?";
}

int WcnEapolDecode(const uint8_t *eapol, size_t bytes, WcnEapolInfo *e)
{
    unsigned info;
    memset(e, 0, sizeof(*e));
    if (bytes < 4) return 0;
    e->version = eapol[0];
    e->type = eapol[1];
    e->body_bytes = Be16(eapol + 2);
    if (e->type != 3 || bytes < WcnKeyHeader || e->body_bytes < WcnKeyHeader - 4 ||
        4u + e->body_bytes > bytes) return 0;
    e->desc = eapol[WcnKeyDesc];
    e->info = (uint16_t)(info = Be16(eapol + WcnKeyInfo));
    e->key_bytes = Be16(eapol + WcnKeyLen);
    e->data_bytes = Be16(eapol + WcnKeyDataLen);
    for (unsigned i = 0; i < 8; ++i) e->replay = e->replay << 8 | eapol[WcnKeyReplay + i];
    if (info & (WcnInfoError | WcnInfoRequest)) return 1;
    if (info & WcnInfoPairwise) {
        if (info & WcnInfoAck) e->message = info & WcnInfoMic ? 3 : 1;
        else if (info & WcnInfoMic) e->message = info & WcnInfoSecure ? 4 : 2;
    } else if (info & WcnInfoMic) {
        e->message = info & WcnInfoAck ? 11 : 12;
    }
    return 1;
}

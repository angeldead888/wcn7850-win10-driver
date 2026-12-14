#ifndef WCN_RSN_H
#define WCN_RSN_H
#include <stddef.h>
#include <stdint.h>

/* M6: the RSN element (WPA2-PSK, CCMP) and what an EAPOL-Key frame says about itself. No keys here. */
enum {
    WcnRsnIeBytes = 22, WcnRsnIeMax = 2 + 255,
    WcnEthEapol = 0x888E,
    /* EAPOL-Key frame, offsets from the EAPOL header */
    WcnKeyDesc = 4, WcnKeyInfo = 5, WcnKeyLen = 7, WcnKeyReplay = 9, WcnKeyNonce = 17, WcnKeyIv = 49,
    WcnKeyRsc = 65, WcnKeyMic = 81, WcnKeyDataLen = 97, WcnKeyHeader = 99,
    /* Key Information */
    WcnInfoVersion = 0x7, WcnInfoPairwise = 0x8, WcnInfoInstall = 0x40, WcnInfoAck = 0x80, WcnInfoMic = 0x100,
    WcnInfoSecure = 0x200, WcnInfoError = 0x400, WcnInfoRequest = 0x800, WcnInfoEncrypted = 0x1000
};

/* RSN element of the AP */
enum {
    WcnRsnOk, WcnRsnNone /* no element: open, WEP or WPA1 */, WcnRsnMalformed,
    WcnRsnNoPsk /* AKM 2 is not offered */, WcnRsnNoCcmp /* pairwise or group */, WcnRsnPmfRequired,
    WcnRsnResults
};
int WcnRsnCheck(const uint8_t *ie, size_t bytes);
const char *WcnRsnName(int result);
/* Our element: version 1, CCMP, CCMP, AKM 2, capabilities 0 (MFPC = 0). */
void WcnRsnBuild(uint8_t ie[WcnRsnIeBytes]);

/* Everything that may be logged of an EAPOL frame: no nonce, MIC or key data (a PMKID is one, too). */
typedef struct {
    uint8_t version, type, desc;
    uint16_t body_bytes, info, key_bytes, data_bytes;
    uint64_t replay;
    int message;                         /* 1..4 of the 4-way, 11 and 12 of the group handshake, 0 = another frame */
} WcnEapolInfo;
/* eapol: from the EAPOL header on. 1 = an EAPOL-Key frame, 0 = not one or cut short (only the header fields, if any). */
int WcnEapolDecode(const uint8_t *eapol, size_t bytes, WcnEapolInfo *e);
#endif

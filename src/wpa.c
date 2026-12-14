#include "wpa.h"
#include <string.h>

enum {
    Version2 = 2,                        /* HMAC-SHA1-128, AES key wrap */
    KdeGtk = 1
};
static const uint8_t Oui[3] = {0x00, 0x0F, 0xAC};

static uint16_t Be16(const uint8_t *p) { return (uint16_t)(p[0] << 8 | p[1]); }
static void PutBe16(uint8_t *p, unsigned v) { p[0] = (uint8_t)(v >> 8); p[1] = (uint8_t)v; }

void WcnWipe(void *p, size_t bytes)
{
    volatile uint8_t *b = p;
    while (bytes--) *b++ = 0;
}

/* RFC 2202 case 1, FIPS-197 C.1 */
int WcnCryptoTest(void)
{
    static const uint8_t sha[20] = {0xb6, 0x17, 0x31, 0x86, 0x55, 0x05, 0x72, 0x64, 0xe2, 0x8b,
                                    0xc0, 0xb6, 0xfb, 0x37, 0x8c, 0x8e, 0xf1, 0x46, 0xbe, 0x00};
    static const uint8_t aes[16] = {0x69, 0xc4, 0xe0, 0xd8, 0x6a, 0x7b, 0x04, 0x30,
                                    0xd8, 0xcd, 0xb7, 0x80, 0x70, 0xb4, 0xc5, 0x5a};
    uint8_t key[20], plain[16], out[20];
    memset(key, 0x0b, sizeof(key));
    if (!WcnHmacSha1(key, sizeof(key), (const uint8_t *)"Hi There", 8, out) || memcmp(out, sha, 20)) return 0;
    for (unsigned i = 0; i < 16; ++i) {
        key[i] = (uint8_t)i;
        plain[i] = (uint8_t)(i * 0x11);
    }
    if (!WcnAesBlock(key, 1, plain, out) || memcmp(out, aes, 16)) return 0;
    if (!WcnAesBlock(key, 0, aes, out) || memcmp(out, plain, 16)) return 0;
    return WcnRandom(out, 16) && memcmp(out, plain, 16);
}

/* Time does not depend on the contents. */
static int Same(const uint8_t *a, const uint8_t *b, size_t bytes)
{
    uint8_t d = 0;
    while (bytes--) d |= (uint8_t)(*a++ ^ *b++);
    return !d;
}

int WcnWpaPrf(const uint8_t *key, size_t key_bytes, const char *label, const uint8_t *context, size_t context_bytes,
              uint8_t *out, size_t bytes)
{
    uint8_t data[64 + 160 + 1], digest[20];
    size_t n = strlen(label) + 1;        /* with its zero */
    int ok = n <= 64 && context_bytes <= 160 && bytes <= 64;
    if (ok) {
        memcpy(data, label, n);
        memcpy(data + n, context, context_bytes);
        n += context_bytes;
        data[n] = 0;
        while (bytes && (ok = WcnHmacSha1(key, key_bytes, data, n + 1, digest)) != 0) {
            size_t part = bytes < sizeof(digest) ? bytes : sizeof(digest);
            memcpy(out, digest, part);
            out += part;
            bytes -= part;
            ++data[n];
        }
    }
    WcnWipe(digest, sizeof(digest));
    return ok;
}

int WcnWpaPtk(const uint8_t pmk[WcnPmkBytes], const uint8_t aa[6], const uint8_t spa[6],
              const uint8_t anonce[WcnNonceBytes], const uint8_t snonce[WcnNonceBytes], uint8_t ptk[WcnPtkBytes])
{
    uint8_t c[2 * 6 + 2 * WcnNonceBytes];
    int aa_first = memcmp(aa, spa, 6) < 0, an_first = memcmp(anonce, snonce, WcnNonceBytes) < 0;
    memcpy(c, aa_first ? aa : spa, 6);
    memcpy(c + 6, aa_first ? spa : aa, 6);
    memcpy(c + 12, an_first ? anonce : snonce, WcnNonceBytes);
    memcpy(c + 44, an_first ? snonce : anonce, WcnNonceBytes);
    return WcnWpaPrf(pmk, WcnPmkBytes, "Pairwise key expansion", c, sizeof(c), ptk, WcnPtkBytes);
}

int WcnAesUnwrap(const uint8_t kek[16], const uint8_t *in, size_t bytes, uint8_t *out)
{
    uint8_t a[8], b[16];
    size_t n = bytes / 8;
    int ok = 1;
    if (bytes % 8 || bytes < 24 || bytes > WcnEapolMax) return 0;
    --n;
    memcpy(a, in, 8);
    memmove(out, in + 8, n * 8);
    for (unsigned j = 6; ok && j-- > 0;) {
        for (size_t i = n; ok && i >= 1; --i) {
            size_t t = n * j + i;
            memcpy(b, a, 8);
            b[7] ^= (uint8_t)t;
            b[6] ^= (uint8_t)(t >> 8);
            memcpy(b + 8, out + (i - 1) * 8, 8);
            ok = WcnAesBlock(kek, 0, b, b);
            memcpy(a, b, 8);
            memcpy(out + (i - 1) * 8, b + 8, 8);
        }
    }
    for (unsigned i = 0; i < 8; ++i) ok &= a[i] == 0xA6;
    WcnWipe(b, sizeof(b));
    if (!ok) WcnWipe(out, n * 8);
    return ok;
}

const char *WcnWpaReasonName(int reason)
{
    static const char *const names[] = {
        "None", "NotForUs", "Short", "NotKey", "BadInfo", "OutOfOrder", "Replayed", "NonceDiffers", "BadMic",
        "BadWrap", "PlainM1", "RsnDiffers", "NoGtk", "BadGtk", "BadKeyLen", "Crypto"};
    return reason >= 0 && reason < (int)(sizeof(names) / sizeof(names[0])) ? names[reason] : "?";
}

int WcnWpaStart(WcnWpa *w, const uint8_t pmk[WcnPmkBytes], const uint8_t bssid[6], const uint8_t mac[6],
                const uint8_t *ap_rsn, size_t ap_rsn_bytes)
{
    WcnWpaClear(w);
    if (WcnRsnCheck(ap_rsn, ap_rsn_bytes) != WcnRsnOk) return 0;
    memcpy(w->pmk, pmk, WcnPmkBytes);
    memcpy(w->aa, bssid, 6);
    memcpy(w->spa, mac, 6);
    memcpy(w->ap_rsn, ap_rsn, ap_rsn_bytes);
    w->ap_rsn_bytes = (unsigned)ap_rsn_bytes;
    WcnRsnBuild(w->own_rsn);
    w->ready = 1;
    return 1;
}

void WcnWpaClear(WcnWpa *w) { WcnWipe(w, sizeof(*w)); }

void WcnWpaInstalled(WcnWpa *w, int ptk, int gtk)
{
    if (ptk && w->have_m3) {
        memcpy(w->inst_ptk, w->ptk, WcnPtkBytes);
        w->installed = 1;
    }
    if (gtk && w->gtk_pending) {
        memcpy(w->inst_gtk[w->gtk_index], w->gtk, WcnKeyBytes);
        w->inst_gtk_ok[w->gtk_index] = 1;
        w->gtk_pending = 0;
        WcnWipe(w->gtk, sizeof(w->gtk));
    }
}

/* HMAC-SHA1-128 of the EAPOL frame; the MIC field in it must be zero. */
static int Mic(const uint8_t *kck, const uint8_t *frame, size_t bytes, uint8_t mic[WcnMicBytes])
{
    uint8_t digest[20];
    int ok = WcnHmacSha1(kck, 16, frame, bytes, digest);
    memcpy(mic, digest, WcnMicBytes);
    return ok;
}

static int MicOk(WcnWpa *w, const uint8_t *kck, size_t bytes)
{
    uint8_t mic[WcnMicBytes], got[WcnMicBytes];
    memcpy(got, w->work + WcnKeyMic, WcnMicBytes);
    memset(w->work + WcnKeyMic, 0, WcnMicBytes);
    return Mic(kck, w->work, bytes, mic) && Same(mic, got, WcnMicBytes);
}

/* Ethernet II frame to the AP. kck signs it. Returns its length, 0 = crypto failure. */
static size_t Reply(const WcnWpa *w, const uint8_t *kck, unsigned info, const uint8_t *nonce,
                    const uint8_t *data, unsigned data_bytes, uint8_t reply[WcnWpaReplyMax])
{
    uint8_t *k = reply + 14;
    size_t bytes = WcnKeyHeader + data_bytes;
    memset(reply, 0, WcnWpaReplyMax);
    memcpy(reply, w->aa, 6);
    memcpy(reply + 6, w->spa, 6);
    PutBe16(reply + 12, WcnEthEapol);
    k[0] = 1;                            /* EAPOL version, as net80211 */
    k[1] = 3;                            /* EAPOL-Key */
    PutBe16(k + 2, (unsigned)bytes - 4);
    k[WcnKeyDesc] = 2;
    PutBe16(k + WcnKeyInfo, info | Version2);
    memcpy(k + WcnKeyReplay, w->work + WcnKeyReplay, 8);
    if (nonce) memcpy(k + WcnKeyNonce, nonce, WcnNonceBytes);
    PutBe16(k + WcnKeyDataLen, data_bytes);
    if (data_bytes) memcpy(k + WcnKeyHeader, data, data_bytes);
    return Mic(kck, k, bytes, k + WcnKeyMic) ? 14 + bytes : 0;
}

/* Key data of M3 or group M1, already in the clear: the first RSN element and the GTK. */
static void KeyData(const uint8_t *p, size_t bytes, const uint8_t **rsn, const uint8_t **gtk)
{
    const uint8_t *end = p + bytes;
    *rsn = *gtk = NULL;
    while (end - p >= 2 && end - p >= 2 + p[1]) {
        if (p[0] == 48 && !*rsn) *rsn = p;
        if (p[0] == 0xDD && p[1] >= 4 && !memcmp(p + 2, Oui, 3) && p[5] == KdeGtk && !*gtk) *gtk = p;
        p += 2 + p[1];
    }
}

/* KDE: DD, length 6 + 16, OUI, type 1, key id in bits 1:0, reserved, key. Returns a failure reason or 0. */
static int TakeGtk(WcnWpa *w, const uint8_t *gtk, WcnWpaResult *r)
{
    unsigned index;
    int known = 0;
    if (!gtk) return WcnWpaNoGtk;
    index = gtk[1] >= 6 ? gtk[6] & 3 : 0;
    r->gtk_index = index;
    r->gtk_bytes = gtk[1] >= 6 ? gtk[1] - 6u : 0;
    memcpy(r->gtk_rsc, w->work + WcnKeyRsc, 8);
    if (gtk[1] != 6 + WcnKeyBytes || !index) return WcnWpaBadGtk;
    for (unsigned i = 0; i < 4; ++i)     /* the same key is never installed again: its PN would start anew */
        known |= w->inst_gtk_ok[i] && Same(w->inst_gtk[i], gtk + 8, WcnKeyBytes);
    w->gtk_pending = !known;
    r->install_gtk = !known;
    if (!known) {
        memcpy(w->gtk, gtk + 8, WcnKeyBytes);
        memcpy(w->gtk_rsc, r->gtk_rsc, 8);
        w->gtk_index = index;
    }
    return 0;
}

static void Message1(WcnWpa *w, int secured, uint8_t *reply, WcnWpaResult *r)
{
    const uint8_t *nonce = w->work + WcnKeyNonce;
    uint8_t ptk[WcnPtkBytes];
    if ((w->installed || w->have_m3) && !secured) { r->reason = WcnWpaPlainM1; return; }
    /* A repeated M1 gets the same SNonce. After M3 a new one, so that an old PTK cannot come back. */
    if (!w->have_m1 || w->have_m3 || memcmp(w->anonce, nonce, WcnNonceBytes)) {
        if (!WcnRandom(w->snonce, WcnNonceBytes)) { r->reason = WcnWpaCrypto; return; }
        memcpy(w->anonce, nonce, WcnNonceBytes);
        w->have_m1 = 1;
        w->have_m3 = 0;
    }
    if (WcnWpaPtk(w->pmk, w->aa, w->spa, w->anonce, w->snonce, ptk))
        r->reply_bytes = Reply(w, ptk + WcnKck, WcnInfoPairwise | WcnInfoMic, w->snonce, w->own_rsn, WcnRsnIeBytes, reply);
    WcnWipe(ptk, sizeof(ptk));
    if (r->reply_bytes) r->action = WcnWpaSendM2;
    else r->reason = WcnWpaCrypto;
}

static void Message3(WcnWpa *w, size_t bytes, uint8_t *reply, WcnWpaResult *r)
{
    uint8_t ptk[WcnPtkBytes];
    uint8_t *data = w->work + WcnKeyHeader;
    const uint8_t *rsn, *gtk;
    int fail;
    if (!w->have_m1) { r->reason = WcnWpaOutOfOrder; return; }
    if (memcmp(w->anonce, w->work + WcnKeyNonce, WcnNonceBytes)) { r->reason = WcnWpaNonceDiffers; return; }
    if (!WcnWpaPtk(w->pmk, w->aa, w->spa, w->anonce, w->snonce, ptk) || !MicOk(w, ptk + WcnKck, bytes)) {
        ++w->bad_mic;
        r->mic_ok = 0;
        r->reason = WcnWpaBadMic;
        goto done;
    }
    r->mic_ok = 1;
    memcpy(w->replay, w->work + WcnKeyReplay, 8);
    w->replay_ok = 1;
    if (!WcnAesUnwrap(ptk + WcnKek, data, r->key_data_bytes, data)) { r->reason = WcnWpaBadWrap; goto done; }
    KeyData(data, r->key_data_bytes - 8u, &rsn, &gtk);
    r->action = WcnWpaFail;
    if (Be16(w->work + WcnKeyLen) != WcnKeyBytes) { r->reason = WcnWpaBadKeyLen; goto done; }
    r->rsn_ok = rsn && 2u + rsn[1] == w->ap_rsn_bytes && !memcmp(rsn, w->ap_rsn, w->ap_rsn_bytes);
    if (!r->rsn_ok) {
        r->reason = WcnWpaRsnDiffers;
        goto done;
    }
    fail = TakeGtk(w, gtk, r);
    if (fail) { r->reason = fail; goto done; }
    memcpy(w->ptk, ptk, WcnPtkBytes);
    w->have_m3 = 1;
    /* KRACK: a PTK that is in the card already is never installed again */
    r->install_ptk = !(w->installed && Same(w->ptk, w->inst_ptk, WcnPtkBytes));
    r->reply_bytes = Reply(w, ptk + WcnKck, WcnInfoPairwise | WcnInfoMic | WcnInfoSecure, NULL, NULL, 0, reply);
    if (r->reply_bytes) r->action = WcnWpaSendM4;
    else r->reason = WcnWpaCrypto;
done:
    WcnWipe(ptk, sizeof(ptk));
}

static void Group1(WcnWpa *w, size_t bytes, uint8_t *reply, WcnWpaResult *r)
{
    uint8_t *data = w->work + WcnKeyHeader;
    const uint8_t *rsn, *gtk;
    int fail;
    if (!w->installed) { r->reason = WcnWpaOutOfOrder; return; }
    if (!MicOk(w, w->inst_ptk + WcnKck, bytes)) {
        ++w->bad_mic;
        r->mic_ok = 0;
        r->reason = WcnWpaBadMic;
        return;
    }
    r->mic_ok = 1;
    memcpy(w->replay, w->work + WcnKeyReplay, 8);
    w->replay_ok = 1;
    if (!WcnAesUnwrap(w->inst_ptk + WcnKek, data, r->key_data_bytes, data)) { r->reason = WcnWpaBadWrap; return; }
    KeyData(data, r->key_data_bytes - 8u, &rsn, &gtk);
    fail = TakeGtk(w, gtk, r);
    if (fail) {
        r->action = WcnWpaFail;
        r->reason = fail;
        return;
    }
    r->reply_bytes = Reply(w, w->inst_ptk + WcnKck, WcnInfoMic | WcnInfoSecure, NULL, NULL, 0, reply);
    if (r->reply_bytes) r->action = WcnWpaSendG2;
    else r->reason = WcnWpaCrypto;
}

void WcnWpaInput(WcnWpa *w, const uint8_t *eth, size_t bytes, int secured,
                 uint8_t reply[WcnWpaReplyMax], WcnWpaResult *r)
{
    const uint8_t *k = eth + 14;
    size_t total;
    unsigned info;
    memset(r, 0, sizeof(*r));
    r->mic_ok = r->rsn_ok = -1;
    ++w->frames;
    /* unicast from the AP: no EAPOL-Key frame has another address */
    if (!w->ready || bytes < 14 || Be16(eth + 12) != WcnEthEapol || memcmp(eth, w->spa, 6) ||
        memcmp(eth + 6, w->aa, 6)) {
        r->reason = WcnWpaNotForUs;
        goto done;
    }
    bytes -= 14;
    r->reason = WcnWpaShort;
    if (bytes < 4) goto done;
    if (k[1] != 3) { r->reason = WcnWpaNotKey; goto done; }
    total = 4u + Be16(k + 2);            /* without the padding of Ethernet */
    if (total > bytes || total < WcnKeyHeader || total > WcnEapolMax) goto done;
    r->info = (uint16_t)(info = Be16(k + WcnKeyInfo));
    r->key_data_bytes = Be16(k + WcnKeyDataLen);
    r->replay_low = (uint32_t)Be16(k + WcnKeyReplay + 4) << 16 | Be16(k + WcnKeyReplay + 6);
    if (r->key_data_bytes > total - WcnKeyHeader) goto done;
    r->reason = WcnWpaBadInfo;
    if (k[WcnKeyDesc] != 2 || (info & WcnInfoVersion) != Version2 || !(info & WcnInfoAck) ||
        (info & (WcnInfoError | WcnInfoRequest))) goto done;
    if (info & WcnInfoPairwise) r->message = info & WcnInfoMic ? 3 : 1;
    else r->message = info & WcnInfoMic ? 11 : 0;
    if (!r->message || (r->message != 1 && (info & (WcnInfoSecure | WcnInfoEncrypted)) != (WcnInfoSecure | WcnInfoEncrypted)) ||
        (r->message == 3) != !!(info & WcnInfoInstall)) goto done;
    if (w->replay_ok && memcmp(k + WcnKeyReplay, w->replay, 8) <= 0) { r->reason = WcnWpaReplayed; goto done; }
    r->reason = WcnWpaNone;
    memcpy(w->work, k, total);
    if (r->message == 1) Message1(w, secured, reply, r);
    else if (r->message == 3) Message3(w, total, reply, r);
    else Group1(w, total, reply, r);
    WcnWipe(w->work, sizeof(w->work));
done:
    if (r->action == WcnWpaIgnore) ++w->ignored;
    if (r->action == WcnWpaIgnore || r->action == WcnWpaFail) {
        r->install_ptk = r->install_gtk = 0;
        r->reply_bytes = 0;
    }
}

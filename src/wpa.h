#ifndef WCN_WPA_H
#define WCN_WPA_H
#include <stddef.h>
#include <stdint.h>
#include "rsn.h"

/* M6: WPA2-PSK supplicant, AKM 00-0F-AC:2, CCMP for both keys, no PMF. Pure functions, no I/O.
   IEEE 802.11 12.7; the order of checks follows OpenBSD net80211 ieee80211_pae_input.c / pae_output.c / crypto.c
   (ISC, Damien Bergamini), build/net80211-m6. Nothing here may be logged except WcnWpaResult. */
enum {
    WcnPmkBytes = 32, WcnPtkBytes = 48,  /* KCK 16, KEK 16, TK 16 */
    WcnKck = 0, WcnKek = 16, WcnTk = 32, WcnKeyBytes = 16, WcnNonceBytes = 32, WcnMicBytes = 16,
    WcnEapolMax = 512,                   /* whole EAPOL frame */
    WcnWpaReplyMax = 14 + WcnKeyHeader + WcnRsnIeBytes
};

/* wpa_cng.c: 1 = done */
int WcnHmacSha1(const uint8_t *key, size_t key_bytes, const uint8_t *data, size_t bytes, uint8_t out[20]);
int WcnAesBlock(const uint8_t key[16], int encrypt, const uint8_t in[16], uint8_t out[16]);
int WcnRandom(uint8_t *out, size_t bytes);

/* wpa.c: known answers of the primitives above; 1 = they work here */
int WcnCryptoTest(void);

void WcnWipe(void *p, size_t bytes);
/* PRF of 12.7.1.2: label goes in with its zero byte. At most 160 bytes of context, 64 of output. */
int WcnWpaPrf(const uint8_t *key, size_t key_bytes, const char *label, const uint8_t *context, size_t context_bytes,
              uint8_t *out, size_t bytes);
int WcnWpaPtk(const uint8_t pmk[WcnPmkBytes], const uint8_t aa[6], const uint8_t spa[6],
              const uint8_t anonce[WcnNonceBytes], const uint8_t snonce[WcnNonceBytes], uint8_t ptk[WcnPtkBytes]);
/* RFC 3394: bytes is the wrapped length; out gets bytes - 8 and may be in. 0 = wrong integrity value or length. */
int WcnAesUnwrap(const uint8_t kek[16], const uint8_t *in, size_t bytes, uint8_t *out);

typedef struct {
    int ready;                           /* WcnWpaStart was called */
    uint8_t aa[6], spa[6];               /* BSSID, our MAC */
    uint8_t pmk[WcnPmkBytes];
    uint8_t own_rsn[WcnRsnIeBytes], ap_rsn[WcnRsnIeMax];
    unsigned ap_rsn_bytes;
    int have_m1, have_m3;                /* this handshake: M2 was built; M3 was accepted */
    int installed;                       /* the keys in inst_* are in the card */
    int replay_ok;
    uint8_t replay[8];                   /* of the last frame with a good MIC */
    uint8_t anonce[WcnNonceBytes], snonce[WcnNonceBytes];
    uint8_t ptk[WcnPtkBytes], inst_ptk[WcnPtkBytes];
    uint8_t gtk[WcnKeyBytes], gtk_rsc[8];
    unsigned gtk_index;
    int gtk_pending;
    uint8_t inst_gtk[4][WcnKeyBytes];
    int inst_gtk_ok[4];
    unsigned frames, ignored, bad_mic;
    uint8_t work[WcnEapolMax];           /* the frame being checked */
} WcnWpa;

/* What to do after a frame */
enum {
    WcnWpaIgnore,
    WcnWpaSendM2,                        /* reply is M2 */
    WcnWpaSendM4,                        /* reply is M4. install_*: what to put in the card after M4 is confirmed */
    WcnWpaSendG2,                        /* reply is group message 2; install_gtk as above */
    WcnWpaFail                           /* leave the network */
};
enum {
    WcnWpaNone,
    WcnWpaNotForUs, WcnWpaShort, WcnWpaNotKey, WcnWpaBadInfo, WcnWpaOutOfOrder, WcnWpaReplayed, WcnWpaNonceDiffers,
    WcnWpaBadMic, WcnWpaBadWrap, WcnWpaPlainM1,
    /* with WcnWpaFail */
    WcnWpaRsnDiffers, WcnWpaNoGtk, WcnWpaBadGtk, WcnWpaBadKeyLen, WcnWpaCrypto
};
/* May be logged: no nonce, MIC or key material in it. */
typedef struct {
    int action, reason, message;         /* message: 1, 3 of the 4-way; 11 = group message 1; 0 = unknown */
    uint16_t info, key_data_bytes;
    uint32_t replay_low;
    int install_ptk, install_gtk;
    int mic_ok, rsn_ok;                  /* -1 = not checked: an M1, or refused before */
    unsigned gtk_index, gtk_bytes;       /* of a GTK KDE with a good MIC, also of one that is refused */
    uint8_t gtk_rsc[8];                  /* Key RSC as in the frame */
    size_t reply_bytes;                  /* Ethernet II frame */
} WcnWpaResult;

const char *WcnWpaReasonName(int reason);
/* 0 = the AP's element is not accepted */
int WcnWpaStart(WcnWpa *w, const uint8_t pmk[WcnPmkBytes], const uint8_t bssid[6], const uint8_t mac[6],
                const uint8_t *ap_rsn, size_t ap_rsn_bytes);
void WcnWpaClear(WcnWpa *w);
/* eth: Ethernet II frame with ethertype EAPOL. secured: it came encrypted with the pairwise key.
   One frame at a time: the next one only after the reply went out and WcnWpaInstalled was called. */
void WcnWpaInput(WcnWpa *w, const uint8_t *eth, size_t bytes, int secured,
                 uint8_t reply[WcnWpaReplyMax], WcnWpaResult *r);
/* The keys of the last WcnWpaSendM4 / WcnWpaSendG2 are in the card. */
void WcnWpaInstalled(WcnWpa *w, int ptk, int gtk);
#endif

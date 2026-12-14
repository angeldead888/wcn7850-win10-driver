#ifndef WCN_RX_PN_H
#define WCN_RX_PN_H
#include <stddef.h>
#include <stdint.h>
#include "rx_m5c.h"

/* M6 step 5a: replay check of CCMP frames on the host, IEEE 802.11 12.5.3.4.4. In the driver from 0.7.0.48.
   The card strips the CCMP header, the packet number is in mpdu_start of the RX descriptor: LE, 6 bytes at +12
   (build/notes/dp-rx.md). 0.7.0.49 (peers-review conclusions 2, 3): the counter is per key and slot; slot = TID of
   mpdu_start, 16 for a frame without QoS (mpdu_start NON_QOS, as net80211 of FreeBSD and the REO non-QoS queue).
   0.7.0.64 (H1, closed by default): a frame goes on only when WcnPnPass says so. The first number of a key is its
   Key RSC (M3 or group message 1; PTK: 0), so with RSC 0 only PN > 0 passes: net80211 ieee80211_input.c:206
   (pn <= *prsc: replay) and 213 (the last one moves up). Not newer than the last one: group frames and unicast
   frames of slot 16 (REO has no PN_CHECK for them) = WcnPnReplay, dropped; unicast frames of TID 0..15 =
   WcnPnCandidate: REO checked them (PN_CHECK, M7-4), four REO rings may reorder them, so they pass, counted and
   logged, the last number is not moved back. A descriptor not as expected (WcnPnFormat) closes its key and slot:
   from then on its frames are WcnPnOff, dropped, until the key is installed again. No key (WcnPnNoKey): dropped. */
enum {
    WcnRxPn = WcnRxMpduStart + 12,       /* mpdu_start.pn: 16 bytes; CCMP uses 6 */
    WcnRxInfo5Mpdu = WcnRxMpduStart + 48,
    WcnRxInfo6Mpdu = WcnRxMpduStart + 52,
    WcnRxEncryptInfoValid = 1 << 9,      /* RX_MPDU_START_INFO4_ENCRYPT_INFO_VALID */
    WcnRxMpduRetry = 1 << 19,            /* RX_MPDU_START_INFO4_MPDU_RETRY, qwzreg.h:11036 */
    WcnRxNonQos = 1 << 19,               /* RX_MPDU_START_INFO6_NON_QOS, qwzreg.h:11058 */
    WcnRxEncCcmp128 = 6,                 /* HAL_ENCRYPT_TYPE_CCMP_128 in RX_MPDU_START_INFO2_ENC_TYPE */
    WcnPnKeys = 4, WcnPnTids = 16, WcnPnRings = 4, WcnPnBytes = 6,
    WcnPnNonQos = 16, WcnPnSlots = 17,   /* slot 16: no QoS, HAL_DESC_REO_NON_QOS_TID */
    WcnPnPairwise = 0                    /* key id of the PTK; the GTK has 1..3 */
};
enum {
    WcnPnOk,              /* newer than the last one: passes */
    WcnPnReplay,          /* group or slot 16, not newer than the last one: dropped */
    WcnPnNoKey,           /* no such key was installed: dropped */
    WcnPnFormat,          /* descriptor not as expected: raw bytes logged, dropped, its key and slot closed */
    WcnPnOff,             /* key and slot closed by a WcnPnFormat: dropped */
    WcnPnCandidate,       /* unicast TID 0..15, not newer than the last one: REO checked it, passes, counted */
    WcnPnKinds
};
typedef struct {
    uint8_t raw[WcnPnBytes];             /* mpdu_start + 12 as it is; 0 = not read */
    uint8_t key, slot, retry, last_ring; /* last_ring: REO ring of the frame that set before; 0xFF = none */
    uint64_t before;                     /* the last number of this key and slot before this frame */
} WcnPnSeen;
typedef struct {
    uint64_t last[WcnPnKeys][WcnPnSlots]; /* [0]: unicast, [1..3]: group, by key id */
    uint8_t last_ring[WcnPnKeys][WcnPnSlots];
    uint8_t off[WcnPnKeys][WcnPnSlots];  /* closed by a WcnPnFormat until WcnPnKey */
    uint8_t live[WcnPnKeys];
    uint8_t open[WcnPnRings], verdict[WcnPnRings]; /* an A-MSDU goes on: the verdict on its first MSDU */
    unsigned count[2][WcnPnKinds];       /* [0] unicast, [1] group; every MSDU */
} WcnPn;

void WcnPnReset(WcnPn *p);
/* A new key is in the card. index: 0 = PTK, 1..3 = GTK; rsc: Key RSC of the EAPOL frame (LE), NULL = 0. Only for a
   key that was really installed (install_ptk, install_gtk of WcnWpaResult), never for a repeated M3 or group message:
   that would open the door to old frames. Call it after the event of INSTALL_KEY and after the REO rings were
   drained: an old frame that is counted under a new key would shut out the new ones. Opens the slots of the key. */
void WcnPnKey(WcnPn *p, unsigned index, const uint8_t *rsc);
/* desc: the RX buffer that f was decoded from, at least WcnRxDescBytes. ring: 0..3 = REO2SW1..4. f->decrypt must be
   WcnRxDecryptOk. Call it for every decrypted frame of our AP, before echoes are dropped, in the order of the ring.
   *seen (may be NULL): raw number, key id, slot, retry bit, the number before. Returns WcnPn*; WcnPnPass decides. */
int WcnPnCheck(WcnPn *p, unsigned ring, const uint8_t *desc, size_t bytes, const WcnRxFrame *f, WcnPnSeen *seen);
/* 1 = the frame goes on (WcnPnOk, WcnPnCandidate), 0 = dropped */
int WcnPnPass(int kind);
const char *WcnPnName(int kind);
/* the largest number accepted under the key (its Key RSC before the first frame); 0 for a key not installed */
uint64_t WcnPnLast(const WcnPn *p, unsigned index);
#endif

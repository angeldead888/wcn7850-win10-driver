#ifndef WCN_WMI_M6_H
#define WCN_WMI_M6_H
#include <stddef.h>
#include <stdint.h>

/* M6 step 3: CCMP keys into the card. qwz_wmi_vdev_install_key (qwz.c:17590), qwz_wmi_install_key_cmd (721),
   qwz_vdev_install_key_compl_event (12186). Layout: build/ref-layout-m6-step0.md.
   Never set by qwz nor by ath12k, so 0 here: key_tsc_counter, key_global_rsc_counter, wpi_*, is_group_key_id_valid,
   group_key_id; key_txmic_len and key_rxmic_len are 8 for TKIP only. */
enum {
    WcnWmiEvInstallKeyCompl = 0x5003,    /* WMI_VDEV_INSTALL_KEY_COMPLETE_EVENTID */
    WcnWmiTagInstallKey = 0x60, WcnWmiTagInstallKeyCompl = 0x2A,
    WcnWmiKeyPairwise = 0, WcnWmiKeyGroup = 1,
    WcnWmiCipherCcm = 4,
    WcnCcmpKeyBytes = 16,
    WcnInstallKeyBodyBytes = 4 + 104 + 4 + WcnCcmpKeyBytes,
    WcnInstallKeyComplBytes = 24,
    WcnKeyedRawBytes = 8                 /* what is logged of an event while keys are in the card: id or type, first TLV */
};

typedef struct {
    uint32_t vdev, idx, flags, status;
    uint8_t mac[6];
} WcnInstallKeyDone;

/* rsc: Key RSC of M3 as in the frame (PN, least significant byte first), NULL = 0. Returns the length, 0 = bad input.
   The body is secret: only WcnWmiLoggedBytes of it may be logged. */
size_t WcnInstallKeyBody(uint32_t vdev, const uint8_t peer[6], uint32_t idx, uint32_t flags, const uint8_t *rsc,
                         const uint8_t key[WcnCcmpKeyBytes], uint8_t *out, size_t capacity);
/* 1 = decoded, 0 = malformed */
int WcnInstallKeyCompl(const uint8_t *body, size_t bytes, WcnInstallKeyDone *d);
/* 0.7.0.64 (H1): the answer that is awaited, from the INSTALL_KEY that was sent: vdev, peer, index, flags. One answer
   is taken, once; any other (another vdev, peer, index or type, a second one, one with nothing sent) is counted in
   foreign and changes nothing. qwz_vdev_install_key_compl_event (qwz.c:12186) looks at the vdev only. */
typedef struct {
    int armed;
    WcnInstallKeyDone want;              /* status is not compared */
    unsigned foreign;
} WcnKeyWait;
void WcnKeyWaitArm(WcnKeyWait *w, uint32_t vdev, const uint8_t peer[6], uint32_t idx, uint32_t flags);
/* 1 = it is the answer awaited (w is disarmed), 0 = foreign */
int WcnKeyWaitTake(WcnKeyWait *w, const WcnInstallKeyDone *got);
/* How many bytes of a received WMI event may be logged while keys are in the card: the answer to INSTALL_KEY whole,
   of anything else no content. Our own code knows no event with a key in it, but it does not know all events. */
size_t WcnKeyedLoggedBytes(const uint8_t *event, size_t bytes);
/* 0.7.0.64 (H1): the one whitelist of every raw receive in ETW: at most cap bytes; keyed (an INSTALL_KEY was sent):
   WMI events by WcnKeyedLoggedBytes, HTT messages (wmi 0) WcnKeyedRawBytes at most. */
size_t WcnRawLoggedBytes(int keyed, int wmi, const uint8_t *body, size_t bytes, size_t cap);
#endif

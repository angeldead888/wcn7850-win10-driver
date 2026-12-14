#ifndef WCN_M6_REKEY_H
#define WCN_M6_REKEY_H
#include <stddef.h>
#include <stdint.h>
#include "wpa.h"
#include "rx_pn.h"

/* M6 step 5b: the group key handshake, after the keys are up. Not linked into the driver yet. Pure functions, no I/O.
   Group message 1 -> INSTALL_KEY of the new GTK under its own index -> event -> group message 2, encrypted -> its TX
   completion. net80211 (ieee80211_recv_rsn_group_msg1) sets the key before it answers, too: the AP may use the GTK as
   soon as it has the answer. The message itself is checked by WcnWpaInput. */
enum { WcnRekeyEventMs = 3000, WcnRekeyTxMs = 5000 };
enum {
    WcnRekeyIdle,
    WcnRekeyKey,          /* INSTALL_KEY is to be sent: wpa.gtk, wpa.gtk_index, wpa.gtk_rsc, WcnWmiKeyGroup */
    WcnRekeyKeyWait,
    WcnRekeyReply,        /* frame[0..bytes) is to be sent: native wifi with the Protected bit */
    WcnRekeyReplyWait
};
/* What became of an EAPOL frame */
enum {
    WcnRekeyNotOurs,      /* not a group message, or a bad one: see WcnWpaResult */
    WcnRekeyTaken,        /* a new GTK */
    WcnRekeyRepeated,     /* a GTK that is in the card: only the answer */
    WcnRekeyBusy,         /* the one before is not finished, not looked at: the AP repeats it */
    WcnRekeyOpen          /* came in the clear: refused */
};
typedef struct {
    int state;                           /* WcnRekey* */
    uint64_t since_ms;                   /* of the wait */
    unsigned taken, repeated, busy, plain;
    unsigned installed, answered, unanswered;
    unsigned index;                      /* of the last GTK that was taken */
    size_t bytes;
    uint8_t frame[32 + WcnWpaReplyMax];  /* the answer; wiped when it was given to the card */
    const char *failed;                  /* stop at once */
} WcnRekey;

/* eth: an EAPOL frame (Ethernet II) that came after the keys were up; secured: the card decrypted it. Fills r in any
   case; does not touch w when it returns Busy or Open. While k->state is not Idle no 4-way frame may be given to w. Returns WcnRekeyNotOurs ... WcnRekeyOpen. */
int WcnRekeyInput(WcnRekey *k, WcnWpa *w, const uint8_t *eth, size_t bytes, int secured, WcnWpaResult *r);
/* The command or the frame of k->state was given to the card. */
void WcnRekeySent(WcnRekey *k, uint64_t now);
/* INSTALL_KEY was answered. The REO rings must have been drained before (WcnPnKey). */
void WcnRekeyKeyDone(WcnRekey *k, WcnWpa *w, WcnPn *pn, uint32_t status, uint64_t now);
/* The answer: end of its transmission. One that was lost is no failure: the AP repeats message 1. */
void WcnRekeyTxDone(WcnRekey *k, int ok);
/* NULL = go on, otherwise the reason to stop */
const char *WcnRekeyStop(const WcnRekey *k, uint64_t now);
/* An EAPOL frame of ours for a WPA2 network with keys: Ethernet II -> native wifi, Protected. Its length, 0 = no. */
size_t WcnEapolProtected(const uint8_t *eth, size_t bytes, const uint8_t bssid[6], const uint8_t mac[6],
                         uint8_t *out, size_t capacity);
#endif

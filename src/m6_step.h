#ifndef WCN_M6_STEP_H
#define WCN_M6_STEP_H
#include <stddef.h>
#include <stdint.h>

/* M6 steps 2 to 4: the 4-way handshake, then PTK, GTK, AUTHORIZE. Times are milliseconds since boot, 0 = not yet. */
enum {
    WcnM6WaitM1Ms = 15000,               /* after VDEV_UP */
    WcnM6WaitM3Ms = 4000,                /* after the first M2 */
    WcnM6WaitDeauthMs = 2000,            /* more, for the reason of a refusal: the AP gives up after 4 s, too */
    WcnM6KeyEventMs = 3000,              /* after INSTALL_KEY */
    WcnM6KeySettleMs = 200,              /* frames received before the GTK was in the card may still be in the ring */
    WcnM6UpMs = 330000                   /* after AUTHORIZE: DHCP, ping -n 300, 5 group rekeys (0.7.0.51; 300 s in 0.7.0.50) */
};
/* M7-11. Cumulative worker-owned counters, including handshake traffic. */
typedef struct {
    uint64_t rx_mpdu, rx_bytes, tx_mpdu, tx_bytes, completed;
    uint64_t issued, returned, shortage;
    uint64_t waiting_since, long_waits, minute;
    unsigned credit_seen, credit_min, waiting, counted, tcl_max, tcl_bad;
} WcnLoad;

unsigned WcnLinkWindow(int found, uint32_t raw);
uint64_t WcnLoadAdd(uint64_t total, uint64_t delta);
void WcnLoadTcl(WcnLoad *l, unsigned head, unsigned tail, unsigned words, unsigned stride);
void WcnLoadCredit(WcnLoad *l, unsigned remaining, int missing, uint64_t now);
int WcnLoadDue(WcnLoad *l, uint64_t elapsed_ms);

/* What comes next. It starts when the card has confirmed M4, and never starts again (KRACK). */
enum { WcnM6KeyNone, WcnM6KeyPtk, WcnM6KeyPtkWait, WcnM6KeyGtk, WcnM6KeyGtkWait, WcnM6KeyAuthorize, WcnM6KeyUp };
typedef struct {
    uint64_t up_ms, m2_ms, m4_ms;        /* VDEV_UP, first M2 given to the card, first M4 confirmed */
    unsigned m1, m1_refused, m2_sent, m2_ok, m2_bad;   /* m1: accepted (M2 built), 0.7.0.64 */
    unsigned m3, m3_good;                /* good: MIC, RSN element and GTK accepted, M4 built */
    unsigned m4_sent, m4_ok, m4_bad;
    int key;                             /* WcnM6Key* */
    uint64_t key_ms, gtk_ms, keys_ms;    /* last INSTALL_KEY given to the card, GTK confirmed, AUTHORIZE sent */
    unsigned link_window_sec;
    unsigned group1;                     /* new GTKs taken from group message 1 (m6_rekey.c Taken), 0.7.0.64 */
    int g1_open;                         /* a new GTK was taken, its INSTALL_KEY not confirmed yet (CR10) */
    unsigned group_up, unicast_up;       /* decrypted frames given to Windows */
    const char *failed;                  /* refused frame or key, no slot: stop at once */
} WcnM6;

/* M2 or M4: the card reports the end of its transmission. */
void WcnM6TxDone(WcnM6 *m, unsigned message, int ok, uint64_t now);
/* 1 = the command of m->key (Ptk, Gtk, Authorize) is to be sent now */
int WcnM6KeyToSend(const WcnM6 *m);
/* It was given to the card. */
void WcnM6KeySent(WcnM6 *m, uint64_t now);
/* The card answered INSTALL_KEY. */
void WcnM6KeyDone(WcnM6 *m, uint32_t status, uint64_t now);
/* An EAPOL-Key message of the 4-way handshake: 1 or 3; accepted: M1 with an M2 built (WcnWpaSendM2). 0.7.0.64 (CR9):
   only an accepted M1 counts as m1; the deadline of NoM1 holds until an M2 is sent. */
void WcnM6Eapol(WcnM6 *m, unsigned message, int accepted);
/* 0.7.0.64 (CR10): group message 1 with a new GTK (m6_rekey Taken): the window of the GTK change opens; frames that
   fail to decrypt end the stage again once the card confirmed the new key (WcnM6GroupKeyed) plus WcnM6KeySettleMs. */
void WcnM6GroupTaken(WcnM6 *m);
void WcnM6GroupKeyed(WcnM6 *m, uint64_t now);
/* decrypt status of a data frame of our AP: 1 = it ends the stage. Not while a GTK change is open (0.7.0.64; before:
   after any group message), the AP may already use a GTK that the card does not have yet. */
int WcnM6BadDecrypt(const WcnM6 *m, unsigned status, uint64_t now);
/* 1 = the 4 s without an accepted M3 are over */
int WcnM6Late(const WcnM6 *m, uint64_t now);
/* NULL = go on, otherwise the outcome. "KeysOk" is the only success. */
const char *WcnM6Stop(const WcnM6 *m, int deauth, uint64_t now);
#endif

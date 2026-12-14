#include "m6_rekey.h"
#include "tx_m5c3.h"
#include <string.h>

size_t WcnEapolProtected(const uint8_t *eth, size_t bytes, const uint8_t bssid[6], const uint8_t mac[6],
                         uint8_t *out, size_t capacity)
{
    size_t n;
    if (!eth || bytes < 14 || eth[12] != 0x88 || eth[13] != 0x8E || memcmp(eth, bssid, 6)) return 0;
    n = WcnEthToNwifi(eth, bytes, bssid, mac, out, capacity);
    if (n) out[1] |= 0x40;
    return n;
}

/* EAPOL-Key of a group message: the Pairwise bit of its key information is clear */
static int IsGroup(const uint8_t *eth, size_t bytes)
{
    return bytes >= 14u + WcnKeyHeader && eth[12] == 0x88 && eth[13] == 0x8E && eth[15] == 3 &&
           !(eth[14 + WcnKeyInfo + 1] & WcnInfoPairwise);
}

int WcnRekeyInput(WcnRekey *k, WcnWpa *w, const uint8_t *eth, size_t bytes, int secured, WcnWpaResult *r)
{
    uint8_t reply[WcnWpaReplyMax];
    int kind = WcnRekeyNotOurs;
    memset(r, 0, sizeof(*r));
    r->mic_ok = r->rsn_ok = -1;
    if (!IsGroup(eth, bytes)) return WcnRekeyNotOurs;
    if (!secured) { ++k->plain; return WcnRekeyOpen; }
    if (k->state != WcnRekeyIdle || k->failed) { ++k->busy; return WcnRekeyBusy; }
    WcnWpaInput(w, eth, bytes, secured, reply, r);
    if (r->action == WcnWpaSendG2) {
        k->bytes = WcnEapolProtected(reply, r->reply_bytes, w->aa, w->spa, k->frame, sizeof(k->frame));
        kind = r->install_gtk ? WcnRekeyTaken : WcnRekeyRepeated;
        if (!k->bytes) k->failed = "RekeyReply";
        else if (r->install_gtk) {
            ++k->taken;
            k->index = r->gtk_index;
            k->state = WcnRekeyKey;
        } else {
            ++k->repeated;
            k->state = WcnRekeyReply;
        }
    } else if (r->action == WcnWpaFail) {
        k->failed = "RekeyRefused";
    } else if (r->reason == WcnWpaCrypto) {
        k->failed = "RekeyCrypto";
    }
    WcnWipe(reply, sizeof(reply));
    return kind;
}

void WcnRekeySent(WcnRekey *k, uint64_t now)
{
    if (k->state == WcnRekeyKey) {
        k->state = WcnRekeyKeyWait;
    } else if (k->state == WcnRekeyReply) {
        k->state = WcnRekeyReplyWait;
        WcnWipe(k->frame, sizeof(k->frame));
        k->bytes = 0;
    } else {
        return;
    }
    k->since_ms = now;
}

void WcnRekeyKeyDone(WcnRekey *k, WcnWpa *w, WcnPn *pn, uint32_t status, uint64_t now)
{
    if (k->state != WcnRekeyKeyWait) {
        k->failed = "RekeyKeyEvent";
    } else if (status) {
        k->failed = "RekeyGtkRefused";
    } else if (!w->gtk_pending || w->gtk_index != k->index) {
        k->failed = "RekeyState";        /* another handshake came between */
    } else {
        WcnPnKey(pn, w->gtk_index, w->gtk_rsc);
        WcnWpaInstalled(w, 0, 1);        /* wipes wpa.gtk */
        ++k->installed;
        k->state = WcnRekeyReply;
        k->since_ms = now;
    }
}

void WcnRekeyTxDone(WcnRekey *k, int ok)
{
    if (k->state != WcnRekeyReplyWait) return;
    if (ok) ++k->answered;
    else ++k->unanswered;
    k->state = WcnRekeyIdle;
}

const char *WcnRekeyStop(const WcnRekey *k, uint64_t now)
{
    if (k->failed) return k->failed;
    if (k->state == WcnRekeyKeyWait && now >= k->since_ms + WcnRekeyEventMs) return "RekeyNoEvent";
    if (k->state == WcnRekeyReplyWait && now >= k->since_ms + WcnRekeyTxMs) return "RekeyTxStuck";
    return NULL;
}

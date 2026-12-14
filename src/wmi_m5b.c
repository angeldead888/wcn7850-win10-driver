#include "wmi_m5b.h"
#include "rsn.h"
#include <string.h>

static void Put16(uint8_t *p, unsigned value)
{
    p[0] = (uint8_t)value;
    p[1] = (uint8_t)(value >> 8);
}

static void Put32(uint8_t *p, uint32_t value)
{
    for (unsigned i = 0; i < 4; ++i) p[i] = (uint8_t)(value >> (i * 8));
}

static uint16_t Get16(const uint8_t *p)
{
    return (uint16_t)(p[0] | p[1] << 8);
}

static uint32_t Get32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static void Tlv(uint8_t *p, unsigned tag, unsigned length)
{
    Put32(p, (uint32_t)tag << 16 | length);
}

static int FindTlv(const uint8_t *body, size_t bytes, unsigned tag, const uint8_t **value, size_t *length)
{
    size_t off = 4;
    if (!body) return 0;
    while (off + 4 <= bytes) {
        uint32_t h = Get32(body + off);
        size_t len = h & 0xFFFF;
        if (bytes - off - 4 < len) return 0;
        if ((h >> 16) == tag) {
            *value = body + off + 4;
            *length = len;
            return 1;
        }
        off += 4 + len;
    }
    return 0;
}

/* 802.11 management header: to the BSSID, from this station, sequence number seq. */
static void MgmtHeader(uint8_t *f, unsigned fc0, const uint8_t bssid[6], const uint8_t mac[6], unsigned seq)
{
    f[0] = (uint8_t)fc0;
    memcpy(f + 4, bssid, 6);
    memcpy(f + 10, mac, 6);
    memcpy(f + 16, bssid, 6);
    Put16(f + 22, seq << 4);
}

size_t WcnM5bAuthFrame(const uint8_t bssid[6], const uint8_t mac[6], uint8_t *out, size_t capacity)
{
    if (!bssid || !mac || !out || capacity < WcnM5bAuthBytes) return 0;
    memset(out, 0, WcnM5bAuthBytes);
    MgmtHeader(out, 0xB0, bssid, mac, 0);
    Put16(out + 26, 1);                  /* algorithm 0 (open), transaction 1, status 0 */
    return WcnM5bAuthBytes;
}

/* ieee80211_get_assoc_req (net80211-ieee80211_output.c:1748-1841). M6: with an RSN element in the beacon ours goes
   after the rates, and the capability has the privacy bit (reviewer; net80211 sets it for WEP only). */
size_t WcnM5bAssocFrame(const WcnBss *b, const WcnM5aDecision *d, const uint8_t mac[6], uint32_t rx_chains,
                        uint8_t *out, size_t capacity)
{
    static const uint8_t wmm[9] = {0xDD, 7, 0x00, 0x50, 0xF2, 2, 0, 1, 0};   /* WMM information, QoS info 0 */
    unsigned n, rates;
    uint8_t *p;
    if (!b || !d || !mac || !out || capacity < WcnM5bFrameMax || b->ssid_len > 32 ||
        !d->nrates || d->nrates > WcnRateMaxSize || !rx_chains)
        return 0;
    memset(out, 0, WcnM5bFrameMax);
    MgmtHeader(out, 0x00, b->bssid, mac, 1);
    /* ESS | short slot (C_SHSLOT), privacy; short preamble is 2 GHz only */
    Put16(out + 24, b->rsn_bytes ? 0x0411 : 0x0401);
    Put16(out + 26, WcnM5aBeaconInterval);   /* listen interval = ic_lintval */
    p = out + 28;
    *p++ = 0;                            /* SSID */
    *p++ = b->ssid_len;
    memcpy(p, b->ssid, b->ssid_len);
    p += b->ssid_len;
    rates = d->nrates;
    n = rates > 8 ? 8 : rates;
    *p++ = 1;                            /* supported rates */
    *p++ = (uint8_t)n;
    memcpy(p, d->rates, n);
    p += n;
    if (rates > 8) {
        *p++ = 50;                       /* extended supported rates */
        *p++ = (uint8_t)(rates - 8);
        memcpy(p, d->rates + 8, rates - 8);
        p += rates - 8;
    }
    if (b->rsn_bytes) {
        WcnRsnBuild(p);
        p += WcnRsnIeBytes;
    }
    if (b->has_wmm) {                    /* addwme (output.c:1771): QoS capability, U-APSD off */
        *p++ = 46;
        *p++ = 1;
        *p++ = 0;
    }
    *p++ = 45;                           /* HT capabilities */
    *p++ = 26;
    Put16(p, 0x0020 | 0x0040 | 0x0002 | 0x0800 | 3 << 2);   /* SGI20, SGI40, CBW20/40, AMSDU7935, SMPS off */
    p[2] = 3;                            /* A-MPDU 64k, no spacing limit */
    for (unsigned i = 0; i < rx_chains && i < 4; ++i) p[3 + i] = 0xFF;
    p += 26;
    if (b->has_wmm) {
        memcpy(p, wmm, sizeof(wmm));
        p += sizeof(wmm);
    }
    return (size_t)(p - out);
}

/* qwz_wmi_mgmt_send (qwz.c:18247-18312). */
size_t WcnM5bMgmtSendBody(uint32_t vdev, uint32_t desc_id, uint64_t paddr, const uint8_t *frame,
                          size_t frame_bytes, uint8_t *out, size_t capacity)
{
    size_t inline_bytes = frame_bytes < WcnMgmtSendDownload ? frame_bytes : WcnMgmtSendDownload;
    size_t aligned = (inline_bytes + 3) & ~(size_t)3, total = 4 + 36 + 4 + aligned;
    if (!frame || !out || !paddr || frame_bytes < 24 || frame_bytes > WcnM5bFrameMax || capacity < total) return 0;
    memset(out, 0, total);
    Put32(out, WcnWmiCmdMgmtTxSend);
    Tlv(out + 4, WcnWmiTagMgmtTxSend, 32);
    Put32(out + 8, vdev);
    Put32(out + 12, desc_id);
    Put32(out + 16, 0);                  /* chanfreq */
    Put32(out + 20, (uint32_t)(paddr & 0xFFFFFFFFu));
    Put32(out + 24, (uint32_t)(paddr >> 32));
    Put32(out + 28, (uint32_t)frame_bytes);
    Put32(out + 32, (uint32_t)inline_bytes);
    Put32(out + 36, 0);                  /* tx_params_valid */
    Tlv(out + 40, WcnWmiTagArrayByte, (unsigned)aligned);
    memcpy(out + 44, frame, inline_bytes);
    return total;
}

/* qwz_assoc runs before the association response: ic_curmode is the abg mode of join_bss and
   IEEE80211_NODE_HT is only set by ieee80211_ht_negotiate on the response (input.c:2840). */
void WcnM5bPeerBefore(const WcnBss *b, const WcnM5aDecision *d, WcnM5bPeer *p)
{
    memset(p, 0, sizeof(*p));
    p->capinfo = b->capinfo;
    p->rsn = b->rsn_bytes != 0;
    memcpy(p->rates, d->rates, d->nrates);
    p->nrates = d->nrates;
    p->phymode = d->abg_mode == WcnAbg11A ? WcnMode11A : d->abg_mode == WcnAbg11G ? WcnMode11G : WcnMode11B;
}

/* ieee80211_recv_assoc_resp (input.c:2716-2863): rates, capinfo, AID, HT elements, HT negotiation. */
int WcnM5bPeerAfter(const WcnBss *b, const uint8_t *f, size_t bytes, uint32_t rx_chains, WcnM5bPeer *p)
{
    const uint8_t *rates = NULL, *xrates = NULL;
    WcnBss n;
    WcnM5aDecision d;
    size_t off = 30;
    if (!b || !f || !p || bytes < off) return 0;
    n = *b;
    memset(p, 0, sizeof(*p));
    p->rsn = n.rsn_bytes != 0;
    p->capinfo = n.capinfo = Get16(f + 24);
    p->aid = (uint16_t)(Get16(f + 28) & 0x3FFF);          /* IEEE80211_AID */
    while (off + 2 <= bytes) {
        const uint8_t *e = f + off;
        unsigned len = e[1];
        if (off + 2 + len > bytes) break;
        if (e[0] == 1) rates = e;
        else if (e[0] == 50) xrates = e;
        else if (e[0] == 45 && len == 26) { memcpy(n.htcap, e + 2, 26); n.has_htcap = 1; n.htcap_len = 26; }
        else if (e[0] == 61 && len == 22) { memcpy(n.htop, e + 2, 6); n.has_htop = 1; n.htop_len = 22; }
        off += 2 + len;                                    /* basic MCS stays from the beacon (node.c:2689) */
    }
    if (!rates || rates[1] > WcnRateMaxSize) return 0;
    n.nrates = rates[1];
    memcpy(n.rates, rates + 2, rates[1]);
    if (xrates) {
        unsigned nx = xrates[1];
        if (n.nrates + nx > WcnRateMaxSize) nx = WcnRateMaxSize - n.nrates;
        memcpy(n.rates + n.nrates, xrates + 2, nx);
        n.nrates = (uint8_t)(n.nrates + nx);
    }
    WcnM5aDecide(&n, &d);                                  /* fix_rate, abg mode, HT mode as qwz */
    if (!d.nrates) return 0;
    memcpy(p->rates, d.rates, d.nrates);
    p->nrates = d.nrates;
    p->ht = d.supports_ht;
    if (p->ht && n.has_htop)                               /* every basic MCS of the AP must be ours */
        for (unsigned i = 0; i < 10; ++i)
            if (n.htop[6 + i] & (uint8_t)~(i < rx_chains && i < 4 ? 0xFF : 0)) p->ht = 0;
    if (p->ht) {
        p->htcaps = Get16(n.htcap);
        p->ampdu = n.htcap[2];
        memcpy(p->rxmcs, n.htcap + 3, 10);
        p->rxmcs[9] &= 0x1F;                               /* reserved bits 77-79 */
        p->htop0 = (uint8_t)(d.sco);
        p->phymode = d.mode;
    } else {
        p->phymode = d.abg_mode == WcnAbg11A ? WcnMode11A : d.abg_mode == WcnAbg11G ? WcnMode11G : WcnMode11B;
    }
    return 1;
}

/* qwz_parse_mpdudensity (qwz.c:24580). */
static uint32_t Density(unsigned v)
{
    static const uint8_t t[8] = {0, 1, 1, 1, 2, 4, 8, 16};
    return t[v & 7];
}

/* qwz_peer_assoc_prepare + qwz_wmi_send_peer_assoc_cmd (qwz.c:24460-24713, 17648-17912). */
size_t WcnM5bPeerAssocBody(uint32_t vdev, const uint8_t mac[6], const WcnM5bPeer *q, int new_assoc,
                           uint32_t rx_chains, uint8_t *out, size_t capacity)
{
    uint8_t ht[80], *c = out + 4, *t;
    unsigned n = 0, nss = 1, legacy, hta;
    /* qwz.c:17700, 24503: with RSN the peer needs the 4-way and is not authorized, in both commands (is_assoc 1) */
    uint32_t flags = (q->rsn ? WcnPeerFlagNeedPtk : WcnPeerFlagAuth) | WcnPeerFlagQos, rc = 0;
    size_t total;
    if (!mac || !q || !out || !q->nrates || q->nrates > WcnRateMaxSize) return 0;
    if (q->ht) {
        for (unsigned i = 0; i < 80; ++i)
            if (i / 8 < rx_chains && i / 8 < 4 && (q->rxmcs[i / 8] & 1u << i % 8)) {
                nss = i / 8 + 1;
                ht[n++] = (uint8_t)i;
            }
        if (!n) while (n < 8) { ht[n] = (uint8_t)n; ++n; }
        flags |= WcnPeerFlagHt;
        rc |= WcnRcHt;
        if (q->htcaps & 0x1) flags |= WcnPeerFlagLdpc;
        if (q->htop0 == 1 || q->htop0 == 3) { flags |= WcnPeerFlag40; rc |= WcnRcCw40; }
        if (q->htcaps & 0x60) rc |= WcnRcSgi;
        if (q->htcaps & 0x80) {                            /* both STBC branches of qwz test TXSTBC */
            flags |= WcnPeerFlagStbc;
            rc |= WcnRcTxStbc | (uint32_t)((q->htcaps >> 8) & 3) << WcnRcRxStbcShift;
        }
        if (q->rxmcs[1] && q->rxmcs[2]) rc |= WcnRcTs;
        else if (q->rxmcs[1]) rc |= WcnRcDs;
    }
    legacy = (q->nrates + 3u) & ~3u;
    hta = (n + 3u) & ~3u;
    total = 4 + WcnPeerAssocCmdBytes + 4 + legacy + 4 + hta + WcnVhtRateSetBytes + 4 + 3 * 4;
    if (capacity < total) return 0;
    memset(out, 0, total);
    Put32(out, WcnWmiCmdPeerAssoc);
    Tlv(c, WcnWmiTagPeerAssoc, WcnPeerAssocCmdBytes - 4);
    memcpy(c + 4, mac, 6);
    Put32(c + 12, vdev);
    Put32(c + 16, new_assoc ? 1 : 0);
    Put32(c + 20, q->aid);
    Put32(c + 24, flags);
    Put32(c + 28, q->capinfo);
    Put32(c + 32, 1);                                      /* listen interval, beacons */
    if (q->ht) {
        Put32(c + 36, q->htcaps);
        Put32(c + 40, (1u << (13 + (q->ampdu & 3))) - 1);
        Put32(c + 44, Density((q->ampdu & 0x1C) >> 2));
    }
    Put32(c + 48, rc);
    Put32(c + 52, nss);
    Put32(c + 60, q->phymode);
    Put32(c + 72, q->nrates);
    Put32(c + 76, n);
    t = c + WcnPeerAssocCmdBytes;
    Tlv(t, WcnWmiTagArrayByte, legacy);
    for (unsigned i = 0; i < q->nrates; ++i) {
        uint8_t v = q->rates[i] & 0x7F;
        t[4 + i] = v == 2 || v == 4 || v == 11 || v == 22 ? v | 0x80 : v;
    }
    t += 4 + legacy;
    Tlv(t, WcnWmiTagArrayByte, hta);
    if (n) memcpy(t + 4, ht, n);
    t += 4 + hta;
    Tlv(t, WcnWmiTagVhtRates, WcnVhtRateSetBytes - 4);
    t += WcnVhtRateSetBytes;
    for (unsigned i = 0; i < 4; ++i) Tlv(t + 4 * i, WcnWmiTagArrayStruct, 0);   /* HE, ML, EHT, ML partner */
    return total;
}

/* qwz_setup_peer_smps (qwz.c:24830): HTCAP SMPS 0 -> STATIC 1, 1 -> DYNAMIC 2, else PS_NONE 0. */
uint32_t WcnM5bSmpsValue(uint16_t htcaps)
{
    unsigned s = (htcaps >> 2) & 3;
    return s == 0 ? 1 : s == 1 ? 2 : 0;
}

/* qwz_wmi_vdev_up (qwz.c:18433). */
size_t WcnM5bVdevUpBody(uint32_t vdev, uint32_t aid, const uint8_t bssid[6], uint8_t *out, size_t capacity)
{
    if (!bssid || !out || capacity < WcnVdevUpBodyBytes) return 0;
    memset(out, 0, WcnVdevUpBodyBytes);
    Put32(out, WcnWmiCmdVdevUp);
    Tlv(out + 4, WcnWmiTagVdevUp, 32);
    Put32(out + 8, vdev);
    Put32(out + 12, aid);
    memcpy(out + 16, bssid, 6);
    return WcnVdevUpBodyBytes;
}

size_t WcnWmiLoggedBytes(const uint8_t *body, size_t bytes)
{
    size_t command = 4 + WcnInstallKeyCmdBytes;
    if (bytes > command && (Get32(body) & 0xFFFFFF) == WcnWmiCmdInstallKey) return command;
    return bytes;
}

const char *WcnM5bStepName(unsigned step)
{
    static const char *const names[WcnM5bSteps] = {
        "WMI MGMT_TX_SEND AUTH", "WMI VDEV_SET_PARAM SET_HEMU_MODE", "WMI PEER_ASSOC new",
        "WMI MGMT_TX_SEND ASSOC_REQ", "WMI PEER_ASSOC run", "WMI PEER_SET_PARAM MIMO_PS_STATE", "WMI VDEV_UP",
        "WMI PEER_SET_PARAM AUTHORIZE"
    };
    return step < WcnM5bSteps ? names[step] : "?";
}

unsigned WcnM5bWaitFor(unsigned step)
{
    if (step == WcnM5bStepAuth || step == WcnM5bStepAssocReq) return WcnM5bWaitFrame;
    if (step == WcnM5bStepPeerAssoc || step == WcnM5bStepPeerAssocRun) return WcnM5bWaitConf;
    return WcnM5bWaitNone;
}

void WcnM5bClassify(const uint8_t *f, size_t bytes, const uint8_t bssid[6], const uint8_t mac[6], WcnM5bRx *rx)
{
    unsigned fc;
    int to_us;
    memset(rx, 0, sizeof(*rx));
    if (!f || bytes < 24 || memcmp(f + 10, bssid, 6)) return;
    fc = f[0];
    to_us = !memcmp(f + 4, mac, 6);
    if ((fc == 0xC0 || fc == 0xA0) && (to_us || f[4] & 1)) {      /* deauth / disassoc */
        rx->kind = bytes < 26 ? WcnM5bShort : WcnM5bDeauth;
        if (bytes >= 26) rx->reason = Get16(f + 24);
    } else if (to_us && (fc == 0xB0 || fc == 0x10)) {
        if (bytes < 30) {
            rx->kind = WcnM5bShort;
        } else if (fc == 0xB0) {
            rx->kind = WcnM5bAuthResp;
            rx->algo = Get16(f + 24);
            rx->seq = Get16(f + 26);
            rx->status = Get16(f + 28);
        } else {
            rx->kind = WcnM5bAssocResp;
            rx->capinfo = Get16(f + 24);
            rx->status = Get16(f + 26);
            rx->aid = Get16(f + 28);
        }
    }
}

int WcnM5bTxCompl(const uint8_t *body, size_t bytes, WcnMgmtTxCompl *c)
{
    const uint8_t *v;
    size_t len;
    if (!FindTlv(body, bytes, WcnWmiTagMgmtTxCompl, &v, &len) || len < 12) return 0;
    c->desc_id = Get32(v);
    c->status = Get32(v + 4);
    c->pdev_id = Get32(v + 8);
    c->ppdu_id = len >= 16 ? Get32(v + 12) : 0;
    c->ack_rssi = len >= 20 ? Get32(v + 16) : 0;
    return 1;
}

int WcnM5bAssocConf(const uint8_t *body, size_t bytes, uint32_t *vdev, uint8_t mac[6])
{
    const uint8_t *v;
    size_t len;
    if (!FindTlv(body, bytes, WcnWmiTagPeerAssocConf, &v, &len) || len < 12) return 0;
    *vdev = Get32(v);
    memcpy(mac, v + 4, 6);
    return 1;
}

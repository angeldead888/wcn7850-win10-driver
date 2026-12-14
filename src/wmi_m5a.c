#include "wmi_m5a.h"
#include <string.h>

static void Put32(uint8_t *p, uint32_t value)
{
    for (unsigned i = 0; i < 4; ++i) p[i] = (uint8_t)(value >> (i * 8));
}

static uint32_t Get32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static void Tlv(uint8_t *p, unsigned tag, unsigned length)
{
    Put32(p, (uint32_t)tag << 16 | length);
}

/* ieee80211_mhz2ieee / ieee80211_ieee2mhz for the 2 and 5 GHz bands. */
static unsigned FreqToChan(uint32_t mhz)
{
    if (mhz == 2484) return 14;
    if (mhz > 2407 && mhz < 2484) return (mhz - 2407) / 5;
    if (mhz > 5000 && mhz < 5900) return (mhz - 5000) / 5;
    return 0;
}

static uint32_t ChanToFreq(unsigned chan, int is_2g)
{
    if (is_2g) return chan == 14 ? 2484 : 2407 + 5 * chan;
    return 5000 + 5 * chan;
}

int WcnM5aParseBss(const uint8_t *f, size_t bytes, uint32_t chan_freq, WcnBss *b)
{
    size_t off = 24 + 12;
    const uint8_t *rates = NULL, *xrates = NULL, *ssid = NULL;
    int ssid_conflict = 0;
    unsigned rx_chan = FreqToChan(chan_freq), chan = rx_chan, subtype;
    int is_2g = chan_freq < 3000;
    if (!f || !b) return WcnBssShort;
    memset(b, 0, sizeof(*b));
    if (bytes < 24) return WcnBssShort;
    subtype = (f[0] >> 4) & 0xF;
    if ((f[0] & 0x0C) != 0 || (subtype != 8 && subtype != 5)) return WcnBssNotBeacon;
    if (bytes < off) return WcnBssShort;                  /* input.c:1711: header + 12 fixed bytes */
    memcpy(b->bssid, f + 16, 6);
    b->bintval = (uint16_t)(f[32] | f[33] << 8);
    b->capinfo = (uint16_t)(f[34] | f[35] << 8);
    while (off + 2 <= bytes) {                            /* input.c:1733-1855, last element wins */
        const uint8_t *e = f + off;
        unsigned len = e[1];
        if (off + 2 + len > bytes) break;
        switch (e[0]) {
        case 0:                                           /* 0.7.0.64 (CR13): two that differ: no candidate */
            if (ssid && (ssid[1] != len || memcmp(ssid + 2, e + 2, len))) ssid_conflict = 1;
            ssid = e;
            break;
        case 1: rates = e; break;
        case 3: if (len >= 1) chan = e[2]; break;
        case 50: xrates = e; break;
        case 42: if (len >= 1) { b->erp = e[2]; b->has_erp = 1; } break;
        case 12: b->has_wmm = 1; break;                   /* EDCA parameters */
        case 221:                                         /* WMM parameters (input.c:1825-1834) */
            if (len >= 5 && e[2] == 0x00 && e[3] == 0x50 && e[4] == 0xF2 && e[5] == 2 && e[6] == 1) b->has_wmm = 1;
            break;
        case 45:
            b->htcap_len = (uint8_t)len;
            b->has_htcap = (uint8_t)(len == 26);
            if (len == 26) memcpy(b->htcap, e + 2, 26);
            break;
        case 48:
            b->rsn_bytes = (uint16_t)(2 + len);
            memcpy(b->rsn_ie, e, 2 + len);
            break;
        case 61:
            if (len < 22) break;                          /* too small: ignored, channel kept */
            chan = e[2];
            b->htop_len = (uint8_t)len;
            b->has_htop = (uint8_t)(len == 22);                    /* setup_htop accepts only 22 */
            if (len == 22) memcpy(b->htop, e + 2, 22);
            break;
        default: break;
        }
        off += 2 + len;
    }
    if (!rates || rates[1] > WcnRateMaxSize) return WcnBssNoRates;
    if (ssid_conflict) return WcnBssSsidConflict;
    if (!ssid || ssid[1] > 32) return WcnBssNoSsid;
    if (!rx_chan || !chan) return WcnBssBadChannel;
    if (chan != rx_chan) return WcnBssChanMismatch;        /* input.c:1861 */
    b->chan = (uint8_t)chan;
    b->freq = ChanToFreq(chan, is_2g);
    b->ssid_len = ssid[1];
    memcpy(b->ssid, ssid + 2, ssid[1]);
    b->rates_ie_len = rates[1];
    memcpy(b->rates_ie, rates + 2, rates[1]);
    b->nrates = rates[1];                                 /* ieee80211_setup_rates, node.c:3008 */
    memcpy(b->rates, rates + 2, rates[1]);
    if (xrates) {
        unsigned nx = xrates[1];
        b->has_xrates = 1;
        b->xrates_ie_len = xrates[1];
        memcpy(b->xrates_ie, xrates + 2, xrates[1]);
        if (b->nrates + nx > WcnRateMaxSize) nx = WcnRateMaxSize - b->nrates;
        memcpy(b->rates + b->nrates, xrates + 2, nx);
        b->nrates = (uint8_t)(b->nrates + nx);
    }
    return WcnBssOk;
}

/* ieee80211_40mhz_valid_secondary_above/below (node.c:2596-2642). */
static int Secondary(unsigned primary, int above)
{
    static const uint8_t up[] = {5, 6, 7, 8, 9, 10, 11, 12, 13, 40, 48, 56, 64, 104, 112, 120, 128, 136,
                                 144, 153, 161};
    static const uint8_t down[] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 36, 44, 52, 60, 100, 108, 116, 124, 132,
                                   140, 149, 157};
    const uint8_t *t = above ? up : down;
    unsigned second;
    if (above) {
        if (!((primary >= 1 && primary <= 9) || (primary >= 36 && primary <= 157))) return 0;
        second = primary + 4;
    } else {
        if (!((primary >= 5 && primary <= 13) || (primary >= 40 && primary <= 161))) return 0;
        second = primary - 4;
    }
    for (unsigned i = 0; i < sizeof(up); ++i)
        if (t[i] == second) return 1;
    return 0;
}

/* ieee80211_fix_rate with DOSORT | DONEGO | DODEL (DOFRATE dropped: no fixed rate), proto.c:206-307,
   against ic_sup_rates[abg] = std rateset (if_qwz_pci.c:984-986) with ieee80211_setbasicrates bits. */
static void FixRate(uint8_t *r, uint8_t *n, unsigned abg)
{
    static const uint8_t a[] = {12 | 0x80, 18, 24 | 0x80, 36, 48 | 0x80, 72, 96, 108};
    static const uint8_t bb[] = {2 | 0x80, 4 | 0x80, 11, 22};
    static const uint8_t g[] = {2 | 0x80, 4 | 0x80, 11 | 0x80, 22 | 0x80, 12, 18, 24, 36, 48, 72, 96, 108};
    const uint8_t *srs = abg == WcnAbg11A ? a : abg == WcnAbg11B ? bb : g;
    unsigned srs_n = abg == WcnAbg11A ? sizeof(a) : abg == WcnAbg11B ? sizeof(bb) : sizeof(g);
    unsigned i = 0;
    while (i < *n) {
        unsigned j;
        uint8_t v;
        for (j = i + 1; j < *n; ++j) {
            if ((r[i] & 0x7F) > (r[j] & 0x7F)) { uint8_t t = r[i]; r[i] = r[j]; r[j] = t; }
        }
        v = r[i] & 0x7F;
        for (j = 0; j < srs_n; ++j) {
            if (v == (srs[j] & 0x7F)) { r[i] = srs[j]; break; }
        }
        if (j == srs_n) {
            --*n;
            for (j = i; j < *n; ++j) r[j] = r[j + 1];
            r[*n] = 0;
            continue;
        }
        ++i;
    }
}

/* qwz_mac_get_rate_hw_value (qwz.c:22525-22591) with the long preamble (answer to proposal 2). */
static int32_t RateCode(unsigned bitrate, unsigned preamble)
{
    int hw;
    switch (bitrate) {
    case 2: hw = 3; break;      /* CCK_LP_1M */
    case 4: hw = 2; break;      /* CCK_LP_2M */
    case 11: hw = 1; break;     /* CCK_LP_5_5M */
    case 22: hw = 0; break;     /* CCK_LP_11M */
    case 12: hw = 3; break;     /* OFDM_6M */
    case 18: hw = 7; break;     /* OFDM_9M */
    case 24: hw = 2; break;     /* OFDM_12M */
    case 36: hw = 6; break;     /* OFDM_18M */
    case 48: hw = 1; break;     /* OFDM_24M */
    case 72: hw = 5; break;     /* OFDM_36M */
    case 96: hw = 0; break;     /* OFDM_48M */
    case 108: hw = 4; break;    /* OFDM_54M */
    default: return -1;
    }
    /* ATH12K_HW_RATE_CODE(hw, nss 0, preamble): version 1 << 28, preamble << 8 */
    return (int32_t)((1u << 28) | (preamble << 8) | (uint32_t)hw);
}

void WcnM5aDecide(const WcnBss *b, WcnM5aDecision *d)
{
    int min = -1;
    memset(d, 0, sizeof(*d));
    d->chan = b->chan;
    d->is_2g = (uint8_t)(b->freq < 3000);
    d->mhz = b->freq;
    d->freq1 = b->freq;
    /* ieee80211_node_is_11g (node.c:2983) on the received rates sets IEEE80211_NODE_ERP (node.c:3035). */
    if (d->is_2g) {
        static const uint8_t ofdm[] = {12, 18, 24, 36, 48, 72, 96, 108};
        for (unsigned i = 0; i < b->nrates && !d->node_erp; ++i)
            for (unsigned j = 0; j < sizeof(ofdm); ++j)
                if ((b->rates[i] & 0x7F) == ofdm[j]) d->node_erp = 1;
    }
    /* ieee80211_node_abg_mode (node.c:3047): 2 GHz channels of qwz carry OFDM | DYN (qwz.c:11094). */
    d->abg_mode = !d->is_2g ? WcnAbg11A : d->node_erp ? WcnAbg11G : WcnAbg11B;
    memcpy(d->rates, b->rates, b->nrates);
    d->nrates = b->nrates;
    FixRate(d->rates, &d->nrates, d->abg_mode);            /* ieee80211_node_join_bss, node.c:1433 */
    for (unsigned i = 0; i < d->nrates; ++i) {             /* ieee80211_min_basic_rate, ieee80211.c:1056 */
        int v = d->rates[i] & 0x7F;
        if (!(d->rates[i] & 0x80)) continue;
        if (min == -1 || v < min) min = v;
    }
    if (min == -1) min = d->is_2g ? 2 : 12;
    d->min_basic = (unsigned)min;
    d->preamble = d->is_2g ? 1 : 0;                        /* CHAN_CCK only on 2 GHz (qwz.c:11094, 11108) */
    d->hw_rate_code = RateCode(d->min_basic, d->preamble);
    d->cck_long_preamble = (uint8_t)(d->min_basic == 4 || d->min_basic == 11 || d->min_basic == 22);
    /* HT: ieee80211_node_supports_ht (node.h:567) = HTCAP flag && ni_rxmcs[0] (htcap byte 3). */
    d->supports_ht = (uint8_t)(b->has_htcap && b->htcap[3] != 0);
    if (b->has_htop) {
        d->htop0 = b->htop[1];                             /* setup_htop, node.c:2682-2684 */
        if ((d->htop0 & 3) == 1 ? !Secondary(b->htop[0], 1) : (d->htop0 & 3) == 3 ? !Secondary(b->htop[0], 0) :
            (d->htop0 & 3) == 2)
            d->htop0 &= (uint8_t)~3;
    }
    if (d->supports_ht) {                                  /* every qwz channel has CHAN_HT and CHAN_40MHZ */
        uint16_t htcaps = (uint16_t)(b->htcap[0] | b->htcap[1] << 8);
        d->allow_ht = 1;
        d->chan40 = (uint8_t)((htcaps & 0x2) && (d->htop0 & 0x4));    /* supports_ht_chan40, node.h:591 */
        d->sco = (uint8_t)(d->chan40 ? (d->htop0 & 3) : 0);
        if (d->sco == 1) {
            d->freq1 = b->freq + 10;
            d->mode = d->is_2g ? WcnMode11NgHt40 : WcnMode11NaHt40;
        } else if (d->sco == 3) {
            d->freq1 = b->freq - 10;
            d->mode = d->is_2g ? WcnMode11NgHt40 : WcnMode11NaHt40;
        } else {
            d->mode = d->is_2g ? WcnMode11NgHt20 : WcnMode11NaHt20;
        }
    } else if (!d->is_2g) {
        d->mode = WcnMode11A;
    } else {
        d->mode = d->node_erp ? WcnMode11G : WcnMode11B;
    }
    d->passive = (uint8_t)(d->chan >= 52);                           /* qwz.c:21991 */
    d->info = (d->mode & 0x3F) | (d->allow_ht ? WcnChanInfoAllowHt : 0) | (d->passive ? WcnM5aChanPassive : 0);
}

const char *WcnM5aModeName(uint32_t mode)
{
    switch (mode) {
    case WcnMode11A: return "11A";
    case WcnMode11G: return "11G";
    case WcnMode11B: return "11B";
    case WcnMode11NaHt20: return "11NA_HT20";
    case WcnMode11NgHt20: return "11NG_HT20";
    case WcnMode11NaHt40: return "11NA_HT40";
    case WcnMode11NgHt40: return "11NG_HT40";
    default: return "?";
    }
}

size_t WcnM5aSetParamBody(uint32_t vdev, uint32_t param, uint32_t value, uint8_t *out, size_t capacity)
{
    if (!out || capacity < WcnVdevSetParamBodyBytes) return 0;
    memset(out, 0, WcnVdevSetParamBodyBytes);
    Put32(out, WcnWmiCmdVdevSetParam);
    Tlv(out + 4, WcnWmiTagVdevSetParam, 12);
    Put32(out + 8, vdev);
    Put32(out + 12, param);
    Put32(out + 16, value);
    return WcnVdevSetParamBodyBytes;
}

/* qwz_wmi_vdev_start (18610-18699) + qwz_wmi_put_wmi_channel (18523-18573), restart 0, no SSID. */
size_t WcnM5aVdevStartBody(const WcnM5aDecision *d, uint32_t tx_streams, uint32_t rx_streams, int mbss,
                           uint8_t *out, size_t capacity)
{
    uint8_t *c = out + 4, *ch;
    if (!d || !out || capacity < WcnVdevStartBodyBytes || !d->mhz) return 0;
    memset(out, 0, WcnVdevStartBodyBytes);
    Put32(out, WcnWmiCmdVdevStart);
    Tlv(c, WcnWmiTagVdevStartCmd, WcnVdevStartCmdBytes - 4);
    Put32(c + 4, 0);                          /* vdev_id */
    Put32(c + 12, WcnM5aBeaconInterval);      /* beacon_interval = ic_lintval */
    Put32(c + 16, WcnM5aDtimPeriod);
    Put32(c + 20, WcnVdevStartLdpcRx);        /* flags: open network -> HW crypto, no other flag */
    Put32(c + 76, tx_streams);                /* preferred_tx_streams = num_tx_chains */
    Put32(c + 80, rx_streams);
    Put32(c + 100, mbss ? WcnVdevFlagsNonMbssidAp : 0);   /* qwz.c:21740-21746, 21964 */
    ch = c + WcnVdevStartCmdBytes;
    Tlv(ch, WcnWmiTagChannel, WcnChannelBytes - 4);
    Put32(ch + 4, d->mhz);
    Put32(ch + 8, d->freq1);
    Put32(ch + 12, 0);                        /* band_center_freq2: 0 for HT20/HT40 */
    Put32(ch + 16, d->info);
    Put32(ch + 20, (uint32_t)WcnM5aMaxPower << 8 | (uint32_t)WcnM5aMaxPower << 16);
    Put32(ch + 24, (uint32_t)WcnM5aMaxPower << 8);   /* antenna gain 0, max tx power 20 */
    Tlv(ch + WcnChannelBytes, WcnWmiTagArrayStruct, 0);   /* no NoA descriptors */
    return WcnVdevStartBodyBytes;
}

const WcnM5aStep WcnM5aSequence[WcnM5aSteps] = {
    {"WMI VDEV_SET_PARAM BEACON_INTERVAL"},
    {"WMI VDEV_SET_PARAM MGMT_RATE"},
    {"WMI VDEV_SET_PARAM BEACON_RATE"},
    {"WMI VDEV_START_REQUEST"},
    {"WMI VDEV_SET_PARAM MGMT_RATE again"},
    {"WMI VDEV_SET_PARAM BEACON_RATE again"},
};

size_t WcnM5aStepBody(unsigned index, const WcnM5aDecision *d, const WcnBss *b, uint32_t tx_streams,
                      uint32_t rx_streams, int mbss, uint8_t *out, size_t capacity)
{
    if (!d || !b) return 0;
    switch (index) {
    case 0: return WcnM5aSetParamBody(0, WcnVdevParamBeaconInterval, b->bintval, out, capacity);
    case 1: case 4:
        return d->hw_rate_code < 0 ? 0 :
               WcnM5aSetParamBody(0, WcnVdevParamMgmtRate, (uint32_t)d->hw_rate_code, out, capacity);
    case 2: case 5:
        return d->hw_rate_code < 0 ? 0 :
               WcnM5aSetParamBody(0, WcnVdevParamBeaconRate, (uint32_t)d->hw_rate_code, out, capacity);
    case 3: return WcnM5aVdevStartBody(d, tx_streams, rx_streams, mbss, out, capacity);
    default: return 0;
    }
}

int WcnM5aVdevStartResp(const uint8_t *body, size_t bytes, WcnVdevStartResp *r)
{
    size_t off = 4;
    if (!r) return 0;
    memset(r, 0, sizeof(*r));
    if (!body || bytes < 4) return 0;
    while (off < bytes) {
        uint32_t h;
        size_t len;
        if (bytes - off < 4) return 0;
        h = Get32(body + off);
        len = h & 0xFFFF;
        if (bytes - off - 4 < len) return 0;
        if ((h >> 16) == WcnWmiTagVdevStartResp) {
            const uint8_t *v = body + off + 4;
            r->tlv_bytes = len;
            if (len < WcnVdevStartRespBytes) return -1;   /* reviewer 0.7.0.35: shorter than qwz = error */
            r->vdev_id = Get32(v);
            r->requestor_id = Get32(v + 4);
            r->resp_type = Get32(v + 8);
            r->status = Get32(v + 12);
            r->chain_mask = Get32(v + 16);
            r->smps_mode = Get32(v + 20);
            r->mac_id = Get32(v + 24);
            r->cfgd_tx_streams = Get32(v + 28);
            r->cfgd_rx_streams = Get32(v + 32);
            r->tail_offset = off + 4 + WcnVdevStartRespBytes;   /* TLV bytes past the qwz struct: raw */
            return 1;
        }
        off += 4 + len;
    }
    return 0;
}

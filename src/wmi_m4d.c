#include "wmi_m4d.h"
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

/* wmi_start_scan_cmd (offsets inside the struct, TLV header at 0): see ref-layout-m4d. */
size_t WcnM4dStartScanBody(const uint32_t *freq_mhz, unsigned n, uint8_t *out, size_t capacity)
{
    const size_t bytes = WcnStartScanFixedBytes + 4u * (size_t)n;
    uint8_t *c = out + 4, *p;
    if (!out || !freq_mhz || !n || n > WcnStartScanMaxChannels || capacity < bytes) return 0;
    for (unsigned i = 0; i < n; ++i)
        if (!freq_mhz[i]) return 0;
    memset(out, 0, bytes);
    Put32(out, WcnWmiCmdStartScan);
    Tlv(c, WcnWmiTagStartScan, WcnStartScanCmdBytes - 4);
    Put32(c + 4, WcnScanId);
    Put32(c + 8, WcnScanReqId);
    Put32(c + 12, 0);                 /* vdev_id: the STA vdev of M4c */
    Put32(c + 16, 1);                 /* WMI_SCAN_PRIORITY_LOW (not 11D preparing) */
    Put32(c + 20, WcnScanEvStarted | WcnScanEvCompleted | WcnScanEvBssChannel |
                  WcnScanEvForeignChan | WcnScanEvDequeued);
    Put32(c + 24, 50);                /* dwell_time_active */
    Put32(c + 28, 150);               /* dwell_time_passive */
    Put32(c + 32, 50);                /* min_rest_time */
    Put32(c + 36, 500);               /* max_rest_time */
    Put32(c + 52, 20000);             /* max_scan_time */
    Put32(c + 56, 5);                 /* probe_delay */
    Put32(c + 60, 0x1 | 0x10);        /* PASSIVE | CHAN_STAT_EVENT, dwell mode 0 */
    Put32(c + 68, n);                 /* num_chan */
    Put32(c + 72, 1);                 /* num_bssid */
    /* num_ssids 0, ie_len 0, n_probes 0, mac_addr/mac_mask 0, ie_bitmap 0, vendor oui 0, ext 0 */
    Put32(c + 148, 40);               /* dwell_time_active_6g */
    Put32(c + 152, 30);               /* dwell_time_passive_6g */
    p = c + WcnStartScanCmdBytes;
    Tlv(p, 0x10, 4 * n);              /* ARRAY_UINT32: channel list (MHz) */
    for (unsigned i = 0; i < n; ++i) Put32(p + 4 + 4 * i, freq_mhz[i]);
    p += 4 + 4 * n;
    Tlv(p, WcnWmiTagArrayFixedStruct, 0);   /* SSIDs: none */
    p += 4;
    Tlv(p, WcnWmiTagArrayFixedStruct, 8);   /* BSSID list: broadcast */
    memset(p + 4, 0xFF, 6);
    p += 12;
    Tlv(p, WcnWmiTagArrayByte, 0);    /* extra IEs: none */
    return bytes;
}

/* Finds the first TLV with tag; 1 found, 0 absent, -1 malformed TLV chain. */
static int FindTlv(const uint8_t *body, size_t bytes, unsigned tag, const uint8_t **value, size_t *length)
{
    size_t off = 4;
    if (!body || bytes < 4) return -1;
    while (off < bytes) {
        uint32_t h;
        size_t len;
        if (bytes - off < 4) return -1;
        h = Get32(body + off);
        len = h & 0xFFFF;
        if (bytes - off - 4 < len) return -1;
        if ((h >> 16) == tag) {
            *value = body + off + 4;
            *length = len;
            return 1;
        }
        off += 4 + len;
    }
    return 0;
}

int WcnM4dScanEvent(const uint8_t *body, size_t bytes, WcnScanEvent *ev)
{
    const uint8_t *v;
    size_t len;
    if (!ev || FindTlv(body, bytes, WcnWmiTagScanEvent, &v, &len) != 1 || len < 24) return 0;
    ev->event_type = Get32(v);
    ev->reason = Get32(v + 4);
    ev->channel_freq = Get32(v + 8);
    ev->scan_req_id = Get32(v + 12);
    ev->scan_id = Get32(v + 16);
    ev->vdev_id = Get32(v + 20);
    return 1;
}

int WcnM4dMgmtRx(const uint8_t *body, size_t bytes, WcnMgmtRx *rx)
{
    const uint8_t *h, *f;
    size_t hlen, flen;
    unsigned subtype;
    if (!rx) return 0;
    memset(rx, 0, sizeof(*rx));
    if (FindTlv(body, bytes, WcnWmiTagMgmtRxHdr, &h, &hlen) != 1 || hlen < WcnMgmtRxHdrBytes) return 0;
    if (FindTlv(body, bytes, WcnWmiTagArrayByte, &f, &flen) != 1) return 0;
    rx->channel = Get32(h);
    rx->snr = Get32(h + 4);
    rx->rate = Get32(h + 8);
    rx->phy_mode = Get32(h + 12);
    rx->buf_len = Get32(h + 16);
    rx->status = Get32(h + 20);
    rx->flags = Get32(h + 40);
    rx->rssi = (int32_t)Get32(h + 44);
    rx->pdev_id = Get32(h + 60);
    rx->chan_freq = Get32(h + 64);
    if (rx->buf_len > flen || rx->buf_len < 24) return 0;  /* frame must fit its ARRAY_BYTE */
    rx->frame = f;
    rx->fc = (uint16_t)(f[0] | f[1] << 8);
    memcpy(rx->bssid, f + 16, 6);
    subtype = (f[0] >> 4) & 0xF;
    if ((f[0] & 0x0C) == 0 && (subtype == 8 || subtype == 5)) {   /* mgmt: beacon / probe response */
        size_t off = 24 + 12;                                     /* timestamp, interval, capability */
        const uint8_t *first = NULL;
        while (off + 2 <= rx->buf_len) {
            unsigned id = f[off], len = f[off + 1];
            if (off + 2 + len > rx->buf_len) break;
            if (id == 0) {
                /* 0.7.0.64 (CR13): a second SSID element that differs from the first makes the frame no candidate */
                if (first && (first[1] != len || memcmp(first + 2, f + off + 2, len))) {
                    rx->ssid_conflict = 1;
                    rx->has_ssid = 0;
                    break;
                }
                if (!first) {
                    first = f + off;
                    if (len <= sizeof(rx->ssid)) {
                        memcpy(rx->ssid, f + off + 2, len);
                        rx->ssid_len = (uint8_t)len;
                        rx->has_ssid = 1;
                    }
                }
            }
            off += 2 + len;
        }
    }
    return 1;
}

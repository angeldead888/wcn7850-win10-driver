#include "wmi_m7.h"
#include "wmi_m5a2.h"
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

size_t WcnM7PeerDeleteBody(uint32_t vdev, const uint8_t mac[6], uint8_t *out, size_t capacity)
{
    if (!mac || !out || capacity < WcnPeerDeleteBodyBytes) return 0;
    memset(out, 0, WcnPeerDeleteBodyBytes);
    Put32(out, WcnWmiCmdPeerDelete);
    Tlv(out + 4, WcnWmiTagPeerDelete, 12);
    Put32(out + 8, vdev);
    memcpy(out + 12, mac, 6);            /* wmi_mac_addr: 6 bytes + 2 padding */
    return WcnPeerDeleteBodyBytes;
}

static size_t VdevOnly(uint32_t id, unsigned tag, uint32_t vdev, uint8_t *out, size_t capacity)
{
    if (!out || capacity < 12) return 0;
    Put32(out, id);
    Tlv(out + 4, tag, 4);
    Put32(out + 8, vdev);
    return 12;
}

size_t WcnM7VdevDownBody(uint32_t vdev, uint8_t *out, size_t capacity)
{
    return VdevOnly(WcnWmiCmdVdevDown, WcnWmiTagVdevDown, vdev, out, capacity);
}

size_t WcnM7VdevStopBody(uint32_t vdev, uint8_t *out, size_t capacity)
{
    return VdevOnly(WcnWmiCmdVdevStop, WcnWmiTagVdevStop, vdev, out, capacity);
}

size_t WcnM7DeauthFrame(const uint8_t bssid[6], const uint8_t mac[6], unsigned reason, uint8_t *out, size_t capacity)
{
    if (!bssid || !mac || !out || capacity < WcnM7DeauthBytes) return 0;
    memset(out, 0, WcnM7DeauthBytes);
    out[0] = 0xC0;                       /* management, subtype 12 deauthentication */
    memcpy(out + 4, bssid, 6);
    memcpy(out + 10, mac, 6);
    memcpy(out + 16, bssid, 6);
    Put16(out + 24, reason);
    return WcnM7DeauthBytes;
}

int WcnM7VdevStopped(const uint8_t *body, size_t bytes, uint32_t *vdev)
{
    const uint8_t *v;
    size_t len;
    if (!vdev || !FindTlv(body, bytes, WcnWmiTagVdevStopped, &v, &len) || len < WcnVdevStoppedBytes) return 0;
    *vdev = Get32(v);
    return 1;
}

int WcnM7PeerDeleteResp(const uint8_t *body, size_t bytes, uint32_t *vdev, uint8_t mac[6])
{
    const uint8_t *v;
    size_t len;
    if (!vdev || !mac || !FindTlv(body, bytes, WcnWmiTagPeerDeleteResp, &v, &len) || len < WcnPeerDeleteRespBytes)
        return 0;
    *vdev = Get32(v);
    memcpy(mac, v + 4, 6);
    return 1;
}

int WcnM7PeerUnmap(const uint8_t *body, size_t bytes, WcnPeerUnmap *u)
{
    uint32_t info, lo, hi;
    if (!u) return 0;
    memset(u, 0, sizeof(*u));
    if (!body || bytes < 1 || (body[0] != WcnHttT2hPeerUnmap && body[0] != WcnHttT2hPeerUnmap2)) return 0;
    if (bytes < WcnHttPeerUnmapBytes) return -1;
    info = Get32(body);
    lo = Get32(body + 4);
    hi = Get32(body + 8);
    u->type = info & 0xFF;
    u->vdev_id = (info >> 8) & 0xFF;
    u->peer_id = info >> 16;
    for (unsigned i = 0; i < 4; ++i) u->mac[i] = (uint8_t)(lo >> (8 * i));
    u->mac[4] = (uint8_t)hi;
    u->mac[5] = (uint8_t)(hi >> 8);
    return 1;
}

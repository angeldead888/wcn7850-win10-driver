/* M7-3 model test: PEER_DELETE / VDEV_DOWN / VDEV_STOP bytes against word lists (sizes and tags from
   ref-layout-m7-0.7.0.53), the 26-byte DEAUTH frame, VDEV_STOPPED / PEER_DELETE_RESP and HTT PEER_UNMAP decoding. */
#include <stdio.h>
#include <string.h>
#include "../src/wmi_m7.h"

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++failures; } } while (0)

static uint32_t R32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static void W32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24); }

static const uint8_t Bssid[6] = {0x02, 0x00, 0x00, 0x00, 0x00, 0x02};
static const uint8_t Mac[6] = {0x00, 0x03, 0x7f, 0x12, 0x34, 0x56};

static void Words(const uint8_t *b, const uint32_t *w, unsigned n, int line)
{
    for (unsigned i = 0; i < n; ++i)
        if (R32(b + 4 * i) != w[i]) { printf("FAIL line %d word %u: %08X != %08X\n", line, i, R32(b + 4 * i), w[i]); ++failures; }
}

static void TestBodies(void)
{
    uint8_t b[64];
    static const uint32_t del[5] = { 0x6002, 0x0062000C, 0, 0xa7b21d36, 0x0000ddfc };
    static const uint32_t down[3] = { 0x5007, 0x005E0004, 0 };
    static const uint32_t stop[3] = { 0x5006, 0x005D0004, 1 };
    memset(b, 0xEE, sizeof(b));
    CHECK(WcnM7PeerDeleteBody(0, Bssid, b, sizeof(b)) == 20);
    Words(b, del, 5, __LINE__);
    CHECK(WcnM7PeerDeleteBody(0, Bssid, b, 19) == 0);
    CHECK(WcnM7PeerDeleteBody(0, NULL, b, sizeof(b)) == 0);
    CHECK(WcnM7VdevDownBody(0, b, sizeof(b)) == 12);
    Words(b, down, 3, __LINE__);
    CHECK(WcnM7VdevStopBody(1, b, sizeof(b)) == 12);
    Words(b, stop, 3, __LINE__);
    CHECK(WcnM7VdevStopBody(0, b, 11) == 0);
    CHECK(WcnM7VdevDownBody(0, NULL, 64) == 0);
}

static void TestDeauth(void)
{
    static const uint8_t want[26] = {
        0xC0, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x00, 0x02, 0x00, 0x03, 0x7f, 0x12, 0x34, 0x56,
        0x02, 0x00, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x03, 0x00 };
    uint8_t f[32];
    memset(f, 0xEE, sizeof(f));
    CHECK(WcnM7DeauthFrame(Bssid, Mac, WcnM7ReasonAuthLeave, f, sizeof(f)) == 26);
    CHECK(memcmp(f, want, 26) == 0);
    CHECK(f[26] == 0xEE);
    CHECK(WcnM7DeauthFrame(Bssid, Mac, 3, f, 25) == 0);
    CHECK(WcnM7DeauthFrame(NULL, Mac, 3, f, sizeof(f)) == 0);
}

static void TestEvents(void)
{
    uint8_t b[32], mac[6];
    uint32_t vdev = 99;
    W32(b, 0x5002); W32(b + 4, 0x00290004); W32(b + 8, 0);
    CHECK(WcnM7VdevStopped(b, 12, &vdev) == 1 && vdev == 0);
    CHECK(WcnM7VdevStopped(b, 11, &vdev) == 0);          /* TLV longer than the body */
    W32(b + 4, 0x00290002);
    CHECK(WcnM7VdevStopped(b, 10, &vdev) == 0);          /* shorter than 4 */
    W32(b + 4, 0x002A0004);
    CHECK(WcnM7VdevStopped(b, 12, &vdev) == 0);          /* another tag */

    W32(b, 0x6007); W32(b + 4, 0x01C3000C); W32(b + 8, 0); W32(b + 12, 0xa7b21d36); W32(b + 16, 0x0000ddfc);
    memset(mac, 0, 6);
    vdev = 99;
    CHECK(WcnM7PeerDeleteResp(b, 20, &vdev, mac) == 1 && vdev == 0 && memcmp(mac, Bssid, 6) == 0);
    CHECK(WcnM7PeerDeleteResp(b, 19, &vdev, mac) == 0);
    W32(b + 4, 0x01C30008);
    CHECK(WcnM7PeerDeleteResp(b, 16, &vdev, mac) == 0);
}

static void TestUnmap(void)
{
    uint8_t b[16];
    WcnPeerUnmap u;
    W32(b, 0x00050004); W32(b + 4, 0xa7b21d36); W32(b + 8, 0x0000ddfc);
    CHECK(WcnM7PeerUnmap(b, 12, &u) == 1 && u.type == 4 && u.vdev_id == 0 && u.peer_id == 5 &&
          memcmp(u.mac, Bssid, 6) == 0);
    CHECK(WcnM7PeerUnmap(b, 11, &u) == -1);
    W32(b, 0x0105001F);
    CHECK(WcnM7PeerUnmap(b, 16, &u) == 1 && u.type == 0x1F && u.vdev_id == 0 && u.peer_id == 0x105);
    W32(b, 0x0005001E);
    CHECK(WcnM7PeerUnmap(b, 16, &u) == 0);               /* PEER_MAP2 is not an unmap */
    CHECK(WcnM7PeerUnmap(NULL, 16, &u) == 0);
}

int main(void)
{
    TestBodies();
    TestDeauth();
    TestEvents();
    TestUnmap();
    if (failures) { printf("m7: %d FAILED\n", failures); return 1; }
    printf("m7: PASS\n");
    return 0;
}

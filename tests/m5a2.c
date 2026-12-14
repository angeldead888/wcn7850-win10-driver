/* M5a2 model test: PEER_CREATE / PEER_SET_PARAM / PEER_REORDER_QUEUE_SETUP bytes against word lists
   (sizes from ref-layout-m5a2-0.7.0.35), the REO queue descriptor as qwz_hal_reo_qdesc_setup computes it
   (worked by hand from qwz.c:22729-22836 and qwzreg.h:9928-9948) and HTT PEER_MAP / PEER_MAP2 decoding. */
#include <stdio.h>
#include <string.h>
#include "../src/wmi_m5a2.h"

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++failures; } } while (0)

static uint32_t R32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static void W32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24); }

static const uint8_t Mac[6] = {0x02, 0x00, 0x00, 0x00, 0x00, 0x02};

static void Words(const uint8_t *b, const uint32_t *w, unsigned n, int line)
{
    for (unsigned i = 0; i < n; ++i)
        if (R32(b + 4 * i) != w[i]) { printf("FAIL line %d word %u: %08X != %08X\n", line, i, R32(b + 4 * i), w[i]); ++failures; }
}

static void TestBodies(void)
{
    uint8_t b[64];
    static const uint32_t create[9] = {
        0x6001, 0x00610010, 0, 0xa7b21d36, 0x0000ddfc, 0, 0x00120008, 0x03D50004, 0 };
    static const uint32_t route[7] = { 0x6004, 0x00640014, 0, 0xa7b21d36, 0x0000ddfc, 0x13, 3 };
    static const uint32_t reorder[11] = {
        0x6013, 0x02250024, 0, 0xa7b21d36, 0x0000ddfc, 5, 0x12345000 + 5 * 512, 0, 5, 1, 1 };
    static const uint32_t nonqos[11] = {
        0x6013, 0x02250024, 0, 0xa7b21d36, 0x0000ddfc, 16, 0x12345000 + 16 * 512, 0, 16, 1, 1 };
    memset(b, 0xAA, sizeof(b));
    CHECK(WcnM5a2StepBody(0, Mac, 0, b, sizeof(b)) == 36);
    Words(b, create, 9, __LINE__);
    memset(b, 0xAA, sizeof(b));
    CHECK(WcnM5a2StepBody(1, Mac, 0, b, sizeof(b)) == 28);
    Words(b, route, 7, __LINE__);
    memset(b, 0xAA, sizeof(b));
    CHECK(WcnM5a2StepBody(2 + 5, Mac, 0x12345000, b, sizeof(b)) == 44);
    Words(b, reorder, 11, __LINE__);
    CHECK(WcnM5a2StepBody(2 + 16, Mac, 0x12345000, b, sizeof(b)) == 44);
    Words(b, nonqos, 11, __LINE__);
    CHECK(WcnM5a2StepBody(2, Mac, 0, b, sizeof(b)) == 0);          /* no qdesc block */
    CHECK(WcnM5a2StepBody(WcnM5a2Steps, Mac, 0x1000, b, sizeof(b)) == 0);
    CHECK(WcnM5a2StepBody(0, Mac, 0, b, 35) == 0);
    CHECK(WcnM5a2StepBody(1, Mac, 0, b, 27) == 0);
    CHECK(WcnM5a2StepBody(3, Mac, 0x1000, b, 43) == 0);
    CHECK(strcmp(WcnM5a2StepName(0), "WMI PEER_CREATE") == 0);
    CHECK(strcmp(WcnM5a2StepName(18), "WMI PEER_REORDER_QUEUE_SETUP") == 0);
    { volatile unsigned r = WcnM5a2DefaultRouting, n = WcnM5a2Steps; CHECK(r == 3 && n == 19); }
}

static void TestQdesc(void)
{
    uint8_t q[512];
    /* sizes: ba 1 -> QoS 1 ext, non-QoS 0 ext; DP_BA_WIN_SZ_MAX 256 -> 3 ext */
    CHECK(WcnM5a2QdescSize(1, 0) == 256 && WcnM5a2QdescSize(1, 16) == 128);
    CHECK(WcnM5a2QdescSize(105, 3) == 256 && WcnM5a2QdescSize(106, 3) == 384 && WcnM5a2QdescSize(210, 3) == 384);
    CHECK(WcnM5a2QdescSize(WcnDpBaWinSzMax, 0) == WcnReoQosBytes && WcnReoQosBytes == 512);
    CHECK(WcnM5a2QdescOffset(0) == 0 && WcnM5a2QdescOffset(15) == 7680 && WcnM5a2QdescOffset(16) == 8192);
    { volatile unsigned n = WcnReoBlockBytes; CHECK(n == 8320); }
    CHECK(WcnM5a2TidToAc(0) == 0 && WcnM5a2TidToAc(1) == 1 && WcnM5a2TidToAc(2) == 1 && WcnM5a2TidToAc(3) == 0);
    CHECK(WcnM5a2TidToAc(4) == 2 && WcnM5a2TidToAc(5) == 2 && WcnM5a2TidToAc(6) == 3 && WcnM5a2TidToAc(16) == 3);

    /* tid 0: ba 1 -> 2 (QoS), no retry, BA field 1, AC BE; 3 ext headers with magic 1..3 */
    memset(q, 0xAA, sizeof(q));
    WcnM5a2QdescSetup(q, 0, 1, 0);
    CHECK(R32(q) == 0xDDBEEF84 && R32(q + 4) == 0 && R32(q + 8) == 0x08000803 && R32(q + 12) == 0);
    for (unsigned i = 16; i < 128; ++i) CHECK(q[i] == 0);
    CHECK(R32(q + 128) == 0xADBEEF94 && R32(q + 256) == 0xBDBEEF94 && R32(q + 384) == 0xCDBEEF94);
    for (unsigned i = 132; i < 256; ++i) CHECK(q[i] == 0);
    for (unsigned i = 388; i < 512; ++i) CHECK(q[i] == 0);

    /* tid 6: AC VO (0x60) */
    WcnM5a2QdescSetup(q, 6, 1, 0);
    CHECK(R32(q + 4) == 6 && R32(q + 8) == 0x08000863);

    /* tid 16 (non-QoS): ba stays 1 -> RETRY, BA field 0, AC VO; nothing past 128 bytes is written */
    memset(q, 0xAA, sizeof(q));
    WcnM5a2QdescSetup(q, 16, 1, 0);
    CHECK(R32(q) == 0xDDBEEF84 && R32(q + 4) == 16 && R32(q + 8) == 0x08000163 && R32(q + 12) == 0);
    CHECK(q[128] == 0xAA && q[511] == 0xAA);

    /* ssn and larger windows (not used by M5a2, checks the field masks) */
    WcnM5a2QdescSetup(q, 1, 64, 0x123);
    CHECK(R32(q + 8) == (0x1u | 0x2u | 0x20u | (63u << 11) | 0x08000000u) && R32(q + 12) == 0x246);
    WcnM5a2QdescSetup(q, 1, 0, 0x1000);
    CHECK(R32(q + 8) == 0x08000823 && R32(q + 12) == 0);
}

static void TestPeerMap(void)
{
    uint8_t m[16];
    WcnPeerMap p;
    W32(m, 0x0005001E);              /* PEER_MAP2, vdev 0, peer 5 */
    W32(m + 4, 0xa7b21d36);
    W32(m + 8, 0x0043ddfc);          /* mac h16, hw peer 0x43 */
    W32(m + 12, 0x00010123);         /* ast hash 0x123, next hop bit */
    CHECK(WcnM5a2PeerMap(m, 16, &p) == 1);
    CHECK(p.type == 0x1E && p.vdev_id == 0 && p.peer_id == 5 && p.hw_peer_id == 0x43 && p.ast_hash == 0x123);
    CHECK(memcmp(p.mac, Mac, 6) == 0);
    CHECK(WcnM5a2PeerMap(m, 15, &p) == -1);
    W32(m, 0x00070103);              /* PEER_MAP, vdev 1, peer 7: no hw peer id / ast */
    CHECK(WcnM5a2PeerMap(m, 12, &p) == 1);
    CHECK(p.type == 3 && p.vdev_id == 1 && p.peer_id == 7 && p.hw_peer_id == 0 && p.ast_hash == 0);
    CHECK(memcmp(p.mac, Mac, 6) == 0);
    CHECK(WcnM5a2PeerMap(m, 11, &p) == -1);
    W32(m, 0x00000030);              /* other HTT type */
    CHECK(WcnM5a2PeerMap(m, 16, &p) == 0);
    CHECK(WcnM5a2PeerMap(m, 3, &p) == 0);
}

int main(void)
{
    TestBodies();
    TestQdesc();
    TestPeerMap();
    if (failures) return 1;
    printf("m5a2: all checks passed\n");
    return 0;
}

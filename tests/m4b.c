/* M4b model test: byte references of the M4b commands, derived from build/ref-layout-m4b-0.7.0.28.md
   (layouts and constants identical in qwz and ath12k) and qwz_mac_op_start (qwz.c:21630-21714);
   set_antenna (qwz.c:21677) between MESH_MCAST and SCAN_CHAN_LIST since 0.7.0.31. */
#include "../src/wmi_m4b.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static uint32_t Word(const uint8_t *p, size_t i)
{
    return p[4 * i] | (uint32_t)p[4 * i + 1] << 8 | (uint32_t)p[4 * i + 2] << 16 | (uint32_t)p[4 * i + 3] << 24;
}

static void Expect(const uint8_t *body, size_t bytes, const uint32_t *words, size_t count, const char *name)
{
    if (bytes != count * 4) {
        printf("FAIL %s: %u bytes, expected %u\n", name, (unsigned)bytes, (unsigned)(count * 4));
        assert(0);
    }
    for (size_t i = 0; i < count; ++i) {
        if (Word(body, i) != words[i]) {
            printf("FAIL %s word %u: 0x%08X != 0x%08X\n", name, (unsigned)i, Word(body, i), words[i]);
            assert(0);
        }
    }
}

int main(void)
{
    static uint8_t body[4096];
    WcnM4bInput in;
    /* WMI command id, TLV header (tag 0x52, length 12), pdev 0, param, value */
    static const uint32_t pmf[5] = {0x00004003, 0x0052000C, 0, 0x22, 1};
    static const uint32_t bw[5] = {0x00004003, 0x0052000C, 0, 0x0A, 1};
    static const uint32_t arp[5] = {0x00004003, 0x0052000C, 0, 0x23, 0};
    static const uint32_t mesh[5] = {0x00004003, 0x0052000C, 0, 0x8F, 1};
    static const uint32_t txmask[5] = {0x00004003, 0x0052000C, 0, 0x1, 3};
    static const uint32_t rxmask[5] = {0x00004003, 0x0052000C, 0, 0x2, 3};
    static const uint32_t dfs[3] = {0x0000A005, 0x02500004, 0};
    /* msg type 0x11, pdev mask << 9, TAG_DEFAULT 0xE67 << 16 */
    static const uint32_t ppdu0[1] = {0x0E670211};
    static const uint32_t ppdu1[1] = {0x0E670411};
    static const uint8_t ch2[11] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11};
    static const uint8_t ch5[13] = {36, 40, 44, 48, 52, 56, 60, 64, 149, 153, 157, 161, 165};
    uint32_t chan[6 + 24 * 7], lro[21];
    size_t n;

    memset(&in, 0, sizeof(in));
    in.tx_chain_mask = 3;
    in.rx_chain_mask = 3;
    assert(WcnM4bSteps == 11);
    assert(WcnM4bBody(0, NULL, body, sizeof(body)) == 0);
    Expect(body, WcnM4bBody(0, &in, body, sizeof(body)), pmf, 5, "PMF_QOS");
    Expect(body, WcnM4bBody(1, &in, body, sizeof(body)), bw, 5, "DYNAMIC_BW");
    Expect(body, WcnM4bBody(2, &in, body, sizeof(body)), arp, 5, "ARP_AC_OVERRIDE");
    Expect(body, WcnM4bBody(3, &in, body, sizeof(body)), dfs, 3, "DFS_PHYERR_OFFLOAD");
    Expect(body, WcnM4bBody(4, &in, body, sizeof(body)), ppdu0, 1, "PPDU_STATS mac0");
    Expect(body, WcnM4bBody(5, &in, body, sizeof(body)), ppdu1, 1, "PPDU_STATS mac1");
    Expect(body, WcnM4bBody(6, &in, body, sizeof(body)), mesh, 5, "MESH_MCAST");
    Expect(body, WcnM4bBody(7, &in, body, sizeof(body)), txmask, 5, "TX_CHAIN_MASK");
    Expect(body, WcnM4bBody(8, &in, body, sizeof(body)), rxmask, 5, "RX_CHAIN_MASK");
    assert(WcnM4bSequence[4].path == WcnM4bHtt && WcnM4bSequence[5].path == WcnM4bHtt);
    for (unsigned i = 0; i < WcnM4bSteps; ++i)
        assert(WcnM4bSequence[i].path == (i == 4 || i == 5 ? WcnM4bHtt : WcnM4bWmi));

    /* SCAN_CHAN_LIST: cmd, TLV 0x4F/12, num 24, flags 0, pdev 0, ARRAY_STRUCT 0x12 / 24*28-4,
       then per channel: TLV 0x50/24, mhz, cfreq1, cfreq2, info, reg_info_1, reg_info_2 */
    chan[0] = 0x00003003; chan[1] = 0x004F000C; chan[2] = 24; chan[3] = 0; chan[4] = 0; chan[5] = 0x0012029C;
    for (unsigned i = 0; i < 24; ++i) {
        uint32_t *c = chan + 6 + i * 7;
        uint32_t mhz = i < 11 ? 2407 + 5u * ch2[i] : 5000 + 5u * ch5[i - 11];
        c[0] = 0x00500018; c[1] = mhz; c[2] = mhz; c[3] = 0;
        c[4] = i < 11 ? 0x00020005 : 0x00020484; /* ALLOW_HE | mode 11NG_HT20 ; ALLOW_HE|DFS|PASSIVE|11NA_HT20 */
        c[5] = 0x00282800;                       /* min 0, max 40, max reg 40, class 0 */
        c[6] = 0x00002800;                       /* antenna 0, max tx 40 */
    }
    n = WcnM4bBody(9, &in, body, sizeof(body));
    Expect(body, n, chan, sizeof(chan) / 4, "SCAN_CHAN_LIST");
    assert(Word(body, 6 + 1) == 2412 && Word(body, 6 + 10 * 7 + 1) == 2462);
    assert(Word(body, 6 + 11 * 7 + 1) == 5180 && Word(body, 6 + 23 * 7 + 1) == 5825);
    assert(WcnWmiScanChanListBody(body, n - 1) == 0);

    /* LRO: cmd, TLV 0x1AA/76, lro_enable 0, res 0, th_4[5], th_6[11], pdev 0 */
    for (unsigned i = 0; i < WcnLroSeedWords; ++i) in.seeds[i] = 0xA5000000u + i;
    lro[0] = 0x0001D010; lro[1] = 0x01AA004C; lro[2] = 0; lro[3] = 0;
    for (unsigned i = 0; i < WcnLroSeedWords; ++i) lro[4 + i] = in.seeds[i];
    lro[20] = 0;
    Expect(body, WcnM4bBody(10, &in, body, sizeof(body)), lro, 21, "LRO_CONFIG");
    assert(WcnM4bBody(11, &in, body, sizeof(body)) == 0);
    assert(WcnHttPpduStatsBody(body, 2) == 0);

    printf("m4b: 11 messages match references (SCAN_CHAN_LIST %u bytes)\n", (unsigned)n);
    return 0;
}

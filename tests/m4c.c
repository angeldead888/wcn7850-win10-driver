/* M4c model test.
   1. Regression on raw frames of run 0.7.0.30 (tests/frames/m4c_0_7_0_30_*.h, dumped by
      tools/dump-etw-frame.ps1 from build/wdi-0.7.0.30-m3b-manual.xml): SERVICE_AVAILABLE, SERVICE_READY,
      SERVICE_READY_EXT, EXT2, READY -> capabilities as qwz derives pdev->cap.
   2. Byte references of set_antenna (M4b) and the M4c commands (qwz_mac_op_add_interface),
      layouts from build/ref-layout-m4c-0.7.0.31.md. */
#include "../src/wmi_m3b.h"
#include "../src/wmi_m4b.h"
#include "../src/wmi_m4c.h"
#include "frames/m4c_0_7_0_30_service_available.h"
#include "frames/m4c_0_7_0_30_service_ready.h"
#include "frames/m4c_0_7_0_30_service_ext.h"
#include "frames/m4c_0_7_0_30_service_ext2.h"
#include "frames/m4c_0_7_0_30_ready.h"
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

/* Frame = HTC header (8 bytes, length at +2) + WMI body. */
static WcnResult Feed(WcnWmi *wmi, const uint8_t *frame, size_t bytes, uint32_t expected_id)
{
    uint32_t id = 0;
    size_t len = frame[2] | (size_t)frame[3] << 8;
    WcnResult r;
    assert(bytes >= 8 && len == bytes - 8 && frame[1] == 0);
    r = WcnWmiEvent(wmi, frame + 8, len, &id);
    assert(id == expected_id);
    return r;
}

static void LoadAll(WcnWmi *wmi, const uint8_t *ext, size_t ext_bytes)
{
    memset(wmi, 0, sizeof(*wmi));
    assert(Feed(wmi, m4c_0_7_0_30_service_available, sizeof(m4c_0_7_0_30_service_available), 0x3) == WcnOk);
    assert(Feed(wmi, m4c_0_7_0_30_service_ready, sizeof(m4c_0_7_0_30_service_ready), 0x1) == WcnOk);
    assert(Feed(wmi, ext, ext_bytes, 0x4009) == WcnOk);
    assert(Feed(wmi, m4c_0_7_0_30_service_ext2, sizeof(m4c_0_7_0_30_service_ext2), 0x4022) == WcnOk);
    assert(Feed(wmi, m4c_0_7_0_30_ready, sizeof(m4c_0_7_0_30_ready), 0x2) == WcnOk);
}

static void Put32(uint8_t *p, uint32_t v)
{
    for (unsigned i = 0; i < 4; ++i) p[i] = (uint8_t)(v >> (8 * i));
}

int main(void)
{
    static uint8_t body[4096], ext[sizeof(m4c_0_7_0_30_service_ext)];
    static const uint8_t mac[6] = {0x02, 0x00, 0x00, 0x00, 0x00, 0x01};
    WcnWmi wmi;
    WcnM4bInput m4b;
    WcnM4cInput in;
    uint8_t plan[WcnM4cSteps];
    unsigned n;

    /* ---- 1. regression on 0.7.0.30 frames ---- */
    LoadAll(&wmi, m4c_0_7_0_30_service_ext, sizeof(m4c_0_7_0_30_service_ext));
    assert(wmi.hw_min_tx_power == 0 && wmi.hw_max_tx_power == 0x45 && wmi.rx_chains == 2);
    assert(memcmp(wmi.mac, mac, 6) == 0 && wmi.status == 0);
    /* hw modes: SINGLE map 1, DBS_OR_SBS map 3, id 8 map 3 (>= HW_MODE_MAX, skipped) */
    assert(wmi.caps.num_hw_modes == 3 && wmi.caps.hw_modes == 3 && wmi.caps.tot_phy == 5);
    assert(wmi.caps.mode[2].id == 8 && wmi.caps.pref_mode == 5 && wmi.caps.pref_phy_map == 3);
    /* mac_phy[1] (mode 5 phy 0): bands 3, 2g 3/3, 5g 3/3; mac_phy[2] (mode 5 phy 1): bands 2, 5g 3/3 */
    assert(wmi.caps.mac_phys == 5 && wmi.caps.num_phy == 2 && wmi.caps.radios == 2);
    assert(wmi.caps.phy[1].bands == 3 && wmi.caps.phy[2].bands == 2 && wmi.caps.phy[2].tx_2g == 0);
    assert(wmi.caps.state == WcnCapsOk && wmi.caps.supported_bands == 3);
    assert(wmi.caps.tx_chain_mask == 3 && wmi.caps.rx_chain_mask == 3);
    assert(WcnWmiHasService(&wmi, WcnWmiServiceMbssInVdevStart));

    /* Mutations of the EXT frame (absolute offsets in the frame: SOC_HW_MODE value @96,
       hw mode entry 1 hw_mode_id @128). */
    memcpy(ext, m4c_0_7_0_30_service_ext, sizeof(ext));
    Put32(ext + 128, 9); /* only SINGLE left: pref map 0 -> no radio, no band */
    LoadAll(&wmi, ext, sizeof(ext));
    assert(wmi.caps.pref_mode == 0 && wmi.caps.pref_phy_map == 0 && wmi.caps.state == WcnCapsNoBand);
    memcpy(ext, m4c_0_7_0_30_service_ext, sizeof(ext));
    Put32(ext + 96, 2); /* 3 hw mode entries for num_hw_modes 2 (qwz: ENOBUFS) */
    LoadAll(&wmi, ext, sizeof(ext));
    assert(wmi.caps.state == WcnCapsHwModeArray && wmi.ext == 1);

    /* ---- 2. set_antenna in M4b ---- */
    LoadAll(&wmi, m4c_0_7_0_30_service_ext, sizeof(m4c_0_7_0_30_service_ext));
    memset(&m4b, 0, sizeof(m4b));
    m4b.tx_chain_mask = wmi.caps.tx_chain_mask;
    m4b.rx_chain_mask = wmi.caps.rx_chain_mask;
    {
        static const uint32_t tx[5] = {0x00004003, 0x0052000C, 0, 0x1, 3};
        static const uint32_t rx[5] = {0x00004003, 0x0052000C, 0, 0x2, 3};
        static const uint32_t mesh[5] = {0x00004003, 0x0052000C, 0, 0x8F, 1};
        Expect(body, WcnM4bBody(6, &m4b, body, sizeof(body)), mesh, 5, "MESH_MCAST");
        Expect(body, WcnM4bBody(7, &m4b, body, sizeof(body)), tx, 5, "TX_CHAIN_MASK");
        Expect(body, WcnM4bBody(8, &m4b, body, sizeof(body)), rx, 5, "RX_CHAIN_MASK");
        assert(Word(body, 0) == 0x4003);
        assert(WcnM4bBody(9, &m4b, body, sizeof(body)) == 4 + 16 + 4 + 24 * 28); /* SCAN_CHAN_LIST */
        m4b.tx_chain_mask = 0;
        assert(WcnM4bBody(7, &m4b, body, sizeof(body)) == 0);
    }

    /* ---- 3. M4c commands ---- */
    memset(&in, 0, sizeof(in));
    memcpy(in.mac, wmi.mac, 6);
    in.supported_bands = wmi.caps.supported_bands;
    in.tx_chain_mask = wmi.caps.tx_chain_mask;
    in.rx_chain_mask = wmi.caps.rx_chain_mask;
    in.hw_min_tx_power = wmi.hw_min_tx_power;
    in.hw_max_tx_power = wmi.hw_max_tx_power;
    in.mbss_in_vdev_start = WcnWmiHasService(&wmi, WcnWmiServiceMbssInVdevStart);
    n = WcnM4cPlan(&in, plan);
    assert(n == 11);
    for (unsigned i = 0; i < n; ++i) assert(plan[i] == i);
    {
        /* cmd, TLV 0x56/44, vdev 0, type STA 2, subtype 0, mac (2 words), num_cfg_txrx_streams 2, pdev 0,
           mbssid_flags 0 (MBSS bit set), mbssid_tx_vdev 0, vdev_stats_id_valid 0, vdev_stats_id 0,
           ARRAY_STRUCT 0x12/32, TXRX_STREAMS 0x19B/12 band 0 tx 2 rx 2, band 1 tx 2 rx 2 */
        static const uint32_t create[22] = {0x00005001, 0x0056002C, 0, 2, 0, 0x00000002, 0x00000100, 2, 0, 0, 0,
                                            0, 0, 0x00120020, 0x019B000C, 0, 2, 2, 0x019B000C, 1, 2, 2};
        static const uint32_t encap[5] = {0x00005008, 0x005F000C, 0, 0x30, 1};
        static const uint32_t decap[5] = {0x00005008, 0x005F000C, 0, 0x5B, 1};
        static const uint32_t nss[5] = {0x00005008, 0x005F000C, 0, 0x22, 2};
        static const uint32_t ps0[5] = {0x00009002, 0x006D000C, 0, 0, 0};
        static const uint32_t ps1[5] = {0x00009002, 0x006D000C, 0, 1, 1};
        static const uint32_t ps2[5] = {0x00009002, 0x006D000C, 0, 2, 0};
        static const uint32_t mode[4] = {0x00009001, 0x006C0008, 0, 0};
        static const uint32_t pw2[5] = {0x00004003, 0x0052000C, 0, 3, 80};
        static const uint32_t pw5[5] = {0x00004003, 0x0052000C, 0, 4, 80};
        static const uint32_t rts[5] = {0x00005008, 0x005F000C, 0, 1, 2312};
        uint32_t flags_create[22];
        Expect(body, WcnM4cBody(0, &in, body, sizeof(body)), create, 22, "VDEV_CREATE");
        Expect(body, WcnM4cBody(1, &in, body, sizeof(body)), encap, 5, "TX_ENCAP");
        Expect(body, WcnM4cBody(2, &in, body, sizeof(body)), decap, 5, "RX_DECAP");
        Expect(body, WcnM4cBody(3, &in, body, sizeof(body)), nss, 5, "NSS");
        Expect(body, WcnM4cBody(4, &in, body, sizeof(body)), ps0, 5, "STA_PS RX_WAKE_POLICY");
        Expect(body, WcnM4cBody(5, &in, body, sizeof(body)), ps1, 5, "STA_PS TX_WAKE_THRESHOLD");
        Expect(body, WcnM4cBody(6, &in, body, sizeof(body)), ps2, 5, "STA_PS PSPOLL_COUNT");
        Expect(body, WcnM4cBody(7, &in, body, sizeof(body)), mode, 4, "STA_PS_MODE");
        Expect(body, WcnM4cBody(8, &in, body, sizeof(body)), pw2, 5, "TXPOWER_LIMIT2G");
        Expect(body, WcnM4cBody(9, &in, body, sizeof(body)), pw5, 5, "TXPOWER_LIMIT5G");
        Expect(body, WcnM4cBody(10, &in, body, sizeof(body)), rts, 5, "RTS_THRESHOLD");
        assert(WcnM4cBody(11, &in, body, sizeof(body)) == 0);
        assert(WcnM4cBody(0, &in, body, 87) == 0);

        /* Variants: no MBSS bit -> NON_MBSSID_AP; 2 GHz only -> 5 GHz streams 0, no TXPOWER_LIMIT5G;
           tx mask 1 -> NSS 1 and one stream. */
        memcpy(flags_create, create, sizeof(create));
        in.mbss_in_vdev_start = 0;
        flags_create[9] = 1;
        Expect(body, WcnM4cBody(0, &in, body, sizeof(body)), flags_create, 22, "VDEV_CREATE non-MBSS");
        in.supported_bands = 1;
        in.tx_chain_mask = 1;
        flags_create[16] = 1; flags_create[20] = 0; flags_create[21] = 0;
        Expect(body, WcnM4cBody(0, &in, body, sizeof(body)), flags_create, 22, "VDEV_CREATE 2G 1x2");
        assert(WcnM4cNss(&in) == 1 && WcnM4cBody(9, &in, body, sizeof(body)) == 0);
        n = WcnM4cPlan(&in, plan);
        assert(n == 10 && plan[8] == 8 && plan[9] == 10);
        /* power clamp: MIN(MAX(min, 40), max) * 2 */
        in.hw_min_tx_power = 0; in.hw_max_tx_power = 30;
        assert(WcnM4cTxPowerValue(&in) == 60);
        in.hw_min_tx_power = 50; in.hw_max_tx_power = 60;
        assert(WcnM4cTxPowerValue(&in) == 100);
        in.hw_min_tx_power = 61;
        assert(WcnM4cTxPowerValue(&in) == 0 && WcnM4cBody(8, &in, body, sizeof(body)) == 0);
        /* bad MAC / masks: nothing is built */
        in.hw_min_tx_power = 0;
        in.mac[0] |= 1;
        assert(WcnM4cPlan(&in, plan) == 0 && WcnM4cBody(1, &in, body, sizeof(body)) == 0);
        in.mac[0] ^= 1;
        in.rx_chain_mask = 0;
        assert(WcnM4cPlan(&in, plan) == 0);
    }

    printf("m4c: 0.7.0.30 frames -> mode 5, bands 3, chains 3/3, power 0..69 -> 80, MBSS bit 253 set; "
           "11 M4c + 2 set_antenna messages match references\n");
    return 0;
}

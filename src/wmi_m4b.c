#include "wmi_m4b.h"
#include <string.h>

/* Order of qwz_mac_op_start (qwz.c:21630-21714); set_antenna (21677, qwz.c:21360-21399) after MESH_MCAST;
   IDLE_PS (21717) is not sent. */
const WcnM4bStep WcnM4bSequence[WcnM4bSteps] = {
    {"WMI PDEV_SET_PARAM PMF_QOS=1", WcnM4bWmi},
    {"WMI PDEV_SET_PARAM DYNAMIC_BW=1", WcnM4bWmi},
    {"WMI PDEV_SET_PARAM ARP_AC_OVERRIDE=0", WcnM4bWmi},
    {"WMI DFS_PHYERR_OFFLOAD_ENABLE", WcnM4bWmi},
    {"HTT PPDU_STATS_CFG mac0", WcnM4bHtt},
    {"HTT PPDU_STATS_CFG mac1", WcnM4bHtt},
    {"WMI PDEV_SET_PARAM MESH_MCAST_ENABLE=1", WcnM4bWmi},
    {"WMI PDEV_SET_PARAM TX_CHAIN_MASK", WcnM4bWmi},
    {"WMI PDEV_SET_PARAM RX_CHAIN_MASK", WcnM4bWmi},
    {"WMI SCAN_CHAN_LIST world", WcnM4bWmi},
    {"WMI LRO_CONFIG", WcnM4bWmi},
};

static void Put32(uint8_t *p, uint32_t value)
{
    for (unsigned i = 0; i < 4; ++i) p[i] = (uint8_t)(value >> (i * 8));
}

/* TLV header: tag in bits 31:16, length without the header in bits 15:0. */
static void Tlv(uint8_t *p, unsigned tag, unsigned length)
{
    Put32(p, (uint32_t)tag << 16 | length);
}

size_t WcnWmiPdevSetParamBody(uint8_t *out, uint32_t param, uint32_t value)
{
    memset(out, 0, 20);
    Put32(out, WcnWmiCmdPdevSetParam);
    Tlv(out + 4, WcnWmiTagPdevSetParam, 12);
    Put32(out + 8, WcnM4bPdev);
    Put32(out + 12, param);
    Put32(out + 16, value);
    return 20;
}

size_t WcnWmiDfsPhyerrBody(uint8_t *out)
{
    memset(out, 0, 12);
    Put32(out, WcnWmiCmdDfsPhyerrOffload);
    Tlv(out + 4, WcnWmiTagDfsPhyerrOffload, 4);
    Put32(out + 8, WcnM4bPdev);
    return 12;
}

/* qwz_dp_tx_htt_h2t_ppdu_stats_req: one message per RXDMA (num_rxmda_per_pdev 2), pdev mask 1 << (pdev + mac). */
size_t WcnHttPpduStatsBody(uint8_t *out, unsigned mac)
{
    if (mac > 1) return 0;
    Put32(out, WcnHttPpduStatsCfg | (uint32_t)(1u << (WcnM4bPdev + mac)) << 9 |
               (uint32_t)WcnHttPpduStatsTagDefault << 16);
    return 4;
}

static const uint8_t World2g[] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11};
static const uint8_t World5g[] = {36, 40, 44, 48, 52, 56, 60, 64, 149, 153, 157, 161, 165};

/* Centre frequency (MHz) of world channel i in SCAN_CHAN_LIST order; 0 past the end. */
uint32_t WcnWorldChannelMhz(unsigned i)
{
    if (i < sizeof(World2g)) return 2407u + 5u * World2g[i];
    i -= (unsigned)sizeof(World2g);
    return i < sizeof(World5g) ? 5000u + 5u * World5g[i] : 0;
}

/* qwz_reg_update_chan_list over the world list: 2 GHz active 11NG_HT20, 5 GHz passive+DFS 11NA_HT20,
   allow_he (takes precedence over HT/VHT), power 0/40/40, antenna 0. */
size_t WcnWmiScanChanListBody(uint8_t *out, size_t capacity)
{
    const size_t bytes = 4 + 16 + 4 + WcnWorldChannels * 28;
    uint8_t *ch;
    if (capacity < bytes || sizeof(World2g) + sizeof(World5g) != WcnWorldChannels) return 0;
    memset(out, 0, bytes);
    Put32(out, WcnWmiCmdScanChanList);
    Tlv(out + 4, WcnWmiTagScanChanList, 12);
    Put32(out + 8, WcnWorldChannels); /* num_scan_chans */
    Put32(out + 12, 0);               /* flags: first and only send */
    Put32(out + 16, WcnM4bPdev);
    /* As qwz.c:17040-17043: array length is sizeof(wmi_channel) * n minus TLV_HDR_SIZE. */
    Tlv(out + 20, WcnWmiTagArrayStruct, WcnWorldChannels * 28 - 4);
    ch = out + 24;
    for (unsigned i = 0; i < WcnWorldChannels; ++i, ch += 28) {
        int five = i >= sizeof(World2g);
        uint32_t mhz = WcnWorldChannelMhz(i);
        uint32_t info = WcnChanInfoAllowHe | (five ? WcnChanInfoPassive | WcnChanInfoDfs | WcnModeNaHt20 : WcnModeNgHt20);
        Tlv(ch, WcnWmiTagChannel, 24);
        Put32(ch + 4, mhz);
        Put32(ch + 8, mhz);  /* band_center_freq1 */
        Put32(ch + 12, 0);   /* band_center_freq2 */
        Put32(ch + 16, info);
        Put32(ch + 20, (uint32_t)WcnChanMaxPower << 8 | (uint32_t)WcnChanMaxPower << 16);
        Put32(ch + 24, (uint32_t)WcnChanMaxPower << 8);
    }
    return bytes;
}

/* qwz_wmi_pdev_lro_cfg: lro_enable 0, IPv4 seeds (5 words) at +12, IPv6 (11 words) at +32, pdev at +76. */
size_t WcnWmiLroBody(uint8_t *out, const uint32_t seeds[WcnLroSeedWords])
{
    memset(out, 0, 84);
    Put32(out, WcnWmiCmdLroConfig);
    Tlv(out + 4, WcnWmiTagLroInfo, 76);
    for (unsigned i = 0; i < WcnLroSeedWords; ++i) Put32(out + 16 + i * 4, seeds[i]);
    Put32(out + 80, WcnM4bPdev);
    return 84;
}

unsigned WcnChainCount(uint32_t mask)
{
    unsigned n = 0;
    for (; mask; mask &= mask - 1) ++n;
    return n;
}

size_t WcnM4bBody(unsigned index, const WcnM4bInput *in, uint8_t *out, size_t capacity)
{
    if (capacity < 84 || !in) return 0;
    switch (index) {
    case 0: return WcnWmiPdevSetParamBody(out, WcnWmiPdevParamPmfQos, 1);
    case 1: return WcnWmiPdevSetParamBody(out, WcnWmiPdevParamDynamicBw, 1);
    case 2: return WcnWmiPdevSetParamBody(out, WcnWmiPdevParamArpAcOverride, 0);
    case 3: return WcnWmiDfsPhyerrBody(out);
    case 4: return WcnHttPpduStatsBody(out, 0);
    case 5: return WcnHttPpduStatsBody(out, 1);
    case 6: return WcnWmiPdevSetParamBody(out, WcnWmiPdevParamMeshMcast, 1);
    case 7: return in->tx_chain_mask ? WcnWmiPdevSetParamBody(out, WcnWmiPdevParamTxChainMask, in->tx_chain_mask) : 0;
    case 8: return in->rx_chain_mask ? WcnWmiPdevSetParamBody(out, WcnWmiPdevParamRxChainMask, in->rx_chain_mask) : 0;
    case 9: return WcnWmiScanChanListBody(out, capacity);
    case 10: return WcnWmiLroBody(out, in->seeds);
    default: return 0;
    }
}

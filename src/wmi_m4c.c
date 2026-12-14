#include "wmi_m4c.h"
#include <string.h>

/* Order of qwz_mac_op_add_interface (qwz.c:22215-22342). */
const WcnM4cStep WcnM4cSequence[WcnM4cSteps] = {
    {"WMI VDEV_CREATE STA"},
    {"WMI VDEV_SET_PARAM TX_ENCAP_TYPE=NATIVE_WIFI"},
    {"WMI VDEV_SET_PARAM RX_DECAP_TYPE=NATIVE_WIFI"},
    {"WMI VDEV_SET_PARAM NSS"},
    {"WMI STA_POWERSAVE_PARAM RX_WAKE_POLICY=WAKE"},
    {"WMI STA_POWERSAVE_PARAM TX_WAKE_THRESHOLD=ALWAYS"},
    {"WMI STA_POWERSAVE_PARAM PSPOLL_COUNT=NO_MAX"},
    {"WMI STA_POWERSAVE_MODE DISABLED"},
    {"WMI PDEV_SET_PARAM TXPOWER_LIMIT2G"},
    {"WMI PDEV_SET_PARAM TXPOWER_LIMIT5G"},
    {"WMI VDEV_SET_PARAM RTS_THRESHOLD"},
};

static void Put32(uint8_t *p, uint32_t value)
{
    for (unsigned i = 0; i < 4; ++i) p[i] = (uint8_t)(value >> (i * 8));
}

static void Tlv(uint8_t *p, unsigned tag, unsigned length)
{
    Put32(p, (uint32_t)tag << 16 | length);
}

static unsigned Chains(uint32_t mask)
{
    unsigned n = 0;
    for (; mask; mask &= mask - 1) ++n;
    return n;
}

static int Valid(const WcnM4cInput *in)
{
    uint8_t any = 0;
    if (!in || !in->tx_chain_mask || !in->rx_chain_mask ||
        !(in->supported_bands & (WcnWmiWlan2gCap | WcnWmiWlan5gCap))) return 0;
    for (unsigned i = 0; i < sizeof(in->mac); ++i) any |= in->mac[i];
    return any && !(in->mac[0] & 1);
}

uint32_t WcnM4cTxPowerValue(const WcnM4cInput *in)
{
    uint32_t power = WcnM4cTxPower;
    if (!in || in->hw_min_tx_power > in->hw_max_tx_power || !in->hw_max_tx_power) return 0;
    if (power < in->hw_min_tx_power) power = in->hw_min_tx_power;
    if (power > in->hw_max_tx_power) power = in->hw_max_tx_power;
    return power * 2; /* 2 units per dBm in firmware */
}

uint32_t WcnM4cNss(const WcnM4cInput *in)
{
    unsigned n = in ? Chains(in->tx_chain_mask) : 0;
    return n ? n : 1;
}

unsigned WcnM4cPlan(const WcnM4cInput *in, uint8_t plan[WcnM4cSteps])
{
    unsigned n = 0;
    if (!Valid(in)) return 0;
    for (unsigned i = 0; i < WcnM4cSteps; ++i) {
        if (i == 8 && !(in->supported_bands & WcnWmiWlan2gCap)) continue;
        if (i == 9 && !(in->supported_bands & WcnWmiWlan5gCap)) continue;
        plan[n++] = (uint8_t)i;
    }
    return n;
}

/* qwz_wmi_vdev_create (qwz.c:18313-18392): wmi_vdev_create_cmd (48 bytes, vdev_stats fields 0), then
   ARRAY_STRUCT of WMI_NUM_SUPPORTED_BAND_MAX txrx_streams; streams = chain counts for supported bands. */
static size_t VdevCreate(const WcnM4cInput *in, uint8_t *out)
{
    unsigned tx = Chains(in->tx_chain_mask), rx = Chains(in->rx_chain_mask);
    memset(out, 0, WcnM4cVdevCreateBytes);
    Put32(out, WcnWmiCmdVdevCreate);
    Tlv(out + 4, WcnWmiTagVdevCreate, 44);
    Put32(out + 8, WcnM4cVdev);
    Put32(out + 12, WcnWmiVdevTypeSta);
    Put32(out + 16, WcnWmiVdevSubtypeNone);
    memcpy(out + 20, in->mac, sizeof(in->mac));          /* wmi_mac_addr: 6 bytes + 2 zero */
    Put32(out + 28, WcnWmiBandMax);                       /* num_cfg_txrx_streams */
    Put32(out + 32, WcnM4cPdev);
    Put32(out + 36, in->mbss_in_vdev_start ? 0 : WcnWmiVdevFlagsNonMbssidAp); /* qwz.c:21761-21767 */
    Put32(out + 40, 0);                                   /* mbssid_tx_vdev_id */
    Tlv(out + 52, WcnWmiTagArrayStruct, 2 * 16);
    for (unsigned band = 0; band < WcnWmiBandMax; ++band) {
        uint8_t *p = out + 56 + band * 16;
        uint32_t cap = band == WcnWmiBand2g ? WcnWmiWlan2gCap : WcnWmiWlan5gCap;
        Tlv(p, WcnWmiTagVdevTxrxStreams, 12);
        Put32(p + 4, band == 0 ? WcnWmiBand2g : WcnWmiBand5g);
        Put32(p + 8, (in->supported_bands & cap) ? tx : 0);
        Put32(p + 12, (in->supported_bands & cap) ? rx : 0);
    }
    return WcnM4cVdevCreateBytes;
}

static size_t Command3(uint8_t *out, uint32_t cmd, unsigned tag, uint32_t a, uint32_t b, uint32_t c)
{
    memset(out, 0, 20);
    Put32(out, cmd);
    Tlv(out + 4, tag, 12);
    Put32(out + 8, a);
    Put32(out + 12, b);
    Put32(out + 16, c);
    return 20;
}

size_t WcnM4cBody(unsigned index, const WcnM4cInput *in, uint8_t *out, size_t capacity)
{
    uint32_t power;
    if (!Valid(in) || capacity < WcnM4cVdevCreateBytes) return 0;
    switch (index) {
    case 0: return VdevCreate(in, out);
    case 1: return Command3(out, WcnWmiCmdVdevSetParam, WcnWmiTagVdevSetParam, WcnM4cVdev,
                            WcnWmiVdevParamTxEncap, WcnWmiTxrxNativeWifi);
    case 2: return Command3(out, WcnWmiCmdVdevSetParam, WcnWmiTagVdevSetParam, WcnM4cVdev,
                            WcnWmiVdevParamRxDecap, WcnWmiTxrxNativeWifi);
    case 3: return Command3(out, WcnWmiCmdVdevSetParam, WcnWmiTagVdevSetParam, WcnM4cVdev,
                            WcnWmiVdevParamNss, WcnM4cNss(in));
    case 4: return Command3(out, WcnWmiCmdStaPsParam, WcnWmiTagStaPsParam, WcnM4cVdev,
                            WcnWmiStaPsRxWakePolicy, WcnWmiStaPsRxWake);
    case 5: return Command3(out, WcnWmiCmdStaPsParam, WcnWmiTagStaPsParam, WcnM4cVdev,
                            WcnWmiStaPsTxWakeThreshold, WcnWmiStaPsTxWakeAlways);
    case 6: return Command3(out, WcnWmiCmdStaPsParam, WcnWmiTagStaPsParam, WcnM4cVdev,
                            WcnWmiStaPsPspollCount, WcnWmiStaPsPspollNoMax);
    case 7: /* wmi_pdev_set_ps_mode_cmd: vdev_id, sta_ps_mode (qwz.c:16914-16934) */
        memset(out, 0, 16);
        Put32(out, WcnWmiCmdStaPsMode);
        Tlv(out + 4, WcnWmiTagStaPsMode, 8);
        Put32(out + 8, WcnM4cVdev);
        Put32(out + 12, WcnWmiStaPsModeDisabled);
        return 16;
    case 8:
    case 9:
        power = WcnM4cTxPowerValue(in);
        if (!power || !(in->supported_bands & (index == 8 ? WcnWmiWlan2gCap : WcnWmiWlan5gCap))) return 0;
        return Command3(out, WcnWmiCmdPdevSetParam, WcnWmiTagPdevSetParam, WcnM4cPdev,
                        index == 8 ? WcnWmiPdevParamTxPower2g : WcnWmiPdevParamTxPower5g, power);
    case 10: return Command3(out, WcnWmiCmdVdevSetParam, WcnWmiTagVdevSetParam, WcnM4cVdev,
                             WcnWmiVdevParamRts, WcnM4cRtsThreshold);
    default: return 0;
    }
}

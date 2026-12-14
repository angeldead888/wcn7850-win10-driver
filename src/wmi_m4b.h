#ifndef WCN_WMI_M4B_H
#define WCN_WMI_M4B_H
#include <stddef.h>
#include <stdint.h>
#include "wmi_tags.h"

/* M4b: qwz_mac_op_start (qwz.c:21630-21714) with set_antenna (21677), without IDLE_PS.
   Field values and layouts are checked by tools/ref-layout.ps1 -Set m4b
   (build/ref-layout-m4b-0.7.0.28.md, qwz = ath12k). */
enum {
    WcnHttPpduStatsCfg = 0x11,         /* HTT_H2T_MSG_TYPE_PPDU_STATS_CFG */
    WcnHttPpduStatsTagDefault = 0xE67, /* HTT_PPDU_STATS_TAG_DEFAULT */
    WcnChanInfoPassive = 0x80, WcnChanInfoDfs = 0x400, WcnChanInfoAllowHe = 0x20000,
    WcnModeNaHt20 = 4, WcnModeNgHt20 = 5,
    WcnWorldChannels = 24,             /* qwz_init_channels_world, qwz.c:11073-11079 */
    WcnChanMaxPower = 40,              /* qwz.c:21479 */
    WcnLroSeedWords = 16,              /* ATH12K_IPV4_TH_SEED_SIZE 5 + ATH12K_IPV6_TH_SEED_SIZE 11 */
    WcnM4bPdev = 0                     /* single_pdev_only: pdevs[0].pdev_id = 0, qwz.c:9906 */
};

typedef enum { WcnM4bWmi, WcnM4bHtt } WcnM4bPath;

typedef struct {
    const char *name;
    WcnM4bPath path;
} WcnM4bStep;

enum { WcnM4bSteps = 11 };

/* Inputs: LRO hash seeds; pdev chain masks from SERVICE_READY_EXT (qwz pdev->cap, qwz.c:9787-9797). */
typedef struct {
    uint32_t seeds[WcnLroSeedWords];
    uint32_t tx_chain_mask, rx_chain_mask;
} WcnM4bInput;
extern const WcnM4bStep WcnM4bSequence[WcnM4bSteps];

/* Body (WMI: command header + TLVs; HTT: message) of step index; 0 on a bad index, input or capacity. */
size_t WcnM4bBody(unsigned index, const WcnM4bInput *in, uint8_t *out, size_t capacity);
unsigned WcnChainCount(uint32_t mask); /* qwz_get_num_chains: popcount */

size_t WcnWmiPdevSetParamBody(uint8_t *out, uint32_t param, uint32_t value);
size_t WcnWmiDfsPhyerrBody(uint8_t *out);
size_t WcnHttPpduStatsBody(uint8_t *out, unsigned mac);
size_t WcnWmiScanChanListBody(uint8_t *out, size_t capacity);
/* MHz of world channel i (0 .. WcnWorldChannels-1) as sent in SCAN_CHAN_LIST; 0 past the end. */
uint32_t WcnWorldChannelMhz(unsigned i);
size_t WcnWmiLroBody(uint8_t *out, const uint32_t seeds[WcnLroSeedWords]);
#endif

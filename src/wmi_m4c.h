#ifndef WCN_WMI_M4C_H
#define WCN_WMI_M4C_H
#include <stddef.h>
#include <stdint.h>
#include "wmi_tags.h"

/* M4c: qwz_mac_op_add_interface (qwz.c:22123-22344) for one STA vdev, steps 14-17 of the plan.
   Layouts and constants: build/ref-layout-m4c-0.7.0.31.md (qwz = ath12k; WMI_HOST_WLAN_*_CAP and
   WMI_HOST_VDEV_FLAGS_NON_MBSSID_AP exist only in qwzreg.h). */
enum {
    WcnM4cVdev = 0,          /* ffs(free_vdev_map) - 1 of the first vdev, qwz.c:22182 */
    WcnM4cPdev = 0,          /* single_pdev_only, qwz.c:9906 */
    WcnM4cTxPower = 40,      /* arvif->txpower, qwz.c:22329 */
    WcnM4cRtsThreshold = 2312, /* ic_rtsthreshold = IEEE80211_RTS_MAX = IEEE80211_MAX_LEN (net80211) */
    WcnM4cVdevCreateBytes = 88,
    WcnM4cSteps = 11
};

typedef struct {
    uint8_t mac[6];                  /* WMI READY mac_addr (ic_myaddr) */
    uint32_t supported_bands;        /* pdev->cap.supported_bands */
    uint32_t tx_chain_mask, rx_chain_mask; /* sent by set_antenna in M4b */
    uint32_t hw_min_tx_power, hw_max_tx_power; /* SERVICE_READY */
    int mbss_in_vdev_start;          /* WMI_TLV_SERVICE_MBSS_PARAM_IN_VDEV_START_SUPPORT */
} WcnM4cInput;

typedef struct {
    const char *name;
} WcnM4cStep;
extern const WcnM4cStep WcnM4cSequence[WcnM4cSteps];

/* Steps sent for this input (TXPOWER only for supported bands, qwz.c:21597-21611). */
unsigned WcnM4cPlan(const WcnM4cInput *, uint8_t plan[WcnM4cSteps]);
/* Body (WMI command header + TLVs) of step index; 0 for a bad index, input or capacity. */
size_t WcnM4cBody(unsigned index, const WcnM4cInput *, uint8_t *out, size_t capacity);
/* MIN(MAX(min, 40), max) * 2 (qwz_mac_txpower_recalc); 0 if the SERVICE_READY range is unusable. */
uint32_t WcnM4cTxPowerValue(const WcnM4cInput *);
uint32_t WcnM4cNss(const WcnM4cInput *);
#endif

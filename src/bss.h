#ifndef WCN7850_BSS_H
#define WCN7850_BSS_H
#include "wcn.h"

typedef struct {
    uint8_t bssid[6];
    uint64_t timestamp;
    uint16_t beacon_interval, capability;
    WcnSpan ssid, information_elements;
} WcnBss;

/* One complete, unfragmented 802.11 beacon/probe response from firmware.
   The caller strips RX descriptors and FCS before calling.
   SSID and IE views borrow the input frame for its lifetime. */
WcnResult WcnDecodeBss(WcnSpan frame, WcnBss *out);
#endif

#ifndef WCN_TX_M5C3_H
#define WCN_TX_M5C3_H
#include <stddef.h>
#include <stdint.h>

/* M5c3 step 3: frames of Windows on TCL data ring 0.
   Ethernet II -> native wifi as the DISCOVER of 0.7.0.40: 802.11 data header without QoS (qwz_dp_tx_encap_nwifi),
   to DS, addr1 BSSID, addr2 STA, addr3 DA, then RFC 1042 LLC/SNAP. */
enum {
    WcnTxSlots = 511,                    /* TCL 512 minus one. Cookie 0 remains invalid. */
    WcnTxReserve = 4,
    WcnTxDataSlots = WcnTxSlots - WcnTxReserve,
    WcnTxWaitMax = 1024,
    WcnTxSlotBytes = 2048,
    WcnTxBlockBytes = WcnTxSlots * WcnTxSlotBytes,
    WcnTxNwifiHeader = 24 + 8,
    WcnTxFwMecNotify = 5                 /* HAL_WBM_REL_HTT_TX_COMP_STATUS_MEC_NOTIFY: not a buffer of ours */
};

/* Length of the native wifi frame, or 0: not 14..1514 bytes, source not mac, length instead of an ethertype. */
size_t WcnEthToNwifi(const uint8_t *eth, size_t bytes, const uint8_t bssid[6], const uint8_t mac[6],
                     uint8_t *out, size_t capacity);

/* M6 step 4, WPA2 network: sets the Protected bit of a frame of WcnEthToNwifi. The card encrypts it; no room is left for
   the CCMP header (net80211 and mac80211 do the same for native wifi). 0 = EAPOL, which Windows must not send here. */
int WcnTxProtect(uint8_t *nwifi);

/* Slots: free -> taken (being filled) -> pending -> in flight -> free. The caller serializes the calls. */
enum { WcnTxFree, WcnTxTaken, WcnTxPending, WcnTxInFlight };
typedef struct {
    uint8_t state[WcnTxSlots + 1], kind[WcnTxSlots + 1];
    uint16_t bytes[WcnTxSlots + 1], eth_bytes[WcnTxSlots + 1];
    uint64_t sent_ms[WcnTxSlots + 1];
    uint16_t free_list[WcnTxSlots], pending_list[WcnTxSlots];
    unsigned free_head, free_count, pending_head, pending_count, in_flight;
} WcnTxQueue;

/* Kept in nonpaged adapter memory. No NDIS data or pointers in DMA. */
typedef struct {
    void *list;
    uint64_t since;
    unsigned buffers;
} WcnTxWait;
typedef struct {
    uint64_t queued, wait_max_ms, reserve_used, full, oversize;
    unsigned depth, maximum, head;
    WcnTxWait fifo[WcnTxWaitMax];
} WcnTxBacklog;

void WcnTxQueueInit(WcnTxQueue *q);
unsigned WcnTxTake(WcnTxQueue *q);                /* slot or 0 = none free */
void WcnTxGiveBack(WcnTxQueue *q, unsigned slot); /* taken, not used */
void WcnTxPut(WcnTxQueue *q, unsigned slot, unsigned bytes, unsigned eth_bytes, unsigned kind);
unsigned WcnTxNext(WcnTxQueue *q, uint64_t now_ms); /* pending -> in flight, in order; slot or 0 */
/* Completion: cookie as in the WBM entry (20 bits), paddr of the entry against the block at base.
   Returns the slot, free again, or 0 = not a frame of ours that is in flight. */
unsigned WcnTxDone(WcnTxQueue *q, uint32_t cookie, uint64_t paddr, uint32_t base);
/* Slot that has been in flight longest, 0 = none. */
unsigned WcnTxOldest(const WcnTxQueue *q);
#endif

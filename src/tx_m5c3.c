#include "tx_m5c3.h"
#include <string.h>

size_t WcnEthToNwifi(const uint8_t *eth, size_t bytes, const uint8_t bssid[6], const uint8_t mac[6],
                     uint8_t *out, size_t capacity)
{
    static const uint8_t snap[6] = {0xAA, 0xAA, 3, 0, 0, 0};
    size_t body;
    if (!eth || !out || bytes < 14 || bytes > 1514) return 0;
    body = bytes - 14;
    if (WcnTxNwifiHeader + body > capacity || memcmp(eth + 6, mac, 6) || eth[12] < 6) return 0;
    memset(out, 0, 24);                  /* duration and sequence: by the card */
    out[0] = 0x08;
    out[1] = 0x01;
    memcpy(out + 4, bssid, 6);
    memcpy(out + 10, mac, 6);
    memcpy(out + 16, eth, 6);
    memcpy(out + 24, snap, 6);
    memcpy(out + 30, eth + 12, 2 + body); /* ethertype and payload */
    return WcnTxNwifiHeader + body;
}

int WcnTxProtect(uint8_t *nwifi)
{
    if (nwifi[30] == 0x88 && nwifi[31] == 0x8E) return 0;
    nwifi[1] |= 0x40;
    return 1;
}

void WcnTxQueueInit(WcnTxQueue *q)
{
    memset(q, 0, sizeof(*q));
    for (unsigned i = 0; i < WcnTxSlots; ++i) q->free_list[i] = (uint16_t)(i + 1);
    q->free_count = WcnTxSlots;
}

static void Release(WcnTxQueue *q, unsigned slot)
{
    q->state[slot] = WcnTxFree;
    q->free_list[(q->free_head + q->free_count++) % WcnTxSlots] = (uint16_t)slot;
}

unsigned WcnTxTake(WcnTxQueue *q)
{
    unsigned slot;
    if (!q->free_count) return 0;
    slot = q->free_list[q->free_head];
    q->free_head = (q->free_head + 1) % WcnTxSlots;
    --q->free_count;
    q->state[slot] = WcnTxTaken;
    return slot;
}

void WcnTxGiveBack(WcnTxQueue *q, unsigned slot)
{
    if (slot && slot <= WcnTxSlots && q->state[slot] == WcnTxTaken) Release(q, slot);
}

void WcnTxPut(WcnTxQueue *q, unsigned slot, unsigned bytes, unsigned eth_bytes, unsigned kind)
{
    if (!slot || slot > WcnTxSlots || q->state[slot] != WcnTxTaken) return;
    q->state[slot] = WcnTxPending;
    q->bytes[slot] = (uint16_t)bytes;
    q->eth_bytes[slot] = (uint16_t)eth_bytes;
    q->kind[slot] = (uint8_t)kind;
    q->pending_list[(q->pending_head + q->pending_count++) % WcnTxSlots] = (uint16_t)slot;
}

unsigned WcnTxNext(WcnTxQueue *q, uint64_t now_ms)
{
    unsigned slot;
    if (!q->pending_count) return 0;
    slot = q->pending_list[q->pending_head];
    q->pending_head = (q->pending_head + 1) % WcnTxSlots;
    --q->pending_count;
    q->state[slot] = WcnTxInFlight;
    q->sent_ms[slot] = now_ms;
    ++q->in_flight;
    return slot;
}

unsigned WcnTxDone(WcnTxQueue *q, uint32_t cookie, uint64_t paddr, uint32_t base)
{
    /* DP_TX_DESC_ID: mac id 1:0, msdu id 18:2, pool id 20:19; mac and pool are 0 */
    unsigned slot = cookie >> 2;
    if ((cookie & 3) || !slot || slot > WcnTxSlots || q->state[slot] != WcnTxInFlight ||
        paddr != (uint64_t)base + (uint64_t)(slot - 1) * WcnTxSlotBytes) return 0;
    --q->in_flight;
    Release(q, slot);
    return slot;
}

unsigned WcnTxOldest(const WcnTxQueue *q)
{
    unsigned best = 0;
    if (!q->in_flight) return 0;
    for (unsigned i = 1; i <= WcnTxSlots; ++i)
        if (q->state[i] == WcnTxInFlight && (!best || q->sent_ms[i] < q->sent_ms[best])) best = i;
    return best;
}

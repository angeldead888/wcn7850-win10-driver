/* Compile the actual miniport REO submission/poll/consume functions.
   Mock the device, clock and tracing only. No MMIO or kernel dependency. */
#include <stdio.h>
#include <string.h>
#include "../src/reo_cmd.h"
#include "../src/wmi_m5a2.h"
typedef int BOOLEAN, WcnM5c;
typedef struct { int64_t QuadPart; } LARGE_INTEGER;
enum { FALSE, TRUE, M7RingReoCmd = 0, M7RingReoStatus, M7RegReoCmdHp, M7RegReoStatusTp,
       M7ReoPolls = 5, M7ReoPollMs = 1 };
typedef struct { unsigned entries, words; } WcnDpRingSpec;
static const WcnDpRingSpec DpRings[] = {
    { WcnReoCmdEntries, WcnReoCmdWords }, { WcnReoStatusEntries, WcnReoStatusWords }
};
typedef struct {
    uint8_t *ring_cpu[2], *reo_cpu;
    unsigned reo_cmd_hp, reo_status_tp, reo_last_expected, reo_dma, reo_hp_bad, reo_turns;
    unsigned reo_status_taken, reo_status_seen, reo_raw_logged, reo_qs_ok, reo_qs_mpdu, reo_qs_msdu;
    uint64_t reo_qs_pn[2];
    WcnReoPending reo_pending;
} WcnM3bDma;
typedef struct { WcnM3bDma m3b_dma; } WcnM2;
typedef struct { WcnM3bDma *dma; unsigned reverse, duplicate; } WcnCeMmio;
static unsigned head[2], waits, writes;
static uint32_t commands[WcnReoCmdEntries][WcnReoCmdWords], replies[WcnReoStatusEntries][WcnReoStatusWords];
static uint32_t FieldValue(uint32_t mask, uint32_t value)
{
    return (value * (mask & (~mask + 1u))) & mask;
}
static int CeWrite(WcnCeMmio *io, unsigned reg, uint32_t value)
{
    WcnReoPending *p = &io->dma->reo_pending;
    if (reg == M7RegReoStatusTp) return value < WcnReoStatusEntries * WcnReoStatusWords;
    ++writes;
    head[M7RingReoCmd] = value;
    for (unsigned i = 0; i < p->count; ++i) {
        uint32_t *entry = replies[head[1] / WcnReoStatusWords];
        entry[0] = FieldValue(WCN_HAL_SRNG_TLV_HDR_TAG, WCN_HAL_REO_UPDATE_RX_REO_QUEUE_STATUS) |
                   FieldValue(WCN_HAL_SRNG_TLV_HDR_LEN, WCN_SIZEOF_hal_reo_get_queue_stats_status);
        entry[WCN_SIZEOF_hal_tlv_64_hdr / 4] = p->num[io->duplicate ? 0 : io->reverse ? p->count - i - 1 : i];
        head[1] = (head[1] + WcnReoStatusWords) % (WcnReoStatusEntries * WcnReoStatusWords);
    }
    return 1;
}
#define M5cHead(d,r) head[r]
#define TraceLoggingWrite(...) ((void)c)
#define KeMemoryBarrier() ((void)0)
#define QpcMicroseconds() ((uint64_t)waits)
#define KeDelayExecutionThread(mode,alert,p) do { (void)(p)->QuadPart; ++waits; } while (0)
#define M7ReoStatusRaw(d,h,p) ((void)(p))
#define M7ReoProbe(io,s,p) ((s)->m3b_dma.reo_last_expected = head[1] == (s)->m3b_dma.reo_status_tp)
#include "batch.inc"
static int scenario(unsigned first, unsigned n, unsigned reverse, unsigned duplicate)
{
    WcnM2 state = {0};
    WcnM3bDma *d = &state.m3b_dma;
    WcnCeMmio io = {d, reverse, duplicate};
    M7ReoJob jobs[4] = {0};
    unsigned ok, us;
    const char *result;
    d->reo_last_expected = 1;
    d->ring_cpu[0] = d->reo_cpu = (uint8_t *)commands;
    d->ring_cpu[1] = (uint8_t *)replies;
    d->reo_dma = 0x100000;
    head[0] = d->reo_cmd_hp = (WcnReoCmdEntries - 1) * WcnReoCmdWords;
    head[1] = d->reo_status_tp = first * WcnReoStatusWords;
    waits = writes = 0;
    for (unsigned i = 0; i < WcnReoCmdEntries; ++i) commands[i][WCN_SIZEOF_hal_tlv_64_hdr / 4] = i + 1;
    for (unsigned i = 0; i < n; ++i) { jobs[i].kind = WcnReoUpdatePn; jobs[i].tid = i; }
    result = M7ReoBatch(&io, &state, NULL, jobs, n, "test", &ok, &us);
    if (duplicate) return strcmp(result, "ReoUnexpected") != 0 || ok != 1 || !d->reo_pending.count;
    if (!strcmp(result, "Success") && ok == n && !waits && d->reo_status_tp == head[1] &&
        !d->reo_pending.count && d->reo_turns == (first+n)/WcnReoStatusEntries &&
        (first+n < WcnReoStatusEntries || writes > 1 || n == 1)) return 0;
    printf("FAIL first=%u n=%u reverse=%u result=%s ok=%u waits=%u\n",first,n,reverse,result,ok,waits);
    return 1;
}
int main(void)
{
    int errors = scenario(WcnReoStatusEntries - 2, 2, 0, 0);
    errors += scenario(WcnReoStatusEntries - 1, 1, 0, 0);
    errors += scenario(WcnReoStatusEntries - 2, 4, 0, 0);
    errors += scenario(0, 4, 1, 0);
    errors += scenario(0, 2, 0, 1);
    if (!errors) puts("h2-batch: PASS");
    return errors != 0;
}

#include "mhi_host_windows.h"

enum {
    MhiConfig = 0x10, MhiControl = 0x38, MhiStatus = 0x48,
    MhiReset = 1u << 1, MhiReady = 1u, MhiSysErr = 1u << 2,
    MhiStateMask = 0xff00u, MhiStateReady = 1u << 8, MhiStateM0 = 2u << 8
};

NTSTATUS WcnCreateHost(WcnHostController *c, WDFDMAENABLER e, ULONG ctrl, ULONG data)
{
    WcnMappedBuffer mapping;
    WDFCOMMONBUFFER memory;
    NTSTATUS status;
    if (!c || !e || c->memory) return STATUS_INVALID_PARAMETER;
    status=WdfCommonBufferCreate(e,WCN_HOST_BYTES,WDF_NO_OBJECT_ATTRIBUTES,&memory);
    if (!NT_SUCCESS(status)) return status;
    mapping.cpu=WdfCommonBufferGetAlignedVirtualAddress(memory);
    mapping.capacity=WCN_HOST_BYTES;
    mapping.device_address=(uint64_t)WdfCommonBufferGetAlignedLogicalAddress(memory).QuadPart;
    if (WcnHostInit(&c->host,mapping,ctrl,data)!=WcnOk) {
        WdfObjectDelete(memory);
        return STATUS_DEVICE_DATA_ERROR;
    }
    c->memory=memory;
    return STATUS_SUCCESS;
}
void WcnDestroyStoppedHost(WcnHostController *c)
{
    if (c && c->memory) {
        WdfObjectDelete(c->memory);
        RtlZeroMemory(c,sizeof(*c));
    }
}
static void Write32(WcnBootMmio *m, ULONG off, ULONG value)
{
    (void)WcnMmioWrite(m, WcnMmioSiteHostDoorbell, off, value);
}
static void WritePair(WcnBootMmio *m, ULONG low, uint64_t v)
{
    Write32(m,low+4,(ULONG)(v>>32));
    Write32(m,low,(ULONG)v);
}
static int Overlap(uint64_t a, size_t an, uint64_t b, size_t bn)
{
    return a<b+bn && b<a+an;
}
WcnBootResult WcnMhiStartupTick(WcnHostController *c, WcnBootMmio *m, size_t length,
                                uint64_t *phase_start, uint64_t now, uint32_t timeout_ms)
{
    ULONG ctrl, state, cfg, db;
    if (!c || !c->host.cpu || !m || !m->bar || length<0xb4 || !phase_start ||
        !timeout_ms || now<*phase_start)
        return WcnBadInput;
    if (now-*phase_start>=timeout_ms) return WcnTimedOut;
    ctrl=WcnMmioRead(m,MhiControl);
    state=WcnMmioRead(m,MhiStatus);
    if (ctrl==UINT32_MAX || state==UINT32_MAX || (state&MhiSysErr)) return WcnIoFailed;
    if (ctrl & MhiReset)
        return c->reset_cleared ? WcnIoFailed : WcnProgress;
    if (!c->reset_cleared) {
        c->reset_cleared=1;
        *phase_start=now;
    }
    if (c->requested_m0) {
        c->observed_m0=(state&MhiStateMask)==MhiStateM0;
        return c->observed_m0 ? WcnComplete : WcnProgress;
    }
    if (!(state&MhiReady)) return WcnProgress;
    if ((state&MhiStateMask) != 0 && (state&MhiStateMask) != MhiStateReady)
        return WcnIoFailed;
    db=WcnMmioRead(m,0x20); /* ERDBOFF */
    cfg=WcnMmioRead(m,MhiConfig);
    if (cfg==UINT32_MAX || (db&7u) || db<0xb4 || db>length-16 ||
        db>UINT32_MAX-16 || Overlap(db,16,m->base[0],0xc8) ||
        Overlap(db,16,m->base[1],0x7c))
        return WcnIoFailed;
    if (WcnHostPrime(&c->host)!=WcnOk) return WcnBadInput;
    KeMemoryBarrier();
    c->published=1;
    WritePair(m,0x58,WcnChannelContext(&c->host));
    WritePair(m,0x60,WcnEventContext(&c->host));
    WritePair(m,0x68,WcnCommandContext(&c->host));
    /* IPCR rings and payloads are separate checked 32-bit common buffers. */
    WritePair(m,0x80,c->ipcr_dma32 ? 0 : c->host.dma);
    WritePair(m,0x88,c->ipcr_dma32 ? UINT32_MAX : c->host.dma+WCN_HOST_ARENA_BYTES-1);
    WritePair(m,0x98,c->ipcr_dma32 ? 0 : c->host.dma);
    WritePair(m,0xa0,c->ipcr_dma32 ? UINT32_MAX : c->host.dma+WCN_HOST_ARENA_BYTES-1);
    Write32(m,MhiConfig,(cfg&0xffffu)|(2u<<16));
    WritePair(m,db,WcnEventDoorbell(&c->host,0));
    WritePair(m,db+8,WcnEventDoorbell(&c->host,1));
    Write32(m,MhiControl,(ctrl&~MhiStateMask)|MhiStateM0);
    c->requested_m0=1;
    *phase_start=now;
    c->event_db=db;
    return WcnProgress;
}
WcnBootResult WcnHostBootTick(WcnHostController *c, WcnBootMmio *m, size_t len,
                             WcnBoot *s, uint64_t now, int cancelled)
{
    WcnBootResult result = WcnProgress;
    ULONG state;
    if (!c || !c->memory || !m || !s) return WcnBadInput;
    if (cancelled || s->stage==WcnBootFailed || s->stage==WcnBootComplete ||
        s->stage==WcnBootIdle || now<s->stage_start ||
        now-s->stage_start>=s->timeout_ms)
        return WcnBootTick(s,&m->io,now,c->observed_m0,cancelled);
    if (!m->bar || len<0xb4) return WcnBadInput;
    state=WcnMmioRead(m,MhiStatus);
    if (state==UINT32_MAX || (state&MhiSysErr))
        result=WcnIoFailed;
    else if (s->stage==WcnWaitSbl) {
        result=WcnMhiStartupTick(c,m,len,&s->stage_start,now,s->timeout_ms);
        if (result==WcnComplete) result=WcnProgress;
    }
    if (result!=WcnProgress) {
        s->failure_stage=s->stage;
        s->stage=WcnBootFailed;
        return s->result=result;
    }
    return WcnBootTick(s,&m->io,now,c->observed_m0,cancelled);
}

WcnBootResult WcnMhiRequestShutdown(WcnMhiShutdown *stop, WcnBootMmio *m, size_t length)
{
    if (!stop || stop->requested || !m || !m->bar || length<0xb4) return WcnBadInput;
    stop->control=WcnMmioRead(m,MhiControl);
    stop->status=WcnMmioRead(m,MhiStatus);
    if (stop->control==UINT32_MAX || stop->status==UINT32_MAX) return WcnIoFailed;
    stop->initial_state=stop->status&MhiStateMask;
    if (stop->control&MhiReset) return WcnIoFailed;
    Write32(m,MhiControl,stop->control|MhiReset);
    stop->requested=1;
    return WcnProgress;
}

WcnBootResult WcnMhiShutdownTick(WcnMhiShutdown *stop, WcnBootMmio *m,
                                 int removed, int timed_out)
{
    ULONG state;
    if (removed) return WcnCancelled;
    if (timed_out) return WcnTimedOut;
    if (!stop || !stop->requested || !m || !m->bar) return WcnBadInput;
    stop->control=WcnMmioRead(m,MhiControl);
    stop->status=WcnMmioRead(m,MhiStatus);
    if (stop->control==UINT32_MAX || stop->status==UINT32_MAX) return WcnIoFailed;
    if (stop->control&MhiReset) {
        stop->saw_reset=1;
        return WcnProgress;
    }
    state=stop->status&MhiStateMask;
    /* A stale READY/RESET state alone cannot acknowledge a new reset. */
    if (!(stop->status&MhiSysErr) && (state==0 || state==MhiStateReady) &&
        (stop->saw_reset || state!=stop->initial_state))
        return WcnComplete;
    return WcnProgress;
}

static uint64_t ReadEventProducer(const WcnHost *host, unsigned ring)
{
    volatile ULONG *rp;
    uint64_t base;
    ULONG low, high;
    base=WcnEventContext(host)-host->dma;
    rp=(volatile ULONG *)(host->cpu+(size_t)base+44u*ring+28u);
    /* Each ring fits within a single 4-GiB region and both words are
       4-byte aligned. The producer's high word is constant for this ring. */
    low=rp[0];
    high=rp[1];
    KeMemoryBarrier();
    return ((uint64_t)high<<32)|low;
}

WcnResult WcnReadPendingHostEvent(WcnHost *cursor, unsigned ring, WcnEvent *out)
{
    if (!cursor || !cursor->primed || ring>1 || !out) return WcnInvalid;
    return WcnReadPendingEvent(cursor,ring,ReadEventProducer(cursor,ring),out);
}

WcnResult WcnPollHostEvent(WcnHostController *c, WcnBootMmio *m, unsigned ring, WcnEvent *out)
{
    WcnResult result;
    if (!c || !m || !m->bar || !c->observed_m0 || ring>1 || !out) return WcnInvalid;
    result=WcnTakeEvent(&c->host,ring,ReadEventProducer(&c->host,ring),out);
    if (result==WcnOk) {
        KeMemoryBarrier();
        WritePair(m,c->event_db+8u*ring,WcnEventDoorbell(&c->host,ring));
    }
    return result;
}

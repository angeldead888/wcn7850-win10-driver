#include "../src/boot_dma_windows.h"
#include <assert.h>
#include <stdio.h>
#include "../src/mhi_host_windows.h"

static int attempt, fail_at, live;
static void *host_buffer;
static void *Allocate(size_t n)
{
    void *p;
    if (++attempt == fail_at)
        return NULL;
    p = calloc(1, n);
    assert(p);
    ++live;
    return p;
}
void *ExAllocatePool2(unsigned flags, size_t n, unsigned tag)
{
    (void)flags; (void)tag;
    return Allocate(n);
}
void ExFreePoolWithTag(void *p, unsigned tag)
{
    (void)tag; assert(p && live > 0);
    free(p);
    --live;
}
int WdfCommonBufferCreate(void *e, size_t n, void *attrs, void **out)
{
    assert(e && !attrs);
    *out = Allocate(n);
    if (n == WCN_HOST_BYTES) host_buffer = *out;
    return *out ? 0 : STATUS_INSUFFICIENT_RESOURCES;
}
void WdfObjectDelete(void *p)
{
    if (p == host_buffer) host_buffer = NULL;
    ExFreePoolWithTag(p, 0);
}
void *WdfCommonBufferGetAlignedVirtualAddress(void *p) { return p; }
MOCK_ADDRESS WdfCommonBufferGetAlignedLogicalAddress(void *p)
{
    /* The MHI arena is constrained to 32-bit DMA. The BHI model dereferences
       its synthetic firmware addresses, so those still point into host RAM. */
    MOCK_ADDRESS a;
    a.QuadPart = p == host_buffer ? 0x100000 : (int64_t)(uintptr_t)p;
    return a;
}
static void CheckMhiShutdown(void)
{
    ULONG regs[512] = {0};
    WcnBootMmio mmio;
    WcnMhiShutdown stop = {0};
    regs[0x28/4] = 0x200;
    regs[0x2c/4] = 0x400;
    assert(WcnBindBootMmio(&mmio, (UCHAR *)regs, sizeof(regs)) == 0);

    /* A D0 exit from M0: hardware clears RESET and transitions to READY. */
    regs[0x38/4] = regs[0x48/4] = 0x200;
    assert(WcnMhiRequestShutdown(&stop,&mmio,sizeof(regs)) == WcnProgress);
    assert(regs[0x38/4] == 0x202);
    assert(WcnMhiShutdownTick(&stop,&mmio,0,0) == WcnProgress && stop.saw_reset);
    assert(!WcnMhiMessageEnabled(0,0)); /* Late ISR must not queue work. */
    regs[0x38/4] = 0;
    regs[0x48/4] = 0x101;
    assert(WcnMhiShutdownTick(&stop,&mmio,0,0) == WcnComplete);

    /* Error before M0: stale READY is not an acknowledgement. */
    memset(&stop,0,sizeof(stop));
    assert(WcnMhiRequestShutdown(&stop,&mmio,sizeof(regs)) == WcnProgress);
    regs[0x38/4] = 0;
    assert(WcnMhiShutdownTick(&stop,&mmio,0,0) == WcnProgress);
    assert(WcnMhiShutdownTick(&stop,&mmio,0,1) == WcnTimedOut);

    /* SYSERR with RESET cleared still requires a valid stopped state. */
    memset(&stop,0,sizeof(stop));
    regs[0x48/4] = 4;
    assert(WcnMhiRequestShutdown(&stop,&mmio,sizeof(regs)) == WcnProgress);
    assert(WcnMhiShutdownTick(&stop,&mmio,0,0) == WcnProgress);
    regs[0x38/4] = 0;
    assert(WcnMhiShutdownTick(&stop,&mmio,0,0) == WcnProgress);
    assert(WcnMhiShutdownTick(&stop,&mmio,1,0) == WcnCancelled);
    regs[0x48/4] = UINT32_MAX;
    assert(WcnMhiShutdownTick(&stop,&mmio,0,0) == WcnIoFailed);
    memset(&stop,0,sizeof(stop));
    assert(WcnMhiRequestShutdown(&stop,&mmio,sizeof(regs)) == WcnIoFailed);
    assert(regs[0x38/4] == 0);
}

int main(int argc, char **argv)
{
    static uint8_t bytes[6103104];
    WcnSpan fw = {bytes, sizeof(bytes)};
    WcnBootDma *boot = NULL;
    WcnBoot session;
    size_t size;
    uint64_t address;
    CheckMhiShutdown();
    if (argc == 2) {
        FILE *input = fopen(argv[1], "rb");
        assert(input && fread(bytes, 1, sizeof(bytes), input) == sizeof(bytes));
        assert(fgetc(input) == EOF && !ferror(input));
        fclose(input);
    }
    for (fail_at = 1; fail_at <= 15; ++fail_at) {
        attempt = 0;
        assert(WcnCreateBootDma(bytes, fw, &boot) == STATUS_INSUFFICIENT_RESOURCES);
        assert(!boot && !live);
    }
    attempt = fail_at = 0;
    assert(WcnCreateBootDma(bytes, fw, &boot) == 0 && live == 14);
    WcnGetBootVector(boot, &address, &size);
    assert(address && size == 192);
    assert(WcnBootFromDma(boot, &session, 11, 12, 0, 1000) == WcnProgress);
    assert(session.image.first_size == WCN_BHI_PREFIX_SIZE);
    assert(session.image.vector_address == address && session.image.vector_size == 192);
    if (argc == 2) {
        ULONG regs[512] = {0};
        WcnBootMmio mmio;
        WcnHostController ctl={0};
        assert(WcnCreateHost(&ctl,bytes,1,2)==0);
        regs[0x20/4]=0x600;
        uint64_t addr, length;
        size_t pos = 0;
        regs[0x28/4] = 0x200;
        regs[0x2c/4] = 0x400;
        assert(WcnBindBootMmio(&mmio, (UCHAR *)regs, sizeof(regs)) == 0);
        {
            uint64_t phase_start = 0;
            WcnEvent event = {0, 0xff000000, 0x00200000};
            regs[0x48/4] = 0x201;
            assert(WcnMhiStartupTick(&ctl,&mmio,sizeof(regs),&phase_start,1,1000)==WcnIoFailed);
            assert(!ctl.published && !regs[0x58/4]);
            regs[0x48/4] = 0;
            ctl.reset_cleared = 0;
            assert(WcnMhiControlEventIsSysErr(&event));
            event.data = 0x02000000;
            assert(!WcnMhiControlEventIsSysErr(&event));
        }
        assert(WcnHostBootTick(&ctl,&mmio,sizeof(regs),&session,1,0) == WcnProgress);
        addr = ((uint64_t)regs[0x20c/4] << 32) | regs[0x208/4];
        assert(regs[0x210/4] == WCN_BHI_PREFIX_SIZE &&
               !memcmp((void *)(uintptr_t)addr, bytes, WCN_BHI_PREFIX_SIZE));
        regs[0x22c/4] = 0x80000000;
        assert(WcnHostBootTick(&ctl,&mmio,sizeof(regs),&session,2,0) == WcnProgress);
        regs[0x228/4] = 1;
        regs[0x38/4] = 2;
        regs[0x48/4] = 1;
        assert(WcnHostBootTick(&ctl,&mmio,sizeof(regs),&session,3,0)==WcnProgress);
        assert(!ctl.reset_cleared && !ctl.requested_m0 && !regs[0x43c/4]);
        regs[0x38/4]=0;
        regs[0x48/4]=0;
        assert(WcnHostBootTick(&ctl,&mmio,sizeof(regs),&session,4,0)==WcnProgress);
        assert(ctl.reset_cleared && !ctl.requested_m0 && session.stage_start==4);
        regs[0x48/4]=1;
        ctl.ipcr_dma32 = 1;
        assert(WcnHostBootTick(&ctl,&mmio,sizeof(regs),&session,4,0)==WcnProgress);
        assert(ctl.requested_m0 && !ctl.observed_m0 && !regs[0x43c/4]);
        assert(regs[0x38/4]==0x200 && regs[0x10/4]==0x20000);
        assert(regs[0x58/4]==(ULONG)WcnChannelContext(&ctl.host));
        assert(regs[0x60/4]==(ULONG)WcnEventContext(&ctl.host));
        assert(regs[0x68/4]==(ULONG)WcnCommandContext(&ctl.host));
        assert(regs[0x80/4]==0 && regs[0x84/4]==0 &&
               regs[0x88/4]==UINT32_MAX && regs[0x8c/4]==0);
        assert(regs[0x98/4]==0 && regs[0x9c/4]==0 &&
               regs[0xa0/4]==UINT32_MAX && regs[0xa4/4]==0);
        regs[0x48/4]=0x200;
        assert(WcnHostBootTick(&ctl,&mmio,sizeof(regs),&session,5,0)==WcnProgress);
        assert(ctl.observed_m0 && regs[0x43c/4]==12);
        WcnEvent event;
        uint64_t producer=ctl.host.dma+4096+16;
        uint8_t *evctx=ctl.host.cpu+(WcnEventContext(&ctl.host)-ctl.host.dma);
        assert(WcnPollHostEvent(&ctl,&mmio,0,&event)==WcnMissing);
        ctl.host.cpu[4096+14]=0x40; /* simulated EE event */
        memcpy(evctx+28,&producer,8);
        {
            WcnHost cursor = ctl.host;
            uint64_t data_producer = ctl.host.dma + 16;
            uint8_t before[16], after[16];
            memcpy(evctx + 44 + 28, &data_producer, 8);
            ctl.host.cpu[14] = 0x22; /* simulated data-ring completion */
            memcpy(before, evctx + 36, 8);
            memcpy(before + 8, evctx + 44 + 36, 8);
            assert(WcnReadPendingHostEvent(&cursor,0,&event)==WcnOk && event.control==0x400000);
            assert(WcnReadPendingHostEvent(&cursor,1,&event)==WcnOk && event.control==0x220000);
            assert(WcnReadPendingHostEvent(&cursor,0,&event)==WcnMissing);
            assert(WcnReadPendingHostEvent(&cursor,1,&event)==WcnMissing);
            memcpy(after, evctx + 36, 8);
            memcpy(after + 8, evctx + 44 + 36, 8);
            assert(!memcmp(before, after, sizeof(before)));
            assert(ctl.host.read_slot[0]==0 && ctl.host.read_slot[1]==0);
        }
        assert(WcnPollHostEvent(&ctl,&mmio,0,&event)==WcnOk && event.control==0x400000);
        assert(WcnPollHostEvent(&ctl,&mmio,0,&event)==WcnMissing);
        producer++;
        memcpy(evctx+28,&producer,8);
        assert(WcnPollHostEvent(&ctl,&mmio,0,&event)==WcnInvalid);
        addr = ((uint64_t)regs[0x430/4] << 32) | regs[0x42c/4];
        assert(addr == address && regs[0x434/4] == size);
        const uint8_t *table = (const uint8_t *)(uintptr_t)addr;
        for (size_t i = 0; i < size; i += 16) {
            memcpy(&addr, table+i, 8);
            memcpy(&length, table+i+8, 8);
            assert(length > 0 && length <= sizeof(bytes)-pos);
            assert(!memcmp((const void *)(uintptr_t)addr, bytes+pos, (size_t)length));
            pos += (size_t)length;
        }
        assert(pos == sizeof(bytes));
        regs[0x444/4] = 0x8000000c;
        assert(WcnHostBootTick(&ctl,&mmio,sizeof(regs),&session,6,0) == WcnProgress);
        regs[0x228/4] = 2;
        assert(WcnHostBootTick(&ctl,&mmio,sizeof(regs),&session,7,0)==WcnComplete);
        assert(WcnBootFromDma(boot, &session, 13, 14, 8, 1000)==WcnProgress);
        regs[0x48/4]=4;
        regs[0x218/4]=0;
        assert(WcnHostBootTick(&ctl,&mmio,sizeof(regs),&session,9,0)==WcnIoFailed);
        assert(regs[0x218/4]==0);
        WcnDestroyStoppedHost(&ctl);
    }
    assert(WcnCreateBootDma(bytes, fw, &boot) == STATUS_INVALID_DEVICE_STATE);
    WcnReleaseBootDma(&boot);
    WcnReleaseBootDma(&boot);
    assert(!boot && !live);
    memcpy(bytes + WCN_BHI_PREFIX_SIZE, "\x7f" "ELF", 4);
#if WCN_BHI_PREFIX_SIZE == WCN_BOOT_SEGMENT_SIZE
    assert(WcnCreateBootDma(bytes, fw, &boot) == 0);
    assert(WcnBootFromDma(boot, &session, 11, 12, 0, 1000) == WcnProgress);
    assert(session.image.vector_size == 176);
    const uint8_t *desc = (const uint8_t *)(uintptr_t)session.image.vector_address;
    uint64_t second_segment;
    memcpy(&second_segment, desc, 8);
    assert(memcmp((const void *)(uintptr_t)second_segment, "\x7f" "ELF", 4) == 0);
    WcnReleaseBootDma(&boot);
#else
    assert(WcnCreateBootDma(bytes, fw, &boot) == STATUS_NOT_SUPPORTED && !boot);
#endif
    assert(!live);
    return 0;
}

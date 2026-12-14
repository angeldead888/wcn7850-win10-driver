#include "../src/boot_mmio_windows.h"
#include <assert.h>

typedef struct {
    WcnBootMmio mmio;
    ULONG regs[512];
    WcnBoot state;
} Fixture;
#define R(f,addr) ((f)->regs[(addr)/4])
enum { B=0x200, E=0x400 };
static void Setup(Fixture *f)
{
    WcnBootImage img = {UINT64_C(0x134567000), UINT64_C(0x276543000), 524288, 192};
    memset(f, 0, sizeof(*f));
    R(f,0x28)=B; R(f,0x2c)=E;
    assert(WcnBindBootMmio(&f->mmio, (UCHAR *)f->regs, sizeof(f->regs)) == 0);
    assert(WcnBootInit(&f->state, img, 19, 23, 100, 50) == WcnProgress);
}
static WcnBootResult Tick(Fixture *f, int ready)
{
    return WcnBootTick(&f->state, &f->mmio.io, 101, ready, 0);
}
static void StartVector(Fixture *f)
{
    assert(Tick(f,0)==WcnProgress && f->state.stage==WcnWaitBhi);
    assert(R(f,B+0x0c)==1 && R(f,B+0x08)==0x34567000);
    assert(R(f,B+0x10)==524288 && R(f,B+0x18)==19);
    assert(Tick(f,0)==WcnProgress && f->state.stage==WcnWaitBhi);
    R(f,B+0x2c)=0x80000000;
    assert(Tick(f,0)==WcnProgress && f->state.stage==WcnWaitSbl);
    assert(Tick(f,1)==WcnProgress && f->state.stage==WcnWaitSbl);
    R(f,B+0x28)=1;
    assert(Tick(f,0)==WcnProgress && R(f,E+0x3c)==0);
    R(f,E+0x3c)=0x40000000;
    assert(Tick(f,1)==WcnProgress && f->state.stage==WcnWaitBhie);
    assert(R(f,E+0x3c)==0x40000017 && R(f,E+0x34)==192);
    assert(R(f,E+0x30)==2 && R(f,E+0x2c)==0x76543000);
}
static int DropWrite(void *ctx, WcnBootBlock b, uint32_t off, uint32_t value)
{
    (void)ctx; (void)b; (void)off; (void)value;
    return 0;
}
static void CheckStopBarrier(void)
{
    struct {
        uint32_t status, ee, mhi_status;
        int cancelled, timed_out, release;
    } cases[] = {
        {0x80000000, 1, 0, 0, 0, 1}, /* Transfer complete in SBL. */
        {0xc0000000, 0, 0, 0, 0, 1}, /* Terminal BHI error with valid PBL. */
        {0x80000000, 0, 0, 0, 0, 0}, /* Still waiting for SBL. */
        {0x80000000, 1, 0, 0, 1, 0}, /* Terminal status observed after deadline. */
        {0x80000000, 1, 0, 1, 0, 0}, /* Removal/stop races terminal snapshot. */
        {UINT32_MAX, UINT32_MAX, UINT32_MAX, 0, 0, 0}, /* Removal during polling. */
        {0xc0000000, UINT32_MAX, 0, 0, 0, 0}, /* EE read fails. */
        {0xc0000000, 0, WcnMhiSysErr, 0, 0, 0} /* SYSERR overrides BHI status. */
    };
    assert(WcnMhiMessageEnabled(7, 0));
    assert(!WcnMhiMessageEnabled(7, 3));
    assert(!WcnMhiMessageEnabled(7, UINT32_MAX));
    for (unsigned i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        /* Stop closes the software queue gate before checking the barrier. */
        assert(!WcnMhiMessageEnabled(0, 0));
        assert(WcnBhiD1ReleaseAllowed(WcnBhiD1Observe(cases[i].status, cases[i].ee,
                   cases[i].mhi_status, cases[i].cancelled, cases[i].timed_out)) == cases[i].release);
    }
}
static void CheckBhieOnly(void)
{
    Fixture f;
    uint32_t id = 19;
    int ack = 0;
    Setup(&f);
    R(&f,E+0x3c)=0x40000013;
    R(&f,E+WcnBhieTxStatus)=0xc0000014;
    assert(!WcnBhieStart(&f.mmio.io,UINT64_C(0x276543001),192,&id));
    assert(R(&f,E+0x34)==0);
    assert(WcnBhieStart(&f.mmio.io,UINT64_C(0x276543000),192,&id));
    assert(id==21 && R(&f,E+0x3c)==0x40000015 && R(&f,E+0x34)==192);
    assert(R(&f,E+0x30)==2 && R(&f,E+0x2c)==0x76543000 && R(&f,B+0x18)==0);
    assert(WcnBhieObserve(id,0xc0000014,1,0x201,0,&ack)==WcnProgress && !ack);
    assert(WcnBhieObserve(id,0x80000014,2,0x201,0,&ack)==WcnProgress && !ack);
    assert(WcnBhieObserve(id,0xc0000015,1,0x201,0,&ack)==WcnTransferError && !ack);
    assert(WcnBhieObserve(id,0x80000015,1,0x205,0,&ack)==WcnIoFailed && !ack);
    assert(WcnBhieObserve(id,0x80000015,1,0x201,0,&ack)==WcnProgress && ack);
    assert(WcnBhieObserve(id,UINT32_MAX,2,0x201,0,&ack)==WcnComplete);
    assert(WcnBhieObserve(id,UINT32_MAX,2,0x205,0,&ack)==WcnIoFailed);
    assert(WcnBhieObserve(id,UINT32_MAX,1,0x201,1,&ack)==WcnTimedOut);
    ack = 0;
    assert(WcnBhieObserve(id,0x80000015,2,0x201,0,&ack)==WcnComplete && ack);
    assert(WcnBhieObserve(id,0x80000015,3,0x201,0,&ack)==WcnUnexpectedEnvironment);
    assert(WcnBhieObserve(id,0x80000015,4,0x201,0,&ack)==WcnUnexpectedEnvironment);
}

int main(void)
{
    Fixture f;
    assert(WcnSocResetObserve(0,0,0,0,0,0,0)==WcnComplete);
    assert(WcnSocResetObserve(0,0,0x101,0,0,0,0)==WcnComplete);
    assert(WcnSocResetObserve(0,0,0x101,2,0,0,0)==WcnProgress);
    assert(WcnSocResetObserve(0,0,0x101,0,0x1000,0,0)==WcnProgress);
    assert(WcnSocResetObserve(1,2,0x201,0,0,0,0)==WcnProgress);
    assert(WcnSocResetObserve(0,0,4,0,0,0,0)==WcnIoFailed);
    assert(WcnSocResetObserve(UINT32_MAX,0,0,0,0,0,0)==WcnIoFailed);
    assert(WcnSocResetObserve(0,0,0,0,0,1,0)==WcnCancelled);
    assert(WcnSocResetObserve(0,0,0,0,0,0,1)==WcnTimedOut);
    CheckStopBarrier();
    CheckBhieOnly();
    Setup(&f);
    R(&f,B+WcnBhiStatus)=0xc0000000;
    assert(!WcnBhiD1Submit(&f.mmio.io, UINT64_C(0x134567000), 262144, 19));
    assert(R(&f,B+WcnBhiStatus)==0xc0000000 && R(&f,B+0x18)==0);
    assert(WcnBhiD1Submit(&f.mmio.io, UINT64_C(0x134567000), 524288, 19));
    assert(R(&f,B+WcnBhiStatus)==0 && R(&f,B+0x18)==19 && R(&f,E+0x3c)==0);
    assert(R(&f,B+0x0c)==1 && R(&f,B+0x08)==0x34567000 && R(&f,B+0x10)==524288);
    Setup(&f); StartVector(&f);
    R(&f,E+0x44)=0xc6a3ce2a; /* Actual stale error seen before the new doorbell. */
    assert(Tick(&f,1)==WcnProgress && f.state.stage==WcnWaitBhie);
    R(&f,E+0x44)=0x80000011;
    assert(Tick(&f,1)==WcnProgress && f.state.stage==WcnWaitBhie);
    R(&f,E+0x44)=0x80000017;
    assert(Tick(&f,1)==WcnProgress && f.state.stage==WcnWaitMission);
    assert(Tick(&f,1)==WcnProgress);
    R(&f,B+0x28)=2;
    assert(Tick(&f,1)==WcnComplete && Tick(&f,1)==WcnComplete);
    Setup(&f); Tick(&f,0); R(&f,B+0x2c)=0xc0000000;
    R(&f,E+0x44)=0x80000017;
    R(&f,B+0x30)=1; R(&f,B+0x34)=2; R(&f,B+0x38)=3; R(&f,B+0x3c)=4;
    assert(Tick(&f,0)==WcnTransferError && f.state.failure_stage==WcnWaitBhi);
    assert(f.state.bhi_status==0xc0000000 && f.state.bhie_status==0x80000017);
    assert(f.state.bhi_error[0]==1 && f.state.bhi_error[1]==2 &&
           f.state.bhi_error[2]==3 && f.state.bhi_error[3]==4);
    Setup(&f); StartVector(&f); R(&f,E+0x44)=0xc0000017;
    assert(Tick(&f,1)==WcnTransferError);
    Setup(&f); StartVector(&f);
    assert(WcnBootTick(&f.state,&f.mmio.io,151,1,0)==WcnTimedOut);
    R(&f,E+0x44)=0x80000017;
    assert(Tick(&f,1)==WcnTimedOut);
    Setup(&f);
    assert(WcnBootTick(&f.state,&f.mmio.io,101,0,1)==WcnCancelled && R(&f,B+0x18)==0);
    Setup(&f); R(&f,B+0x28)=UINT32_MAX;
    assert(Tick(&f,0)==WcnIoFailed);
    Setup(&f); R(&f,B+0x28)=3;
    assert(Tick(&f,0)==WcnUnexpectedEnvironment);
    Setup(&f); f.mmio.io.write=DropWrite;
    assert(Tick(&f,0)==WcnIoFailed);
    Setup(&f); R(&f,0x2c)=B+4;
    assert(WcnBindBootMmio(&f.mmio,(UCHAR *)f.regs,sizeof(f.regs))!=0);
    R(&f,0x2c)=sizeof(f.regs)-4;
    assert(WcnBindBootMmio(&f.mmio,(UCHAR *)f.regs,sizeof(f.regs))!=0);
    R(&f,0x2c)=E+1;
    assert(WcnBindBootMmio(&f.mmio,(UCHAR *)f.regs,sizeof(f.regs))!=0);
    return 0;
}

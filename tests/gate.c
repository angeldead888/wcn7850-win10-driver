/* M7-7: the MMIO write gate of boot_mmio_windows.c. Before the M3 request writes go; once m.frozen is set no
   write reaches the BAR and every refused one is counted per site. (The other sites - host doorbell, M1Doorbell,
   CE window and CE write - use the same WcnMmioWrite primitive.) */
#include "../src/boot_mmio_windows.h"
#include <assert.h>
#include <stdio.h>

#ifdef WCN_GATE_TEST
/* Try to seal in the gap between permission and the BAR store. A held lock
   postpones the contender until the write returns, just like another CPU. */
static WcnBootMmio *contender;
static int deferred, late;
void MockRegisterWrite(volatile ULONG *p, ULONG value)
{
    if (contender) {
#ifdef H1_BASELINE
        WcnMmioPassSeal();
        late = 1;
#else
        if (contender->lock) deferred = 1;
        else { WcnMmioPassSeal(contender); late = 1; }
#endif
    }
    *p = value;
}
#endif

int main(void)
{
    static ULONG regs[0x400];
    WcnBootMmio m;
    regs[0x28 / 4] = 0x200;              /* BHI */
    regs[0x2c / 4] = 0x300;              /* BHIE */
    assert(WcnBindBootMmio(&m, (UCHAR *)regs, sizeof(regs)) == 0);
    {
        WcnBootMmio other;
        static ULONG second[0x400];
        memcpy(second, regs, sizeof(regs));
        assert(WcnBindBootMmio(&other, (UCHAR *)second, sizeof(second)) == 0);
#ifdef H1_BASELINE
        WcnMmioFrozen = 1;
        WcnMmioPassOnce(WcnMmioSiteBoot);
#else
        other.frozen = 1;
        WcnMmioPassOnce(&other, WcnMmioSiteBoot);
#endif
#ifdef WCN_GATE_TEST
        contender = &other;
        assert(other.io.write(&other, WcnBhi, 8, 0x33));
        contender = NULL;
        if (late || !deferred) puts("FAIL seal overtook permitted write");
#endif
#ifndef H1_BASELINE
        WcnMmioPassSeal(&other);
#ifdef WCN_GATE_TEST
        assert(deferred && !late);
#endif
        assert(!other.io.write(&other, WcnBhi, 8, 0x22));
        WcnMmioRemove(&other);
        assert(WcnMmioRead(&other, 0x28) == UINT32_MAX);
#endif
        if (!m.io.write(&m, WcnBhi, 8, 0x11)) {
            puts("FAIL seal leaked to another adapter");
            return 1;
        }
    }
#ifndef H1_BASELINE
    assert(m.io.write(m.io.context, WcnBhi, 8, 0x11) == 1 && regs[(0x200 + 8) / 4] == 0x11);
    assert(WcnMmioWrite(&m, WcnMmioSiteCeWrite, 0, 0) == 1 && m.blocked[WcnMmioSiteCeWrite] == 0);
    m.frozen = 1;
    assert(m.io.write(m.io.context, WcnBhi, 8, 0x22) == 0 && regs[(0x200 + 8) / 4] == 0x11);
    assert(m.io.write(m.io.context, WcnBhie, 44, 0x33) == 0 && regs[(0x300 + 44) / 4] == 0);
    assert(m.blocked[WcnMmioSiteBoot] == 2);
    assert(WcnMmioWrite(&m, WcnMmioSiteHostDoorbell, 0, 0) == 0 && WcnMmioWrite(&m, WcnMmioSiteM1Doorbell, 0, 0) == 0 &&
           WcnMmioWrite(&m, WcnMmioSiteCeWindow, 0, 0) == 0 && WcnMmioWrite(&m, WcnMmioSiteCeWrite, 0, 0) == 0);
    assert(m.blocked[WcnMmioSiteHostDoorbell] == 1 && m.blocked[WcnMmioSiteM1Doorbell] == 1 &&
           m.blocked[WcnMmioSiteCeWindow] == 1 && m.blocked[WcnMmioSiteCeWrite] == 1);
    /* M7-8: one pass lets exactly one write of that site through, then the gate is closed again */
    WcnMmioPassOnce(&m, WcnMmioSiteBoot);
    assert(m.io.write(m.io.context, WcnBhi, WcnBhiIntVec, 0) == 1 && m.allowed[WcnMmioSiteBoot] == 1);
    assert(m.io.write(m.io.context, WcnBhi, WcnBhiIntVec, 7) == 0 && regs[(0x200 + WcnBhiIntVec) / 4] == 0);
    WcnMmioPassOnce(&m, WcnMmioSiteCeWrite);
    assert(WcnMmioWrite(&m, WcnMmioSiteM1Doorbell, 0, 0) == 0);   /* another site does not use the pass */
    assert(WcnMmioWrite(&m, WcnMmioSiteCeWrite, 0, 0) == 1 && WcnMmioWrite(&m, WcnMmioSiteCeWrite, 0, 0) == 0);
    WcnMmioPassOnce(&m, WcnMmioSiteCeWrite);
    WcnMmioPassClear(&m);
    assert(WcnMmioWrite(&m, WcnMmioSiteCeWrite, 0, 0) == 0 && m.allowed[WcnMmioSiteCeWrite] == 1);
    assert(m.blocked[WcnMmioSiteBoot] == 3 && m.blocked[WcnMmioSiteCeWrite] == 3 &&
           m.blocked[WcnMmioSiteM1Doorbell] == 2);
    assert(WcnMmioWrite(&m, (WcnMmioSite)9, 0, 0) == 0);   /* an unknown site is refused too, nothing out of range counted */
    regs[(0x200 + WcnBhiExecEnv) / 4] = 2;
    {
        uint32_t ee = 0;
        assert(m.io.read(m.io.context, WcnBhi, WcnBhiExecEnv, &ee) == 1 && ee == 2);   /* reads are not gated */
    }
    /* M7-9: after the seal a pass does nothing, also one given just before it */
    WcnMmioPassOnce(&m, WcnMmioSiteCeWindow);
    WcnMmioPassSeal(&m);
    assert(m.sealed == 1 && WcnMmioWrite(&m, WcnMmioSiteCeWindow, 0, 0) == 0);
    WcnMmioPassOnce(&m, WcnMmioSiteCeWrite);
    assert(WcnMmioWrite(&m, WcnMmioSiteCeWrite, 0, 0) == 0 && m.allowed[WcnMmioSiteCeWrite] == 1 &&
           m.allowed[WcnMmioSiteCeWindow] == 0);
#endif
    puts("gate: PASS");
    return 0;
}

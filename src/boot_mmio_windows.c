#include "boot_mmio_windows.h"

void WcnMmioPassOnce(WcnBootMmio *m, WcnMmioSite site)
{
    KIRQL irql;
    KeAcquireSpinLock(&m->lock, &irql);
    if (m->frozen && !m->sealed && !m->removed) m->pass = (LONG)site;
    KeReleaseSpinLock(&m->lock, irql);
}

void WcnMmioPassClear(WcnBootMmio *m)
{
    KIRQL irql;
    KeAcquireSpinLock(&m->lock, &irql);
    m->pass = -1;
    KeReleaseSpinLock(&m->lock, irql);
}

static void Seal(WcnBootMmio *m, int removed)
{
    KIRQL irql;
    KeAcquireSpinLock(&m->lock, &irql);
    if (removed) m->removed = 1;
    m->sealed = m->frozen = 1;
    m->pass = -1;
    KeReleaseSpinLock(&m->lock, irql);
}
void WcnMmioPassSeal(WcnBootMmio *m) { Seal(m, 0); }
void WcnMmioRemove(WcnBootMmio *m) { Seal(m, 1); }

ULONG WcnMmioRead(WcnBootMmio *m, ULONG off)
{
    ULONG value = UINT32_MAX;
    KIRQL irql;
    KeAcquireSpinLock(&m->lock, &irql);
    if (!m->removed) value = READ_REGISTER_ULONG((volatile ULONG *)(m->bar + off));
    KeReleaseSpinLock(&m->lock, irql);
    return value;
}

int WcnMmioWrite(WcnBootMmio *m, WcnMmioSite site, ULONG off, ULONG value)
{
    KIRQL irql;
    int ok;
    if ((unsigned)site >= WcnMmioSites) return 0;
    KeAcquireSpinLock(&m->lock, &irql);
    ok = !m->removed && !m->sealed && (!m->frozen || m->pass == (LONG)site);
    if (ok) {
        if (m->frozen) {
            m->pass = -1;
            ++m->allowed[site];
        }
        WRITE_REGISTER_ULONG((volatile ULONG *)(m->bar + off), value);
    } else ++m->blocked[site];
    KeReleaseSpinLock(&m->lock, irql);
    return ok;
}

static int ReadBoot(void *context, WcnBootBlock b, uint32_t offset, uint32_t *value)
{
    WcnBootMmio *m = context;
    if (!value || !((b == WcnBhi && ((offset >= WcnBhiExecEnv &&
                    offset <= WcnBhiErrDbg3 && !(offset & 3)) || offset == WcnBhiIntVec)) ||
                    (b == WcnBhie && (offset == 0x3c || offset == WcnBhieTxStatus))))
        return 0;
    *value = WcnMmioRead(m, m->base[b] + offset);
    return *value != UINT32_MAX;
}

static int WriteBoot(void *context, WcnBootBlock b, uint32_t offset, uint32_t value)
{
    WcnBootMmio *m = context;
    if (!((b == WcnBhi && (offset == 8 || offset == 12 || offset == 16 ||
                            offset == 24 || offset == 44 || offset == WcnBhiIntVec)) ||
          (b == WcnBhie && (offset == 44 || offset == 48 || offset == 52 || offset == 60))))
        return 0;
    return WcnMmioWrite(m, WcnMmioSiteBoot, m->base[b] + offset, value);
}

NTSTATUS WcnBindBootMmio(WcnBootMmio *m, volatile UCHAR *bar, size_t length)
{
    ULONG bhi, bhie;
    if (!m)
        return STATUS_INVALID_PARAMETER;
    RtlZeroMemory(m, sizeof(*m));
    KeInitializeSpinLock(&m->lock);
    m->pass = -1;
    if (!bar || ((uintptr_t)bar & 3u) || length < 0x48)
        return STATUS_INVALID_PARAMETER;
    bhi = READ_REGISTER_ULONG((volatile ULONG *)(bar + 0x28));
    bhie = READ_REGISTER_ULONG((volatile ULONG *)(bar + 0x2c));
    if (((bhi | bhie) & 3u) || bhi < 0xb4 || bhie < 0xb4 ||
        bhi > length - 0x40 || bhie > length - 0x48 ||
        ((uint64_t)bhi < (uint64_t)bhie + 0x48 && (uint64_t)bhie < (uint64_t)bhi + 0x40))
        return STATUS_DEVICE_DATA_ERROR;
    m->base[0] = bhi;
    m->base[1] = bhie;
    m->bar = bar;
    m->io.context = m;
    m->io.read = ReadBoot;
    m->io.write = WriteBoot;
    return STATUS_SUCCESS;
}

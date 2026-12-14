#ifndef WCN_MHI_HOST_WINDOWS_H
#define WCN_MHI_HOST_WINDOWS_H
#include "boot_mmio_windows.h"
#include "mhi_host.h"
#include <wdf.h>
typedef struct {
    WDFCOMMONBUFFER memory;
    WcnHost host;
    ULONG event_db;
    int ipcr_dma32;
    int reset_cleared, published, requested_m0, observed_m0;
} WcnHostController;

typedef struct {
    ULONG initial_state, control, status;
    int requested, saw_reset;
} WcnMhiShutdown;

/* All calls are serialized with reset, D0 exit and teardown. Init and release
   run at PASSIVE_LEVEL. Storage is initially zero. MSI arguments are actual
   MHI vector indices from the target interrupt assignment. */
NTSTATUS WcnCreateHost(WcnHostController *, WDFDMAENABLER, ULONG, ULONG);
void WcnDestroyStoppedHost(WcnHostController *);
/* BAR is supplied by the owning PCI function. Poll after
   BHI. This boot-only implementation uses an arena-local aperture. */
WcnBootResult WcnHostBootTick(WcnHostController *, WcnBootMmio *, size_t bar_size,
                             WcnBoot *, uint64_t now, int cancelled);
WcnBootResult WcnMhiStartupTick(WcnHostController *, WcnBootMmio *, size_t bar_size,
                                uint64_t *phase_start, uint64_t now, uint32_t timeout_ms);
WcnBootResult WcnMhiRequestShutdown(WcnMhiShutdown *, WcnBootMmio *, size_t bar_size);
WcnBootResult WcnMhiShutdownTick(WcnMhiShutdown *, WcnBootMmio *, int removed, int timed_out);
/* Called by a serialized event consumer in D0, with removal rundown held.
   Snapshot one event, recycle the entry and publish its doorbell. */
WcnResult WcnPollHostEvent(WcnHostController *, WcnBootMmio *, unsigned ring, WcnEvent *);
WcnResult WcnReadPendingHostEvent(WcnHost *cursor, unsigned ring, WcnEvent *);
#endif

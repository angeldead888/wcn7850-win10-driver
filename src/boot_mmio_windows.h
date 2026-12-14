#ifndef WCN_BOOT_MMIO_WINDOWS_H
#define WCN_BOOT_MMIO_WINDOWS_H
#include <ntddk.h>
#include "boot_protocol.h"
typedef enum { WcnMmioSiteBoot, WcnMmioSiteHostDoorbell, WcnMmioSiteM1Doorbell, WcnMmioSiteCeWindow, WcnMmioSiteCeWrite,
               WcnMmioSites } WcnMmioSite;
typedef struct {
    volatile UCHAR *bar;
    ULONG base[2];
    WcnBootIo io;
    KSPIN_LOCK lock;
    volatile LONG frozen, sealed, removed, blocked[WcnMmioSites], allowed[WcnMmioSites];
    LONG pass;
} WcnBootMmio;

/* Per mapping, single worker. Serialize removal and timeout against the actual BAR operation. */
NTSTATUS WcnBindBootMmio(WcnBootMmio *, volatile UCHAR *bar, size_t bar_size);
ULONG WcnMmioRead(WcnBootMmio *m, ULONG off);
int WcnMmioWrite(WcnBootMmio *m, WcnMmioSite site, ULONG off, ULONG value);
void WcnMmioPassOnce(WcnBootMmio *m, WcnMmioSite site);
void WcnMmioPassClear(WcnBootMmio *m);
void WcnMmioPassSeal(WcnBootMmio *m);
void WcnMmioRemove(WcnBootMmio *m);
#endif

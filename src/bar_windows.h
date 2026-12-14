#ifndef WCN_BAR_WINDOWS_H
#define WCN_BAR_WINDOWS_H
#include "boot_mmio_windows.h"
#include "wcn.h"

typedef struct {
    WcnBootMmio registers;
    ULONG length;
} WcnMappedBar;

/* Called during serialized PnP initialization at PASSIVE_LEVEL in D0.
   The owner supplies zero-initialized, address-stable storage. */
NTSTATUS WcnMapBootBar(WcnMappedBar *bar, WcnSpan pci,
                       const CM_RESOURCE_LIST *raw, const CM_RESOURCE_LIST *translated);
void WcnUnmapBootBar(WcnMappedBar *bar);
#endif

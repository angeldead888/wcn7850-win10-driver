#ifndef WCN_BOOT_DMA_WINDOWS_H
#define WCN_BOOT_DMA_WINDOWS_H
#include <ntddk.h>
#include <wdf.h>
#include "bhie.h"
#include "boot_protocol.h"

typedef struct WcnBootDma WcnBootDma;

/* PASSIVE_LEVEL. Caller owns the enabler and serializes startup, reset
   and removal. Initialize *owner to NULL before the first call. */
_IRQL_requires_(PASSIVE_LEVEL)
NTSTATUS WcnCreateBootDma(WDFDMAENABLER enabler, WcnSpan firmware,
                          WcnBootDma **owner);

/* Valid after successful creation, while the enabler and buffers live. */
void WcnGetBootVector(const WcnBootDma *owner, uint64_t *address, size_t *bytes);

/* Creates the protocol session from the actual mapped buffers. */
WcnBootResult WcnBootFromDma(const WcnBootDma *owner, WcnBoot *session,
    uint32_t first_id, uint32_t vector_id, uint64_t now_ms, uint32_t timeout_ms);

/* Call after DMA completion or confirmed quiescence, before deleting
   the enabler. A timeout alone does not establish quiescence. */
_IRQL_requires_(PASSIVE_LEVEL)
void WcnReleaseBootDma(WcnBootDma **owner);
#endif

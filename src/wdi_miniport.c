/* NDIS 6.50 miniport, 802.3 edge (M5c3); MHI, WMI and the data path run in one system thread. */
#include <ntifs.h>
#include <TraceLoggingProvider.h>
#include <ndis.h>
#include <ipifcons.h>
#include <wdf.h>
#include <wdfminiport.h>
#include "wcn.h"
#include "bar_windows.h"
#include "mhi_host_windows.h"
#include "firmware_windows.h"
#include "qrtr_m1.h"
#include "wlfw_m2.h"
#include "wmi_m3b.h"
#include "htt_m4a.h"
#include "wmi_m4b.h"
#include "wmi_m4c.h"
#include "wmi_m4d.h"
#include "wmi_m5a.h"
#include "wmi_m5a2.h"
#include "wmi_m5b.h"
#include "wmi_m6.h"
#include "rx_m5c.h"
#include "rx_pn.h"
#include "m6_rekey.h"
#include "wpa.h"
#include "m6_step.h"
#include "ndis_m5c.h"
#include "tx_m5c2.h"
#include "tx_m5c3.h"
#include "reo_cmd.h"
#include "wmi_m7.h"
#include "d5b_r1.h"

typedef struct {
    WDFDRIVER framework;
    PDRIVER_OBJECT object;
    NDIS_HANDLE registration;
} WcnDriver;
static WcnDriver driver;
static volatile LONG StopSequence;
TRACELOGGING_DEFINE_PROVIDER(WcnTrace, "WCN7850.WDI",
    (0x4abdef0d, 0x976f, 0x4d38, 0xb9, 0x4e, 0x21, 0x07, 0xe7, 0x94, 0x13, 0xac));

typedef struct { uint64_t address; ULONG data, vector; } WcnCeMsiEntry;

typedef struct {
    WDFDEVICE device;
    PDEVICE_OBJECT pdo, fdo;
    NDIS_HANDLE miniport;
    WcnPciId id;
    WcnMappedBar bar;
    NDIS_HANDLE interrupt;
    volatile LONG msi_enabled;
    unsigned ce_msi_count;
    WcnCeMsiEntry ce_msi[WcnCeMsiCount];
    BOOLEAN bar_retained;
    volatile LONG isr_count;
    volatile LONG dpc_count;
    volatile LONG isr_vector[16];
    volatile LONG dpc_vector[16];
    volatile LONG removed;
    volatile LONG stopping;
    volatile LONG quiescing;
    KEVENT boot_irq;
    KEVENT started;                      /* MAC address known, or the worker has ended */
    PVOID thread;
    PVOID power_request;
    volatile LONG mac_known;
    uint8_t mac[6];
    KSPIN_LOCK oid_lock;                 /* filter and multicast list: OIDs against the receive path */
    ULONG filter, lookahead, multicast_count;
    uint8_t multicast[32 * 6];
    volatile LONG64 tx_errors;
    /* M5c3 step 2 */
    uint8_t ssid[WcnSsidMax];
    ULONG ssid_len;
    volatile LONG link_up;
    EX_RUNDOWN_REF rx_run;               /* held around an indication; run down while paused */
    BOOLEAN running;
    NDIS_HANDLE rx_pool;
    PMDL rx_mdl;                         /* rx_frame */
    volatile LONG64 tx_discards, rx_errors, rx_discards, rx_no_buffer;
    volatile LONG64 rx_packets[WcnEthClasses], rx_bytes[WcnEthClasses];
    uint8_t rx_frame[WcnEthMax];         /* one frame at a time, copied by NDIS_RECEIVE_FLAGS_RESOURCES */
    /* M5c3 step 3: Send fills a slot of the DMA block, only the worker writes TCL and registers */
    KSPIN_LOCK tx_lock;                  /* tx_open, tx_protect, tx_cpu, txq, tx_frame */
    BOOLEAN tx_open, tx_protect;         /* tx_protect: WPA2 network */
    uint8_t bssid[6];
    uint8_t *tx_cpu;                     /* WcnM3bDma.tx, WcnTxBlockBytes; never freed once open */
    WcnTxQueue txq, tx_checkpoint;
    WcnTxBacklog backlog;
    EX_RUNDOWN_REF tx_run;
    BOOLEAN tx_paused;
    uint8_t tx_frame[WcnEthMax];
    volatile LONG64 tx_no_slot, tx_packets[WcnEthClasses], tx_bytes[WcnEthClasses];
    WcnR4Ref open_ref;                   /* M7-9: MHICTRL / MHISTATUS / EE at Open, before the firmware (R4 reference) */
    /* M7-10: the request of Shutdown / Halt to stop the chip (not stopping) and the answer of the worker */
    volatile LONG stop_request, stop_ready, stop_served, stop_claimed;
    LONG session, reply_session;
    const char *reply;
    KSPIN_LOCK stop_lock;
    KEVENT launch;
    EX_RUNDOWN_REF link_run;
    BOOLEAN quarantined, joined;
    WcnStopSource stop_source;
    uint64_t stop_request_ms;
    KEVENT stop_done;
    unsigned link_window_sec;
    unsigned stop_on_shutdown;           /* 0.7.0.63: Parameters\StopOnShutdown (WcnStopParam), read at Initialize */
} WcnAdapter;
C_ASSERT(WcnFilterDirected == NDIS_PACKET_TYPE_DIRECTED && WcnFilterMulticast == NDIS_PACKET_TYPE_MULTICAST &&
         WcnFilterAllMulticast == NDIS_PACKET_TYPE_ALL_MULTICAST && WcnFilterBroadcast == NDIS_PACKET_TYPE_BROADCAST);

enum {
    WcnNdisMtu = 1500, WcnNdisFrameMax = 1514, WcnNdisMulticast = 32, WcnNdisLinkSpeed = 54000000,
    WcnNdisFilters = NDIS_PACKET_TYPE_DIRECTED | NDIS_PACKET_TYPE_MULTICAST | NDIS_PACKET_TYPE_ALL_MULTICAST |
                     NDIS_PACKET_TYPE_BROADCAST,
    InitializeMs = 20000, WcnDpcTraceMax = 2000
};

enum { BhiTransferMs = 5000u, MhiStartupMs = 5000u, MhiD3TransferMs = 15000u };

static void StopAndWait(WcnAdapter *a);

static MINIPORT_ISR IgnoreLine;
static BOOLEAN IgnoreLine(NDIS_HANDLE context, PBOOLEAN queue, PULONG processors)
{
    UNREFERENCED_PARAMETER(context);
    *queue = FALSE;
    *processors = 0;
    return FALSE;
}

static MINIPORT_INTERRUPT_DPC IgnoreLineDpc;
static VOID IgnoreLineDpc(NDIS_HANDLE context, PVOID dpc, PVOID throttle, PVOID reserved)
{
    UNREFERENCED_PARAMETER(context);
    UNREFERENCED_PARAMETER(dpc);
    UNREFERENCED_PARAMETER(throttle);
    UNREFERENCED_PARAMETER(reserved);
}

static MINIPORT_ENABLE_INTERRUPT IgnoreLineEnable;
static VOID IgnoreLineEnable(NDIS_HANDLE context) { UNREFERENCED_PARAMETER(context); }

static MINIPORT_MESSAGE_INTERRUPT MessageIsr;
static BOOLEAN MessageIsr(NDIS_HANDLE context, ULONG message, PBOOLEAN queue, PULONG processors)
{
    WcnAdapter *a = context;
    *processors = 0;
    InterlockedIncrement(&a->isr_count);
    if (message < ARRAYSIZE(a->isr_vector)) InterlockedIncrement(&a->isr_vector[message]);
    *queue = message < WcnCeMessageLimit &&
             (InterlockedCompareExchange(&a->msi_enabled, 0, 0) & (1L << message)) != 0;
    if (InterlockedCompareExchange(&a->stopping, 0, 0) ||
        InterlockedCompareExchange(&a->quiescing, 0, 0)) *queue = FALSE;
    return message < a->ce_msi_count + WcnCeFirstMsi; /* owned even when DPC suppressed */
}

static MINIPORT_MESSAGE_INTERRUPT_DPC MessageDpc;
static VOID MessageDpc(NDIS_HANDLE context, ULONG message, PVOID dpc, PVOID throttle, PVOID reserved)
{
    WcnAdapter *a = context;
    UNREFERENCED_PARAMETER(dpc);
    UNREFERENCED_PARAMETER(throttle);
    UNREFERENCED_PARAMETER(reserved);
    LONG n = InterlockedIncrement(&a->dpc_count);
    if (message < ARRAYSIZE(a->dpc_vector)) InterlockedIncrement(&a->dpc_vector[message]);
    if (n <= WcnDpcTraceMax) TraceLoggingWrite(WcnTrace, "MsiDpc", TraceLoggingUInt32(message, "MessageId"));
    KeSetEvent(&a->boot_irq, IO_NO_INCREMENT, FALSE);
}

static MINIPORT_ENABLE_MESSAGE_INTERRUPT EnableMessage;
static VOID EnableMessage(NDIS_HANDLE context, ULONG message)
{
    WcnAdapter *a = context;
    if (message < WcnCeMessageLimit && !InterlockedCompareExchange(&a->stopping, 0, 0) &&
        !InterlockedCompareExchange(&a->quiescing, 0, 0))
        InterlockedOr(&a->msi_enabled, 1L << message);
}

static MINIPORT_DISABLE_MESSAGE_INTERRUPT DisableMessage;
static VOID DisableMessage(NDIS_HANDLE context, ULONG message)
{
    WcnAdapter *a = context;
    if (message < WcnCeMessageLimit) InterlockedAnd(&a->msi_enabled, ~(1L << message));
}

static void ReleaseBootResources(WcnAdapter *a)
{
    if (a->interrupt) {
        InterlockedExchange(&a->msi_enabled, 0);
        NdisMDeregisterInterruptEx(a->interrupt);
        a->interrupt = NULL;
        TraceLoggingWrite(WcnTrace, "InterruptsReleased",
                          TraceLoggingLong(a->isr_count, "IsrCount"),
                          TraceLoggingLong(a->dpc_count, "DpcCount"));
        for (ULONG i = 0; i < ARRAYSIZE(a->isr_vector); ++i) {
            if (!a->isr_vector[i] && !a->dpc_vector[i]) continue;
            TraceLoggingWrite(WcnTrace, "MsiVector",
                              TraceLoggingUInt32(i, "MessageId"),
                              TraceLoggingLong(a->isr_vector[i], "IsrCount"),
                              TraceLoggingLong(a->dpc_vector[i], "DpcCount"));
        }
    }
    if (!a->bar_retained && !a->quarantined) WcnUnmapBootBar(&a->bar);
}

static NDIS_STATUS ConnectBootInterrupts(WcnAdapter *a)
{
    NDIS_MINIPORT_INTERRUPT_CHARACTERISTICS ic = {0};
    NDIS_STATUS status;
    ULONG count;
    ic.Header.Type = NDIS_OBJECT_TYPE_MINIPORT_INTERRUPT;
    ic.Header.Revision = NDIS_MINIPORT_INTERRUPT_REVISION_1;
    ic.Header.Size = NDIS_SIZEOF_MINIPORT_INTERRUPT_CHARACTERISTICS_REVISION_1;
    ic.InterruptHandler = IgnoreLine;
    ic.InterruptDpcHandler = IgnoreLineDpc;
    ic.EnableInterruptHandler = IgnoreLineEnable;
    ic.DisableInterruptHandler = IgnoreLineEnable;
    ic.MsiSupported = TRUE;
    ic.MessageInterruptHandler = MessageIsr;
    ic.MessageInterruptDpcHandler = MessageDpc;
    ic.EnableMessageInterruptHandler = EnableMessage;
    ic.DisableMessageInterruptHandler = DisableMessage;
    InterlockedExchange(&a->dpc_count, 0);
    InterlockedExchange(&a->isr_count, 0);
    InterlockedExchange(&a->msi_enabled, (1L << WcnCeMessageLimit) - 1);
    status = NdisMRegisterInterruptEx(a->miniport, a, &ic, &a->interrupt);
    count = ic.MessageInfoTable ? ic.MessageInfoTable->MessageCount : 0;
    TraceLoggingWrite(WcnTrace, "InterruptRegistration",
                      TraceLoggingNTStatus(status, "Status"),
                      TraceLoggingUInt32(ic.InterruptType, "Type"),
                      TraceLoggingUInt32(count, "MessageCount"));
    if (status != NDIS_STATUS_SUCCESS) return status;
    if (ic.InterruptType != NDIS_CONNECT_MESSAGE_BASED || count < WcnMhiMessageCount)
        return NDIS_STATUS_NOT_SUPPORTED;
    if (count > WcnCeMessageLimit) count = WcnCeMessageLimit;
    InterlockedAnd(&a->msi_enabled, (1L << count) - 1);
    a->ce_msi_count = count - WcnCeFirstMsi;
    for (unsigned i = 0; i < a->ce_msi_count; ++i) {
        ULONG message = WcnCeFirstMsi + i;
        const IO_INTERRUPT_MESSAGE_INFO_ENTRY *entry = &ic.MessageInfoTable->MessageInfo[message];
        uint64_t address = (uint64_t)entry->MessageAddress.QuadPart;
        a->ce_msi[i].address = (address >> 40) || (address & 3) ? 0 : address;
        a->ce_msi[i].data = entry->MessageData;
        a->ce_msi[i].vector = entry->Vector;
        TraceLoggingWrite(WcnTrace, "CeMsi",
                          TraceLoggingUInt32(message, "MessageId"),
                          TraceLoggingUInt32(entry->Vector, "Vector"),
                          TraceLoggingUInt32(entry->MessageData, "Data"),
                          TraceLoggingHexUInt64(address, "Address"),
                          TraceLoggingBoolean(a->ce_msi[i].address != 0, "Usable"));
    }
    return NDIS_STATUS_SUCCESS;
}

static void ReleaseAdapter(WcnAdapter *a)
{
    if (!a->quarantined) StopAndWait(a);
    if (a->quarantined) return;
    if (a->rx_mdl) NdisFreeMdl(a->rx_mdl);
    if (a->rx_pool) NdisFreeNetBufferListPool(a->rx_pool);
    if (a->device)
        WdfObjectDelete(a->device);
    ExFreePoolWithTag(a,'AnCW');
}

/* Context of the adapter; nothing is mapped or started here. */
static NDIS_STATUS Allocate(NDIS_HANDLE handle, WcnDriver *d, WcnAdapter **out)
{
    UCHAR pci[PCI_COMMON_HDR_LENGTH];
    WcnPciId id;
    WcnSpan header;
    PDEVICE_OBJECT pdo=NULL, fdo=NULL, lower=NULL;
    NTSTATUS status;
    WcnAdapter *a;
    header.bytes=pci;
    header.size=sizeof(pci);
    if (NdisMGetBusData(handle,PCI_WHICHSPACE_CONFIG,0,pci,sizeof(pci))!=sizeof(pci) ||
        WcnIdentifyPci(header,&id)!=WcnOk || id.subvendor!=0x105b || id.subdevice!=0xe0f7 ||
        id.pci_revision!=1)
        return NDIS_STATUS_ADAPTER_NOT_FOUND;
    a=ExAllocatePool2(POOL_FLAG_NON_PAGED,sizeof(*a),'AnCW');
    if (!a) return NDIS_STATUS_RESOURCES;
    a->id=id;
    a->miniport=handle;
    a->lookahead=WcnNdisMtu;
    KeInitializeEvent(&a->boot_irq, SynchronizationEvent, FALSE);
    KeInitializeEvent(&a->started, NotificationEvent, FALSE);
    KeInitializeEvent(&a->stop_done, NotificationEvent, FALSE);
    KeInitializeEvent(&a->launch, NotificationEvent, FALSE);
    KeInitializeSpinLock(&a->stop_lock);
    ExInitializeRundownProtection(&a->link_run);
    a->session = InterlockedIncrement(&StopSequence);
    KeInitializeSpinLock(&a->oid_lock);
    KeInitializeSpinLock(&a->tx_lock);
    a->tx_paused = TRUE;
    ExInitializeRundownProtection(&a->tx_run);
    ExWaitForRundownProtectionRelease(&a->tx_run);
    ExInitializeRundownProtection(&a->rx_run);
    ExWaitForRundownProtectionRelease(&a->rx_run);   /* paused until MiniportRestart */
    NdisMGetDeviceProperty(handle,&pdo,&fdo,&lower,NULL,NULL);
    if (!pdo || !fdo) {
        ReleaseAdapter(a);
        return NDIS_STATUS_ADAPTER_NOT_FOUND;
    }
    a->pdo=pdo;
    a->fdo=fdo;
    status=WdfDeviceMiniportCreate(d->framework,WDF_NO_OBJECT_ATTRIBUTES,
                                   fdo,lower,pdo,&a->device);
    if (!NT_SUCCESS(status)) {
        ReleaseAdapter(a);
        return NDIS_STATUS_RESOURCES;
    }
    *out=a;
    return NDIS_STATUS_SUCCESS;
}

static MINIPORT_DEVICE_PNP_EVENT_NOTIFY DevicePnpEvent;
static VOID DevicePnpEvent(NDIS_HANDLE ctx, PNET_DEVICE_PNP_EVENT event)
{
    WcnAdapter *a = ctx;
    if (event->DevicePnPEvent == NdisDevicePnPEventSurpriseRemoved) {
        WcnMmioRemove(&a->bar.registers);
        InterlockedExchange(&a->removed, 1);
        InterlockedExchange(&a->stopping, 1);
        InterlockedExchange(&a->msi_enabled, 0);
        KeSetEvent(&a->boot_irq, IO_NO_INCREMENT, FALSE);
    }
}

static void TraceBootState(WcnMappedBar *bar, const char *phase)
{
    WcnBootMmio *m = &bar->registers;
    uint32_t ee = UINT32_MAX, bhi = UINT32_MAX, bhie = UINT32_MAX;
    ULONG status = WcnMmioRead(m, 0x48);
    m->io.read(m, WcnBhi, WcnBhiExecEnv, &ee);
    m->io.read(m, WcnBhi, WcnBhiStatus, &bhi);
    m->io.read(m, WcnBhie, WcnBhieTxStatus, &bhie);
    TraceLoggingWrite(WcnTrace, "BootSnapshot",
                      TraceLoggingString(phase, "Phase"),
                      TraceLoggingHexUInt32(ee, "ExecutionEnvironment"),
                      TraceLoggingHexUInt32(status, "MhiStatus"),
                      TraceLoggingBoolean(status != MAXULONG && (status & 4u) != 0, "SysErr"),
                      TraceLoggingHexUInt32(bhi, "BhiStatus"),
                      TraceLoggingHexUInt32(bhie, "BhieTxStatus"));
}

static void TraceBootTransferError(WcnBootMmio *m, uint32_t ee)
{
    uint32_t error[4] = {UINT32_MAX,UINT32_MAX,UINT32_MAX,UINT32_MAX};
    if (ee != 0 && ee != WcnEeSbl) return;
    for (unsigned i = 0; i != ARRAYSIZE(error); ++i)
        m->io.read(m, WcnBhi, WcnBhiErrCode + 4 * i, &error[i]);
    TraceLoggingWrite(WcnTrace, "BootTransferError",
                      TraceLoggingHexUInt32(error[0], "ErrorCode"),
                      TraceLoggingHexUInt32(error[1], "ErrorDebug1"),
                      TraceLoggingHexUInt32(error[2], "ErrorDebug2"),
                      TraceLoggingHexUInt32(error[3], "ErrorDebug3"));
}

static NTSTATUS ClaimM2Transfer(PDRIVER_OBJECT object)
{
    UNICODE_STRING name = RTL_CONSTANT_STRING(L"MhiColdTransferM2");
    HANDLE root, key;
    OBJECT_ATTRIBUTES attributes;
    ULONG disposition;
    NTSTATUS status = IoOpenDriverRegistryKey(object, DriverRegKeyPersistentState,
                                              KEY_CREATE_SUB_KEY, 0, &root);
    if (!NT_SUCCESS(status)) return status;
    InitializeObjectAttributes(&attributes, &name, OBJ_KERNEL_HANDLE | OBJ_CASE_INSENSITIVE,
                               root, NULL);
    status = ZwCreateKey(&key, KEY_WRITE, &attributes, 0, NULL,
                         REG_OPTION_NON_VOLATILE, &disposition);
    ZwClose(root);
    if (!NT_SUCCESS(status)) return status;
    status = disposition == REG_CREATED_NEW_KEY ? ZwFlushKey(key) : STATUS_ALREADY_COMMITTED;
    ZwClose(key);
    return status;
}

/* M6: the PMK, left by run-m3b.ps1 in the volatile key Services\wcn7850\WpaKey just before the start. It is zeroed
   and the key deleted, whatever its contents. PASSIVE_LEVEL. */
static NTSTATUS TakePmk(WDFDRIVER framework, uint8_t pmk[WcnPmkBytes])
{
    DECLARE_CONST_UNICODE_STRING(value, L"Pmk");
    DECLARE_UNICODE_STRING_SIZE(path, 300);
    OBJECT_ATTRIBUTES attributes;
    HANDLE key;
    union { KEY_VALUE_PARTIAL_INFORMATION info; UCHAR raw[sizeof(KEY_VALUE_PARTIAL_INFORMATION) + WcnPmkBytes]; } data;
    ULONG bytes = 0;
    NTSTATUS status, removed;
    status = RtlAppendUnicodeToString(&path, WdfDriverGetRegistryPath(framework));
    if (NT_SUCCESS(status)) status = RtlAppendUnicodeToString(&path, L"\\WpaKey");
    if (!NT_SUCCESS(status)) return status;
    InitializeObjectAttributes(&attributes, &path, OBJ_KERNEL_HANDLE | OBJ_CASE_INSENSITIVE, NULL, NULL);
    status = ZwOpenKey(&key, KEY_QUERY_VALUE | KEY_SET_VALUE | DELETE, &attributes);
    if (!NT_SUCCESS(status)) return status;
    status = ZwQueryValueKey(key, (PUNICODE_STRING)&value, KeyValuePartialInformation, &data, sizeof(data), &bytes);
    if (NT_SUCCESS(status)) {
        if (data.info.Type == REG_BINARY && data.info.DataLength == WcnPmkBytes) {
            UCHAR any = 0;
            RtlCopyMemory(pmk, data.info.Data, WcnPmkBytes);
            for (unsigned i = 0; i < WcnPmkBytes; ++i) any |= pmk[i];
            if (!any) status = STATUS_INVALID_PARAMETER;
        } else {
            status = STATUS_INVALID_PARAMETER;
        }
    }
    RtlSecureZeroMemory(&data, sizeof(data));
    ZwSetValueKey(key, (PUNICODE_STRING)&value, 0, REG_BINARY, data.raw, WcnPmkBytes);
    removed = ZwDeleteKey(key);
    ZwClose(key);
    if (!NT_SUCCESS(removed)) status = removed;
    if (!NT_SUCCESS(status)) RtlSecureZeroMemory(pmk, WcnPmkBytes);
    return status;
}

/* 0.7.0.63: Services\wcn7850\Parameters\StopOnShutdown (REG_DWORD), read only; anything else counts as no value
   (WcnStopParam: 1). PASSIVE_LEVEL. */
static void ReadParam(WcnAdapter *a, PCUNICODE_STRING value, BOOLEAN window)
{
    DECLARE_UNICODE_STRING_SIZE(path, 300);
    OBJECT_ATTRIBUTES attributes;
    HANDLE key;
    union { KEY_VALUE_PARTIAL_INFORMATION info; UCHAR raw[sizeof(KEY_VALUE_PARTIAL_INFORMATION) + sizeof(ULONG)]; } data;
    ULONG bytes = 0, raw = 0, type = REG_NONE;
    NTSTATUS status;
    int found = 0;
    RtlZeroMemory(&data, sizeof(data));
    status = RtlAppendUnicodeToString(&path, WdfDriverGetRegistryPath(driver.framework));
    if (NT_SUCCESS(status)) status = RtlAppendUnicodeToString(&path, L"\\Parameters");
    if (NT_SUCCESS(status)) {
        InitializeObjectAttributes(&attributes, &path, OBJ_KERNEL_HANDLE | OBJ_CASE_INSENSITIVE, NULL, NULL);
        status = ZwOpenKey(&key, KEY_QUERY_VALUE, &attributes);
        if (NT_SUCCESS(status)) {
            status = ZwQueryValueKey(key, (PUNICODE_STRING)value, KeyValuePartialInformation, &data, sizeof(data), &bytes);
            ZwClose(key);
        }
    }
    if (NT_SUCCESS(status)) {
        type = data.info.Type;
        if (type == REG_DWORD && data.info.DataLength == sizeof(ULONG)) {
            RtlCopyMemory(&raw, data.info.Data, sizeof(ULONG));
            found = 1;
        }
    }
    /* M7-11: one event for both normal and fallback values, including wrong registry type. */
    if (window) {
        a->link_window_sec = WcnLinkWindow(found, raw);
        TraceLoggingWrite(WcnTrace, "M7Param", TraceLoggingUInt32(a->link_window_sec, "LinkWindowSec"),
                          TraceLoggingBoolean((BOOLEAN)found, "Found"), TraceLoggingUInt32(raw, "Raw"),
                          TraceLoggingBoolean(!found || raw != a->link_window_sec, "Fallback"),
                          TraceLoggingUInt32(type, "Type"), TraceLoggingNTStatus(status, "Status"));
        return;
    }
    a->stop_on_shutdown = WcnStopParam(found, raw);
    TraceLoggingWrite(WcnTrace, "M7StopParam", TraceLoggingUInt32(a->stop_on_shutdown, "StopOnShutdown"),
                      TraceLoggingBoolean((BOOLEAN)found, "Found"), TraceLoggingUInt32(raw, "Raw"),
                      TraceLoggingUInt32(type, "Type"), TraceLoggingNTStatus(status, "Status"));
}

static int ProbeStopping(WcnAdapter *a)
{
    return InterlockedCompareExchange(&a->stopping, 0, 0) != 0;
}

/* M7-10: Shutdown / Halt asked the worker to stop the chip (WcnStopChip); until it answered, nothing goes up to NDIS */

static int StopRequested(WcnAdapter *a)
{
    return InterlockedCompareExchange(&a->stop_request, 0, 0) != 0;
}

static int ProbeRemoved(WcnAdapter *a)
{
    return InterlockedCompareExchange(&a->removed, 0, 0) != 0;
}

static uint64_t BootMilliseconds(void)
{
    return KeQueryInterruptTime() / 10000;
}

/* M7-4: microseconds from KeQueryPerformanceCounter, for Ms fields shorter than the ~15.6 ms tick of BootMilliseconds */
static uint64_t QpcMicroseconds(void)
{
    LARGE_INTEGER frequency, now = KeQueryPerformanceCounter(&frequency);
    return frequency.QuadPart ? (uint64_t)now.QuadPart / (uint64_t)frequency.QuadPart * 1000000u +
                                (uint64_t)now.QuadPart % (uint64_t)frequency.QuadPart * 1000000u / (uint64_t)frequency.QuadPart : 0;
}

static WcnBootResult TransferBhi(WcnAdapter *a, const WcnCommonBuffer *prefix, BOOLEAN *published)
{
    WcnBootMmio *m = &a->bar.registers;
    LARGE_INTEGER delay;
    uint32_t ee = UINT32_MAX, bhi = UINT32_MAX, status;
    uint64_t start;
    uint32_t id = (uint32_t)KeQueryPerformanceCounter(NULL).QuadPart & 0x3fffffffu;
    WcnBootResult result;

    if (ProbeStopping(a)) return WcnCancelled;
    status = WcnMmioRead(m, 0x48);
    if (status == MAXULONG || (status & WcnMhiSysErr) ||
        !m->io.read(m, WcnBhi, WcnBhiExecEnv, &ee) || ee != 0 ||
        prefix->length != WCN_BHI_PREFIX_SIZE)
        return WcnIoFailed;
    TraceBootState(&a->bar, "BeforeBhiDoorbell");
    KeMemoryBarrier();
    *published = TRUE;
    start = BootMilliseconds();
    if (!WcnBhiD1Submit(&m->io, (uint64_t)prefix->logical.QuadPart, prefix->length, id ? id : 1))
        return WcnIoFailed;

    delay.QuadPart = -100000;
    do {
        if (ProbeStopping(a)) return WcnCancelled;
        ee = bhi = UINT32_MAX;
        m->io.read(m, WcnBhi, WcnBhiStatus, &bhi);
        m->io.read(m, WcnBhi, WcnBhiExecEnv, &ee);
        status = WcnMmioRead(m, 0x48);
        result = WcnBhiD1Observe(bhi, ee, status, FALSE, BootMilliseconds() - start >= BhiTransferMs);
        if (result == WcnProgress)
            KeDelayExecutionThread(KernelMode, FALSE, &delay);
    } while (result == WcnProgress);
    if (result == WcnTransferError) TraceBootTransferError(m, ee);
    if (!ProbeRemoved(a)) TraceBootState(&a->bar, "BhiExit");
    TraceLoggingWrite(WcnTrace, "BhiTransferResult",
                      TraceLoggingUInt32(result, "Result"),
                      TraceLoggingHexUInt32(bhi, "BhiStatus"),
                      TraceLoggingHexUInt32(ee, "ExecutionEnvironment"),
                      TraceLoggingUInt32((ULONG)(BootMilliseconds() - start), "ElapsedMs"));
    return result;
}

enum { IpcrRxSlots = WcnIpcrSlots - 1, IpcrTxSlots = WcnIpcrSlots - 1, IpcrRxBytes = 4096,
       IpcrTxBytes = 8192, IpcrTimeoutMs = 5000, IpcrHelloRetryMs = 1000,
       M2TimeoutMs = 10000, M2ReadyTimeoutMs = 20000 };

typedef struct {
    WcnCommonBuffer ring[2], tx, rx;
    ULONG channel_db;
    unsigned tx_posted, tx_done, rx_done;
} WcnIpcr;


enum { DpReo = 0xa38000, DpWbm = 0xa34000, DpTcl = 0xa44000,
       DpLinkCount = 32768, DpLinkBytes = 128, DpLinkBankEntries = 8192,
       DpSptPages = 280, DpSptPageBytes = 4096 };
typedef struct {
    uint32_t base, head;
    uint16_t entries;
    uint8_t words, id, source;
} WcnDpRingSpec;

static const WcnDpRingSpec DpRings[] = {
    {DpWbm + 0xd3c, DpWbm + 0x30b8, DpLinkCount, 2, 120, 1},
    {DpWbm + 0x37c, DpWbm + 0x3010, 64, 8, 121, 1},
    {DpWbm + 0xe08, DpWbm + 0x30c8, 32768, 8, 128, 0},
    {DpWbm + 0xef8, DpWbm + 0x30d8, 32768, 8, 130, 0},
    {DpWbm + 0xf70, DpWbm + 0x30e0, 1024, 8, 131, 0},
    {DpWbm + 0xfe8, DpWbm + 0x30e8, 32768, 8, 132, 0},
    {DpTcl + 0x900, DpTcl + 0x2000, 512, 8, 24, 1},
    {DpTcl + 0x978, DpTcl + 0x2008, 512, 8, 25, 1},
    {DpTcl + 0x9f0, DpTcl + 0x2010, 512, 8, 26, 1},
    {DpReo + 0x4e4, DpReo + 0x3048, 2048, 8, 1, 0},
    {DpReo + 0x55c, DpReo + 0x3050, 2048, 8, 2, 0},
    {DpReo + 0x5d4, DpReo + 0x3058, 2048, 8, 3, 0},
    {DpReo + 0x64c, DpReo + 0x3060, 2048, 8, 4, 0},
    {DpReo + 0x8a4, DpReo + 0x3088, 128, 8, 0, 0},
    {DpReo + 0x304, DpReo + 0x3028, 32, 8, 16, 1},
    {DpReo + 0x28c, DpReo + 0x3020, 256, 12, 20, 1},
    {DpReo + 0xa84, DpReo + 0x30a8, 2048, 28, 21, 0}
};
enum { DpRingCount = ARRAYSIZE(DpRings), DpBanks = DpLinkCount / DpLinkBankEntries };
/* M7-1: REO_CMD (ring 20) and REO_STATUS (ring 21) in DpRings; M7ReoProbe checks the ids before it reads */
enum { M7RingReoCmd = 15, M7RingReoStatus = 16, M7ReoRawMax = 4 };
C_ASSERT(M7RingReoStatus < DpRingCount && WcnReoCmdWords == 12 && WcnReoStatusWords == 28);
/* M7-2: registers only from tools/reo-constants.ps1. REO_STATUS tp: qwz_hal_srng_setup (qwz.c:20112) puts the tp of a
   UMAC dst ring at its HP register + (HAL_REO1_RING_TP - HAL_REO1_RING_HP). Status poll: every 10 ms, 1 s at most. */
enum {
    M7RegReoCmdHp = WCN_HAL_SEQ_WCSS_UMAC_REO_REG + WCN_HAL_REO_CMD_HP,
    M7RegReoStatusTp = WCN_HAL_SEQ_WCSS_UMAC_REO_REG + WCN_HAL_REO_STATUS_HP + (WCN_HAL_REO1_RING_TP - WCN_HAL_REO1_RING_HP),
    M7ReoPollMs = 10, M7ReoPolls = 100, M7OpenTraceMax = 8
};
C_ASSERT(M7RegReoCmdHp == 0xa3b020 && M7RegReoStatusTp == 0xa3b0ac && DpReo == WCN_HAL_SEQ_WCSS_UMAC_REO_REG);
/* M7-3: disconnect limits (ath12k, reviewer 12.12), DEAUTH in mgmt slot 0 (the AUTH frame, long completed) with
   desc_id 2 (0 AUTH, 1 ASSOC_REQ). Status of M7Stop: 0 or the MGMT_TX status, else one of M7St*.
   Passive mpdu_start windows (build/ref-layout-m7-0.7.0.53.md): bytes 44..59 = info4, info5, info6, frame_ctrl,
   duration; bytes 80..95 = addr4, qos_ctrl, ht_ctrl, info7. */
enum {
    M7TxDrainMs = 500, M7DeauthMs = 1000, M7UnmapMs = 3000, M7DeleteRespMs = 3000, M7StoppedMs = 1000,
    M7DeauthDesc = 2, M7RawMax = 32, M7MpduTraceMax = 20, M7MpduFcWindow = 44, M7MpduQosWindow = 80,
    M7MpduWindowBytes = 16
};
#define M7StTimeout 0x80000001u
#define M7StSendFailed 0x80000002u
#define M7StAborted 0x80000003u
#define M7StTxError 0x80000004u
C_ASSERT(M7MpduQosWindow + M7MpduWindowBytes <= 120 && M7MpduFcWindow + M7MpduWindowBytes <= M7MpduQosWindow);

/* M7-1: Block Ack action frames of the AP by path (0 WMI MGMT_RX, 1 data rings); counted and logged.
   M7-5 (build/notes/reo-cmd.md, reviewer 13.12): after AUTHORIZE (authorized) an ADDBA Request or a DELBA goes to a
   queue that the M5aWait loop serves (M7BaService): REO UPDATE_RX_QUEUE {window, SSN} -> Success <= 1 s ->
   WMI PEER_REORDER_QUEUE_SETUP -> ADDBA Response by MGMT_TX in mgmt slot 1 (desc_id 3) -> MGMT_TX_COMPLETION
   <= 1 s, status 0. Before AUTHORIZE: ignored (before_auth). Repeat for an active TID: AddbaRepeat, no answer, stop.
   DELBA of the AP for an active TID: window 1 in REO + reorder setup window 1, session closed, stop. */
enum {
    M7BaPathMgmt, M7BaPathData, M7BaPaths, M7BaTraceMax = 32, M7NotDataRawMax = 8,
    M7BaQueueMax = 4, M7BaTids = 16, M7BaFrameRaw = 64, M7AddbaDesc = 3, M7AddbaSlot = 1, M7AddbaComplMs = 1000
};
typedef struct {
    WcnBaAction a;
    unsigned path;
    uint16_t bytes;
    uint64_t ms;
    uint8_t frame[M7BaFrameRaw];
} WcnBaQueued;
typedef struct {
    BOOLEAN active;
    uint8_t token, policy;
    uint16_t window, ssn, timeout;
    uint64_t start_ms, last_ms;          /* last_ms: the inactivity timer restart (timeout 0: no timer) */
} WcnBaTid;
typedef struct {
    unsigned kind[M7BaPaths][WcnBaKinds];
    unsigned traced, not_data_raw;
    /* M7-5 */
    BOOLEAN authorized, compl_seen;
    WcnMgmtTxCompl compl;                /* MGMT_TX_COMPLETION of desc_id M7AddbaDesc */
    unsigned queued, overflow, before_auth, repeats, delba_rx, delba_ignored, accepted, resp_sent, resp_acked;
    unsigned refused, rx_bad;     /* 0.7.0.64 (H1): delayed ADDBA refused; Block Ack frames with RX errors, not served */
    unsigned closed, reo_failed;
    uint16_t active_mask;
    WcnBaQueued q[M7BaQueueMax];
    WcnBaTid tid[M7BaTids];
    const char *result;                  /* the first BA stop, NULL while none */
} WcnBaSeen;

typedef struct {
    WcnCommonBuffer ring[DpRingCount], links[DpBanks], spt, memory[WcnWmiMemMax];
    uint8_t *ring_cpu[DpRingCount];      /* M5c1: each ring is followed by the pointer slot the card writes */
    /* M4a: RXDMA rings, each followed by its own head and tail pointer slots. */
    WcnCommonBuffer m4a[WcnM4aRingCount];
    uint32_t m4a_ring[WcnM4aRingCount], m4a_head[WcnM4aRingCount], m4a_tail[WcnM4aRingCount];
    uint8_t *m4a_cpu[WcnM4aRingCount];
    /* 0.7.0.30: refill buffers, one block per RX SPT page (512 x 2048 bytes). */
    WcnCommonBuffer rxbuf[(WcnRefillBuffers + WcnSptEntries - 1) / WcnSptEntries];
    uint8_t *rxbuf_cpu[(WcnRefillBuffers + WcnSptEntries - 1) / WcnSptEntries];
    uint64_t rxbuf_dma[(WcnRefillBuffers + WcnSptEntries - 1) / WcnSptEntries];
    uint32_t refill_head_posted;
    /* M5a2: REO queue descriptors of the BSS peer, tids 0..16 in one block (128-byte aligned). */
    WcnCommonBuffer reo;
    uint8_t *reo_cpu;
    uint32_t reo_dma;
    /* M5b: AUTH and ASSOC_REQ frames, WcnM5bFrameMax bytes each. */
    WcnCommonBuffer mgmt;
    uint8_t *mgmt_cpu;
    uint32_t mgmt_dma;
    /* M5c3: the block of transmit slots */
    WcnCommonBuffer tx;
    uint8_t *tx_cpu;
    uint32_t tx_dma;
    BOOLEAN dp_published, memory_published, m4a_published, reo_published, mgmt_published, tx_published;
    /* M7-1 (build/notes/reo-cmd.md): REO command state. A status that arrives without a command is logged raw,
       its tp is not moved. M7-2: one GET_QUEUE_STATS (M7ReoQueueStats); reo_cmd_hp / reo_status_tp: what we
       wrote to 0x3020 / 0x30ac (words), reo_status_taken: status entries we consumed. */
    WcnReoPending reo_pending;
    unsigned reo_turns;
    unsigned reo_probes, reo_nonzero, reo_status_seen, reo_raw_logged, reo_unexpected, reo_hp_bad;
    unsigned reo_not_expected, reo_status_taken, reo_cmd_ms, reo_polls;
    uint32_t reo_cmd_hp, reo_status_tp, reo_qs_mpdu, reo_qs_msdu;
    BOOLEAN reo_last_zero, reo_qs_ok;
    const char *reo_cmd_result;
    /* M7-4: PN check by REO on TID 0..15, one batch of UPDATE_RX_QUEUE after the PTK (M7ReoBatch), GET_QUEUE_STATS of
       TID 0 and 16 after ping. reo_last_expected: the last M7ReoProbe found both rings where we left them. */
    BOOLEAN reo_last_expected, reo_pn_done;
    const char *reo_pn_result;
    unsigned reo_pn_ok, reo_pn_us, reo_qs_us, reo_qs_count;
    uint64_t reo_qs_pn[2];               /* PN of TID 0 and TID 16, words 0 and 1 of GET_QUEUE_STATS_STATUS */
} WcnM3bDma;

typedef enum {
    M2FindServer, M2Phy, M2Register, M2Host, M2Memory, M2Target, M2RegDb, M2Board, M2M3, M2Ready,
    M3aIni, M3aCfg, M3aMode, M3aHtc
} WcnM2Stage;

typedef struct {
    PDMA_ADAPTER dma;
    WcnCommonBuffer memory[WlfwMaxSegments], m3, ce;
    WcnCeLayout ce_layout;
    WcnMappedBuffer ce_mapping;
    BOOLEAN ce_published;
    WcnM3bDma m3b_dma;
    uint32_t cmem, cmem_bytes;
    WcnWlfwMemory segments[WlfwMaxSegments];
    UCHAR *asset[WcnWlfwAssetCount];
    ULONG length[WcnWlfwAssetCount];
    unsigned segment_count, allocated;
    uint32_t board, file_offset, file_segment;
    uint16_t txn, pending;
    WcnM2Stage stage;
    int memory_ready, ready;
    uint64_t deadline;
    uint8_t body[WlfwMaxBody], frame[IpcrTxBytes];
    /* M5a1: strongest beacon of the chosen SSID (copied out of the CE buffer) and the decision. */
    uint8_t m5a_frame[1024];
    WcnBss m5a_bss;
    WcnM5aDecision m5a_dec;
    /* M5b: association response (copied out of the CE buffer) and the peer built from it. */
    uint8_t m5b_frame[1024];
    WcnM5bPeer m5b_peer;
    /* M6: secrets, wiped before the block is freed (RunMhiOpen) */
    uint8_t pmk[WcnPmkBytes];
    WcnWpa wpa;
    uint8_t wpa_reply[WcnWpaReplyMax];
    uint8_t *key_frame;                  /* the key of the last INSTALL_KEY in its CE buffer, until the card read it */
    unsigned key_ring, key_slot;         /* 0.7.0.64: its CE ring and slot (M6KeyFrameWipe) */
    uint64_t key_sent_us, key_wipe_max_us;
    unsigned key_wipes;
    unsigned key_wipes_forced;           /* wiped before the card was seen to read it: a new key frame, the park */
    WcnBaSeen ba;                        /* M7-1 */
    /* M7-6 (D5b R1): the QMI path of the cold session, kept for WLAN_MODE OFF; r1_halted: R1 stopped, nothing is
       written to the card after it (end of stage, M3bStart, RunIpcr) */
    WcnIpcr *ipcr;
    WcnWlfwEndpoint qmi_server;
    BOOLEAN qmi_server_valid, r1_halted;
    /* M7-10: the end of the window for WcnStopChip: link (secured + KeyUp), M7Disconnect done, context kept (park) */
    unsigned load_sys_err;
    WcnLoad load;
    BOOLEAN m7_link, m7_disconnected, m7_parkable;
} WcnM2;

static NTSTATUS M2CommonBuffer(PDMA_ADAPTER dma, WcnCommonBuffer *buffer, ULONG bytes,
                               ULONG alignment, uint8_t **cpu, uint64_t *address)
{
    uint64_t base;
    ULONG skip;
    buffer->length = bytes + alignment - 1;
    buffer->cpu = dma->DmaOperations->AllocateCommonBuffer(dma, buffer->length, &buffer->logical, TRUE);
    if (!buffer->cpu) return STATUS_INSUFFICIENT_RESOURCES;
    base = (uint64_t)buffer->logical.QuadPart;
    if (!WcnDmaRange32(base, buffer->length)) return STATUS_DEVICE_CONFIGURATION_ERROR;
    skip = (ULONG)((0u - base) & (alignment - 1));
    *cpu = (uint8_t *)buffer->cpu + skip;
    *address = base + skip;
    RtlZeroMemory(*cpu, bytes);
    return STATUS_SUCCESS;
}

static NTSTATUS M2AllocateMemory(WcnM2 *s)
{
    for (unsigned i = 0; i < s->segment_count; ++i) {
        ULONG align = PAGE_SIZE;
        uint8_t *cpu;
        NTSTATUS status;
        while (align < s->segments[i].size) align <<= 1;
        s->allocated = i + 1;
        status = M2CommonBuffer(s->dma, &s->memory[i], s->segments[i].size, align,
                                &cpu, &s->segments[i].address);
        TraceLoggingWrite(WcnTrace, "WlfwMemory",
                          TraceLoggingUInt32(i, "Index"),
                          TraceLoggingUInt32(s->segments[i].type, "Type"),
                          TraceLoggingUInt32(s->segments[i].size, "Bytes"),
                          TraceLoggingHexUInt64(s->segments[i].address, "DmaAddress"),
                          TraceLoggingNTStatus(status, "Status"));
        if (!NT_SUCCESS(status)) return status;
    }
    return STATUS_SUCCESS;
}

static void M1Stage(const char *stage, ULONG value)
{
    TraceLoggingWrite(WcnTrace, "M1Stage", TraceLoggingString(stage, "Stage"),
                      TraceLoggingHexUInt32(value, "Value"));
}

static void M1Packet(const char *direction, unsigned slot, const uint8_t *packet, unsigned bytes)
{
    enum { CaptureLimit = 1024 };
    static const char digits[] = "0123456789ABCDEF";
    char hex[2 * CaptureLimit + 1];
    unsigned count = bytes < CaptureLimit ? bytes : CaptureLimit;
    for (unsigned i = 0; i < count; ++i) {
        hex[2 * i] = digits[packet[i] >> 4];
        hex[2 * i + 1] = digits[packet[i] & 15u];
    }
    hex[2 * count] = '\0';
    TraceLoggingWrite(WcnTrace, "IpcrPacket", TraceLoggingString(direction, "Direction"),
                      TraceLoggingUInt32(slot, "Slot"), TraceLoggingUInt32(bytes, "Bytes"),
                      TraceLoggingString(hex, "Hex"), TraceLoggingUInt32(count, "CapturedBytes"));
}

static NTSTATUS AllocateIpcr(PDMA_ADAPTER dma, WcnIpcr *ipcr)
{
    WcnCommonBuffer *buffers[] = { &ipcr->ring[0], &ipcr->ring[1], &ipcr->tx, &ipcr->rx };
    const ULONG sizes[] = { WcnIpcrRingBytes, WcnIpcrRingBytes,
                            IpcrTxSlots * IpcrTxBytes, IpcrRxSlots * IpcrRxBytes };
    for (unsigned i = 0; i < ARRAYSIZE(buffers); ++i) {
        WcnCommonBuffer *buffer = buffers[i];
        buffer->length = sizes[i];
        buffer->cpu = dma->DmaOperations->AllocateCommonBuffer(dma, sizes[i], &buffer->logical, TRUE);
        if (!buffer->cpu) return STATUS_INSUFFICIENT_RESOURCES;
        if (!WcnDmaRange32((uint64_t)buffer->logical.QuadPart, sizes[i]) ||
            (i < 2 && ((uint64_t)buffer->logical.QuadPart & (WcnIpcrRingBytes - 1))))
            return STATUS_DEVICE_CONFIGURATION_ERROR;
        RtlZeroMemory(buffer->cpu, sizes[i]);
    }
    for (unsigned slot = 0; slot < IpcrRxSlots; ++slot) {
        if (WcnIpcrWriteTre((uint8_t *)ipcr->ring[1].cpu + slot * WcnMhiTreBytes,
            (uint64_t)ipcr->rx.logical.QuadPart + slot * IpcrRxBytes, IpcrRxBytes) != WcnOk)
            return STATUS_DEVICE_CONFIGURATION_ERROR;
    }
    return STATUS_SUCCESS;
}

static void M1Doorbell(WcnBootMmio *m, ULONG offset, uint64_t value)
{
    KeMemoryBarrier();
    if (WcnMmioWrite(m, WcnMmioSiteM1Doorbell, offset + 4, (ULONG)(value >> 32)))
        (void)WcnMmioWrite(m, WcnMmioSiteM1Doorbell, offset, (ULONG)value);
}

static WcnBootResult M1ReadyObserved(WcnAdapter *a, WcnM2 *s)
{
    WcnBootMmio *m = &a->bar.registers;
    uint32_t ee;
    ULONG status;
    if (ProbeStopping(a)) return WcnCancelled;
    status = WcnMmioRead(m, 0x48);
    if (s && status != MAXULONG && (status & WcnMhiSysErr)) {
        ++s->load_sys_err;
        TraceLoggingWrite(WcnTrace, "M7SysErrStatus", TraceLoggingHexUInt32(status, "MhiStatus"));
    }
    if (status == MAXULONG || (status & WcnMhiSysErr) ||
        !m->io.read(m, WcnBhi, WcnBhiExecEnv, &ee) || ee != WcnEeAmss)
        return WcnIoFailed;
    return (status & 0xff00u) == 0x200u ? WcnComplete : WcnProgress;
}

static WcnBootResult M1Ready(WcnAdapter *a)
{
    return M1ReadyObserved(a, NULL);
}

static void M1Wait(WcnAdapter *a)
{
    LARGE_INTEGER delay;
    delay.QuadPart = -100000;
    KeWaitForSingleObject(&a->boot_irq, Executive, KernelMode, FALSE, &delay);
}

static WcnBootResult M1StartChannel(WcnAdapter *a, WcnHostController *host,
                                    unsigned channel, uint64_t ring)
{
    WcnBootMmio *m = &a->bar.registers;
    uint64_t command, start = BootMilliseconds();
    if (WcnIpcrStartCommand(&host->host, channel, ring, &command) != WcnOk) return WcnBadInput;
    M1Stage("START", channel);
    M1Doorbell(m, 0x70, command + WcnMhiTreBytes);
    do {
        WcnEvent event;
        WcnBootResult ready = M1Ready(a);
        WcnResult polled;
        if (ready != WcnComplete) return ready == WcnProgress ? WcnIoFailed : ready;
        polled = WcnPollHostEvent(host, m, 0, &event);
        if (polled == WcnMissing) {
            M1Wait(a);
            continue;
        }
        if (polled != WcnOk || WcnMhiControlEventIsSysErr(&event)) return WcnIoFailed;
        polled = WcnIpcrCommandDone(&event, command);
        if (polled == WcnMissing) continue;
        TraceLoggingWrite(WcnTrace, "IpcrStartCompletion", TraceLoggingUInt32(channel, "Channel"),
                          TraceLoggingHexUInt64(event.pointer, "Pointer"),
                          TraceLoggingHexUInt32(event.data, "Data"));
        return polled == WcnOk ? WcnComplete : WcnTransferError;
    } while (BootMilliseconds() - start < IpcrTimeoutMs);
    M1Stage("START timeout", channel);
    return WcnTimedOut;
}

static int M1Send(WcnAdapter *a, WcnHostController *host, WcnIpcr *ipcr, const char *stage,
                  const uint8_t *frame, unsigned length)
{
    uint64_t ring = (uint64_t)ipcr->ring[0].logical.QuadPart;
    unsigned slot = ipcr->tx_posted;
    uint8_t *payload;
    if (slot >= IpcrTxSlots || length > IpcrTxBytes || M1Ready(a) != WcnComplete) return 0;
    payload = (uint8_t *)ipcr->tx.cpu + slot * IpcrTxBytes;
    if (WcnIpcrWriteTre((uint8_t *)ipcr->ring[0].cpu + slot * WcnMhiTreBytes,
                        (uint64_t)ipcr->tx.logical.QuadPart + slot * IpcrTxBytes, length) != WcnOk)
        return 0;
    RtlCopyMemory(payload, frame, length);
    M1Packet("TX", slot, payload, length);
    M1Stage(stage, length);
    ++ipcr->tx_posted;
    WcnIpcrSetWriteSlot(&host->host, WcnIpcrTx, ring, ipcr->tx_posted);
    M1Doorbell(&a->bar.registers, ipcr->channel_db + 8 * WcnIpcrTx,
                ring + ipcr->tx_posted * WcnMhiTreBytes);
    return 1;
}


typedef struct {
    WcnAdapter *adapter;
    BOOLEAN wake_held;
    ULONG wake_db;
} WcnCeMmio;

/* The Open worker owns window selection and register I/O. ISR/DPC only signal it. */
static BOOLEAN CeReadBar(WcnCeMmio *io, uint32_t offset, uint32_t address,
                         uint32_t selector, uint32_t *value)
{
    WcnAdapter *a = io->adapter;
    *value = WcnMmioRead(&a->bar.registers, offset);
    if (*value != UINT32_MAX) return TRUE;
    TraceLoggingWrite(WcnTrace, "CeMmioLost",
                      TraceLoggingHexUInt32(address, "Register"),
                      TraceLoggingUInt32(selector & 63u, "Bank"),
                      TraceLoggingBoolean(io->wake_held, "RuntimeWakeHeld"));
    return FALSE;
}

static BOOLEAN CeAccess(WcnCeMmio *io, uint32_t address, uint32_t *value, BOOLEAN write)
{
    WcnAdapter *a = io->adapter;
    uint32_t offset, selector, readback;
    if (ProbeStopping(a) || !WcnCeMapRegister(address, a->bar.length, &offset, &selector) ||
        (address >= WcnCeWakeThreshold && !io->wake_held)) return FALSE;
    if (selector) {
        if (!WcnMmioWrite(&a->bar.registers, WcnMmioSiteCeWindow, WcnCeWindowSelect, selector)) return FALSE;
        if (!CeReadBar(io, WcnCeWindowSelect, address, selector, &readback) ||
            (readback & 0x4000003fu) != selector) return FALSE;
    }
    if (!write) return CeReadBar(io, offset, address, selector, value);
    return (BOOLEAN)WcnMmioWrite(&a->bar.registers, WcnMmioSiteCeWrite, offset, *value);
}

static BOOLEAN CeWrite(WcnCeMmio *io, uint32_t address, uint32_t value)
{
    return CeAccess(io, address, &value, TRUE);
}

static BOOLEAN CeWake(WcnCeMmio *io)
{
    WcnAdapter *a = io->adapter;
    WcnBootMmio *m = &a->bar.registers;
    LARGE_INTEGER delay;
    uint32_t channel_db, flush;
    enum { ForceWake = 0x3004, ChannelDbOffset = 0x18, WakeChannel = 127 };
    if (a->bar.length < 2 * WcnCeWindow || M1Ready(a) != WcnComplete ||
        !CeReadBar(io, ChannelDbOffset, ChannelDbOffset, 0, &channel_db) ||
        channel_db < 0x100 || (channel_db & 7) ||
        channel_db > WcnCeWindow - (WakeChannel + 1) * 8) return FALSE;
    io->wake_db = channel_db + WakeChannel * 8;
    M1Doorbell(m, io->wake_db, 1);
    io->wake_held = TRUE;
    if (!CeWrite(io, ForceWake, 1) || !CeAccess(io, ForceWake, &flush, FALSE)) return FALSE;
    delay.QuadPart = -50000; /* 5 ms after asserting the PCIe-local wake request. */
    KeDelayExecutionThread(KernelMode, FALSE, &delay);
    return M1Ready(a) == WcnComplete;
}

static BOOLEAN CeInitRing(WcnCeMmio *io, WcnCeRing *r, uint32_t dma, BOOLEAN *published)
{
    WcnAdapter *a = io->adapter;
    const WcnCeMsiEntry *msi = NULL;
    unsigned message = WcnCeMsi(a->ce_msi_count, r->pipe);
    BOOLEAN status = r->kind == WcnCeStatus;
    uint32_t base = r->base, readback;
    uint32_t id = r->words + (status ? (100u + r->pipe) << 8 : 0u);
    uint32_t irq = 0;

    if (message != UINT32_MAX && a->ce_msi[message - WcnCeFirstMsi].address)
        msi = &a->ce_msi[message - WcnCeFirstMsi];
    if (msi && r->kind != WcnCeRx) irq = r->words;
    if (msi && status) irq |= (4096u / 8) << 16;
    if (msi && r->kind == WcnCeRx) irq = 1024u << 16;

    if (r->kind == WcnCeRx) {
        if (!CeAccess(io, base + 0xb0, &readback, FALSE) ||
            !CeWrite(io, base + 0xb0, (readback & 0xffff0000u) | WcnCeRxBytes)) return FALSE;
    }

    /* Once the base can reach hardware, keep the entire arena through power-off. */
    *published = TRUE;
    if (!CeWrite(io, base, dma + (uint32_t)r->descriptors) ||
        !CeWrite(io, base + 0x04, (r->slots * r->words) << 8) ||
        !CeWrite(io, base + 0x08, id) ||
        !CeWrite(io, base + (status ? 0x14 : 0x1c), dma + (uint32_t)r->writeback) ||
        !CeWrite(io, base + (status ? 0x18 : 0x20), 0) ||
        !CeWrite(io, base + (status ? 0x24 : 0x30), irq) ||
        (!status && !CeWrite(io, base + 0x34,
                             msi && r->kind == WcnCeRx ? r->slots - 3 : 0)) ||
        !CeWrite(io, base + 0x48, msi ? (uint32_t)msi->address : 0) ||
        !CeWrite(io, base + 0x50, msi ? msi->data : 0) ||
        !CeWrite(io, base + 0x4c, msi ? 0x100u | (uint32_t)(msi->address >> 32) : 0) ||
        !CeWrite(io, r->head, 0) || !CeWrite(io, r->head + 4, 0) ||
        !CeWrite(io, base + 0x10, (1u << 6) | (status ? 0u : 2u)) ||
        !CeAccess(io, base + 0x10, &readback, FALSE) || !(readback & (1u << 6))) return FALSE;

    TraceLoggingWrite(WcnTrace, "CeRingInitialized",
                      TraceLoggingUInt32(r->pipe, "Pipe"),
                      TraceLoggingUInt32(r->kind, "Kind"),
                      TraceLoggingHexUInt32(base, "Registers"),
                      TraceLoggingUInt32(r->slots, "Slots"),
                      TraceLoggingUInt32(msi ? message : UINT32_MAX, "MessageId"),
                      TraceLoggingUInt32(msi ? msi->vector : UINT32_MAX, "Vector"));
    return TRUE;
}


static BOOLEAN M3bDpRing(WcnCeMmio *io, const WcnDpRingSpec *r, uint32_t address, uint32_t pointer)
{
    uint32_t b = r->base, readback;
    uint32_t id = r->words | (r->source ? 0u : (uint32_t)r->id << 8);
    uint32_t misc = 0x40u | (r->source ? 2u : 0u) | (r->id == 120 ? 1u : 0u);
    if (!CeWrite(io, b, address) || !CeWrite(io, b + 4, ((uint32_t)r->entries * r->words) << 8) ||
        !CeWrite(io, b + 8, id) || !CeWrite(io, b + 0x4c, 0) ||
        !CeWrite(io, b + (r->source ? 0x30u : 0x24u), 0) ||
        (r->source && !CeWrite(io, b + 0x34, 0)) ||
        (r->id != 120 && (!CeWrite(io, b + (r->source ? 0x1cu : 0x14u), pointer) ||
                          !CeWrite(io, b + (r->source ? 0x20u : 0x18u), 0))) ||
        !CeWrite(io, r->head, 0) || !CeWrite(io, r->head + 4, 0) ||
        !CeWrite(io, b + 0x10, misc) || !CeAccess(io, b + 0x10, &readback, FALSE))
        return FALSE;
    if (!(readback & 0x40)) return FALSE;
    TraceLoggingWrite(WcnTrace, "DpRingInitialized", TraceLoggingUInt8(r->id, "RingId"),
                      TraceLoggingHexUInt32(r->base, "Register"), TraceLoggingUInt16(r->entries, "Slots"),
                      TraceLoggingUInt8(r->words, "EntryWords"), TraceLoggingHexUInt32(address, "Dma"));
    return TRUE;
}

static BOOLEAN M3bPrepareDp(WcnCeMmio *io, WcnM2 *s)
{
    uint32_t ring_dma[DpRingCount], pointer_dma[DpRingCount], readback, *idle = NULL;
    uint8_t *cpu;
    uint64_t address, spt;
    const uint32_t cookie_cfg = 0x10u | (19u << 8) | (8u << 13) | (1u << 18);
    WcnM3bDma *dma = &s->m3b_dma;
    WcnReoPendingReset(&dma->reo_pending);   /* M7-2: rings start at 0 here, so does what we wrote to them */
    dma->reo_turns = dma->reo_cmd_hp = dma->reo_status_tp = 0;
    dma->reo_status_taken = dma->reo_status_seen = dma->reo_raw_logged = 0;
    dma->reo_last_zero = dma->reo_qs_ok = FALSE;
    dma->reo_cmd_result = dma->reo_pn_result = NULL;
    dma->reo_last_expected = dma->reo_pn_done = FALSE;
    dma->reo_pn_ok = dma->reo_pn_us = dma->reo_qs_us = dma->reo_qs_count = 0;
    dma->reo_qs_pn[0] = dma->reo_qs_pn[1] = 0;
    if (!s->cmem || (s->cmem & 4095u) || s->cmem_bytes < DpSptPages * 4 ||
        s->cmem >= (WcnCeWindow << 6) - DpSptPages * 4) return FALSE;
    if (!NT_SUCCESS(M2CommonBuffer(s->dma, &dma->spt, DpSptPages * DpSptPageBytes,
                                    DpSptPageBytes, &cpu, &spt))) return FALSE;
    for (unsigned i = 0; i < DpRingCount; ++i) {
        const WcnDpRingSpec *r = &DpRings[i];
        ULONG bytes = (ULONG)r->entries * r->words * 4;
        if (!NT_SUCCESS(M2CommonBuffer(s->dma, &dma->ring[i], bytes + 4,
                                        WcnCeAlignment, &cpu, &address))) return FALSE;
        dma->ring_cpu[i] = cpu;
        ring_dma[i] = (uint32_t)address;
        pointer_dma[i] = (uint32_t)(address + bytes);
        if (r->id == 120) idle = (uint32_t *)cpu;
        if (r->id == 20) {
            /* The REO command number starts at one, even while the ring is empty. */
            for (unsigned slot = 0; slot < r->entries; ++slot)
                ((uint32_t *)cpu)[slot * r->words + 2] = slot + 1;
        }
    }

    /* Split the idle link descriptors into banks. The last ring slot is reserved. */
    for (unsigned bank = 0; bank < DpBanks; ++bank) {
        unsigned first = DpLinkBankEntries * bank;
        if (!NT_SUCCESS(M2CommonBuffer(s->dma, &dma->links[bank], DpLinkBankEntries * DpLinkBytes,
                                        DpLinkBytes, &cpu, &address))) return FALSE;
        for (unsigned j = 0; j < DpLinkBankEntries && first + j < DpLinkCount - 1; ++j) {
            uint32_t cookie = ((0x4000u + j) << 3) | bank;
            idle[(first + j) * 2] = (uint32_t)address + j * DpLinkBytes;
            idle[(first + j) * 2 + 1] = (cookie << 12) | (1u << 8);
        }
    }
    KeMemoryBarrier();
    dma->dp_published = TRUE;
    for (unsigned i = 0; i < DpRingCount; ++i)
        if (!M3bDpRing(io, &DpRings[i], ring_dma[i], pointer_dma[i])) return FALSE;
    if (!CeWrite(io, DpRings[0].head, (DpLinkCount - 1) * 2)) return FALSE;

    /* SPT entries stay zero until a later milestone posts host RX/TX buffers. */
    for (unsigned i = 0; i < DpSptPages; ++i) {
        if (!CeWrite(io, s->cmem + i * 4, (uint32_t)(spt >> 12) + i)) return FALSE;
    }
    if (!CeWrite(io, DpReo + 0x50, s->cmem) ||
        !CeWrite(io, DpReo + 0x54, cookie_cfg | (3u << 19)) ||
        !CeWrite(io, DpWbm + 0x40, s->cmem) || !CeWrite(io, DpWbm + 0x44, cookie_cfg) ||
        !CeAccess(io, DpWbm + 0x90, &readback, FALSE) ||
        !CeWrite(io, DpWbm + 0x90, readback | 0x0b) ||
        !CeAccess(io, DpWbm + 0x94, &readback, FALSE) ||
        !CeWrite(io, DpWbm + 0x94, readback | 0x110) ||
        !CeAccess(io, DpReo, &readback, FALSE) || !CeWrite(io, DpReo, readback | 0x0c) ||
        !CeAccess(io, DpReo + 0xb7c, &readback, FALSE) ||
        !CeWrite(io, DpReo + 0xb7c, readback & ~(0xffu << 17)) ||
        !CeWrite(io, DpReo + 0x0c, 0x43214321) ||
        !CeWrite(io, DpReo + 0x10, 0x43214321)) return FALSE;
    for (unsigned i = 0; i < 4; ++i) {
        if (!CeWrite(io, DpReo + 0xb08 + i * 4, i == 3 ? 100000 : 40000)) return FALSE;
    }
    if (!CeAccess(io, DpReo, &readback, FALSE)) return FALSE;
    TraceLoggingWrite(WcnTrace, "DpPrepared", TraceLoggingUInt32(DpRingCount, "Rings"),
                      TraceLoggingHexUInt32(s->cmem, "Cmem"),
                      TraceLoggingUInt32(DpSptPages, "SptPages"),
                      TraceLoggingUInt32(DpLinkCount - 1, "IdleLinks"),
                      TraceLoggingUInt32(512, "NativeRxDescriptorBytes"));
    return TRUE;
}


typedef enum {
    HtcWaitReady, HtcSendHtt, HtcWaitHtt, HtcSendWmi, HtcWaitWmi, HtcSetup,
    WmiWaitService, WmiSendInit, WmiWaitReady, WmiSendDbs, WmiWaitDbs,
    HttSendVersion, HttWaitVersion, M4aPrepare, M4aSend, M4aWait, M4bSend, M4cSend, M4cWait,
    M4dSend, M4dWait, M5aSend, M5aWaitResp, M5aWait, M5a2Send, M5a2WaitMap, M5bSend, M5bWait, M3bDone
} WcnM3bStage;

enum { M4aMessages = WcnM4aRingCount + 2, M4aWaitMs = 2000, M4cWaitMs = 2000, M4bCreditWaitMs = 3000,
       M4dWaitMs = 25000, M4dMgmtTraceMax = 50,
       M5aRespWaitMs = 1000,    /* qwz_mac_vdev_setup_sync: tsleep 1 s (qwz.c:21842) */
       M5cEventTraceMax = 50,  /* M5c3: WMI and HTT events traced after the link is up */
       M5cRxTraceMax = 50, M5cRxRawMax = 5, M5cTxTraceMax = 50,
       M6EapolTraceMax = 50,
       M6ProtectedTraceMax = 5, /* M6: header and 8 bytes of the first encrypted frames, unicast and group */
       M6PnTraceMax = 5,        /* M6 step 5a: packet number of the first encrypted frames, unicast and group */
       M6PnDropTraceMax = 50,   /* M6 0.7.0.49: M6PnDrop events, unicast candidates and drops (0.7.0.64: all reasons) */
       M6PnFormatTraceMax = 8,  /* M6 0.7.0.64: M6PnFormat events with the raw descriptor (CLAUDE.md 5) */
       M6RekeyTraceMax = 50,    /* M6 step 5b: M6RekeyG1 events (every EAPOL frame after the keys are up) */
       M6Group2 = 12,           /* tx_eapol: group message 2 */
       M7R0BhieOffset = 0x224,  /* M7 R0: BHIe base read on this card (0.7.0.46); D5b stops on any other */
       M6TxBadRunMax = 3,       /* M6: so many frames in a row that the card did not deliver end the stage */
       M5cTxStuckMs = 5000,     /* M5c3: a frame without a completion for longer ends the stage */
       M5cExceptMax = 100,      /* M5c3: entries of REO2SW0 (128) and WBM2SW3 (1024) that end the stage: */
       M5cWbmErrMax = 1000,     /* their buffers do not come back */
       M7ErrRawMax = 32,        /* M7-4: ReoErrRaw events per error ring */
       M5aFrameMax = 1024,
       M5a2MapWaitMs = 3000,    /* qwz_peer_create: tsleep 3 s for PEER_MAP (qwz.c:22679-22688) */
       M5bFrameWaitMs = 5000,   /* IEEE80211_TRANS_WAIT (net80211 node.h:39) */
       M5bConfWaitMs = 1000,    /* qwz_assoc/qwz_run: tsleep 1 s for PEER_ASSOC_CONF */
       M5aExpectedMhz = 5220 }; /* reviewer 0.7.0.35: the BSS of M5a1, 11NA_HT40 */

C_ASSERT(sizeof(((WcnM2 *)0)->m5a_frame) == M5aFrameMax);
C_ASSERT(sizeof(((WcnM2 *)0)->m5b_frame) == M5aFrameMax);

/* M4d1 scan state: SCAN_EVENT and MGMT_RX seen while waiting for COMPLETED. */
typedef struct {
    uint64_t sent_ms;
    uint32_t events;          /* OR of SCAN_EVENT event_type */
    uint32_t reason;          /* reason of the terminal event */
    unsigned scan_events, mgmt_rx, beacons, malformed, target[2];
    BOOLEAN done;
    /* M5a1: BSS choice over the scan rounds (exact SSID, largest SNR). */
    const uint8_t *ssid;      /* WcnAdapter.ssid: open hotspot; BSSID and channel are taken from the scan */
    uint32_t ssid_len;
    unsigned round, ssid_frames, ssid_rejected, ssid_too_long;
    unsigned after_up;        /* M5c3: events received with the link up, traced up to M5cEventTraceMax */
    BOOLEAN best_found;
    uint32_t best_snr, best_freq, best_len;
    uint8_t *best_frame;      /* WcnM2.m5a_frame, M5aFrameMax bytes */
    /* M5a1: VDEV_START_RESP */
    BOOLEAN resp_seen, resp_short;
    unsigned resp_malformed;
    WcnVdevStartResp resp;
    /* M5a2: PEER_MAP for the BSS peer (qwz_peer_map_event: same MAC and vdev, else ignored) */
    const uint8_t *peer_mac;  /* WcnM2.m5a_bss.bssid once PEER_CREATE is sent */
    BOOLEAN map_seen;
    unsigned maps_ignored, map_short, unmaps;
    WcnPeerMap map;
    /* M5b: frames from the BSSID, MGMT_TX_COMPLETION (desc_id 0 AUTH, 1 ASSOC_REQ), PEER_ASSOC_CONF */
    BOOLEAN m5b_active, auth_seen, assoc_seen, conf_seen;
    unsigned m5b_sent, deauths, m5b_malformed, rx_errors, confs;
    BOOLEAN compl_seen[2];
    WcnMgmtTxCompl compl[2];
    WcnM5bRx auth, assoc, deauth;
    uint8_t *assoc_frame;     /* WcnM2.m5b_frame, M5aFrameMax bytes */
    uint32_t assoc_len;
    /* M6 step 3: an INSTALL_KEY was sent (events are logged without content), its answer */
    BOOLEAN keyed, key_bad;
    unsigned key_new;
    WcnInstallKeyDone key_done;
    WcnKeyWait key_wait;      /* 0.7.0.64 (H1): the answer awaited; any other changes nothing (key_wait.foreign) */
    /* passive counters (stage >= M4bSend): CE2 status backlog and the gap between poll passes */
    unsigned ce2_max, ce2_stage, gap_max_ms, gap_stage;
    WcnBaSeen *ba;            /* M7-1: WcnM2.ba */
    uint64_t up_ms;           /* M7-1: link up (WcnM5c.up_ms), 0 before */
    /* M7-3: answers to the disconnect while m7_active; m7_raw: WMI/HTT receives still logged raw */
    BOOLEAN m7_active, m7_compl_seen, m7_unmap_seen, m7_del_seen, m7_stopped_seen;
    unsigned m7_raw, m7_unmaps_other, m7_del_other, m7_stopped_other, m7_bad;
    WcnMgmtTxCompl m7_compl;
    WcnPeerUnmap m7_unmap;
    uint32_t m7_del_vdev, m7_stopped_vdev;
    uint8_t m7_del_mac[6];
} WcnM4dState;

/* M4d2 success targets: BSSID, SSID and frequency of the owner's access point (both bands). */
static const struct {
    uint8_t bssid[6];
    char ssid[8];
    uint32_t mhz;
} M4dTargets[2] = {
    {{0x02, 0x00, 0x00, 0x00, 0x00, 0x04}, "LINK 2", 2437},
    {{0x02, 0x00, 0x00, 0x00, 0x00, 0x05}, "LINK 5", 5220},
};

/* M7-1: a Block Ack action frame from the AP (addr2 = BSSID), seen on WMI MGMT_RX or in a data ring. Counted by
   path and kind; the first M7BaTraceMax with the decoded fields and up to 64 raw bytes. Never answered: no ADDBA
   Response, no REO command. FALSE: not a category 3 action frame (the caller goes on as before). */
static BOOLEAN M7BaFrame(WcnBaSeen *ba, unsigned path, const uint8_t *frame, size_t bytes, BOOLEAN to_us,
                         uint32_t rx_status, uint64_t up_ms)
{
    WcnBaAction b;
    int kind = WcnBaParse(frame, bytes, &b);
    if (kind == WcnBaNone) return FALSE;
    ++ba->kind[path][kind];
    /* M7-5: to this station, after AUTHORIZE: served by M7BaService (ADDBA before AUTHORIZE: ignored, net80211
       input.c:3033-3035; a DELBA then has no session to close) */
    if ((kind == WcnBaAddbaReq || kind == WcnBaDelba) && to_us) {
        if (!ba->authorized) {
            if (kind == WcnBaAddbaReq) ++ba->before_auth;
        } else if (ba->queued >= M7BaQueueMax) {
            ++ba->overflow;
        } else {
            WcnBaQueued *q = &ba->q[ba->queued++];
            q->a = b;
            q->path = path;
            q->bytes = (uint16_t)(bytes > M7BaFrameRaw ? M7BaFrameRaw : bytes);
            q->ms = BootMilliseconds();
            RtlCopyMemory(q->frame, frame, q->bytes);
        }
    }
    if (ba->traced >= M7BaTraceMax) return TRUE;
    ++ba->traced;
    TraceLoggingWrite(WcnTrace, "BaAction", TraceLoggingString(path == M7BaPathData ? "Data" : "MgmtRx", "Path"),
                      TraceLoggingString(WcnBaName(kind), "Kind"), TraceLoggingUInt32(ba->kind[path][kind], "Index"),
                      TraceLoggingBoolean(to_us, "ToUs"), TraceLoggingHexUInt32(rx_status, "RxStatus"),
                      TraceLoggingUInt32(up_ms ? (ULONG)(BootMilliseconds() - up_ms) : 0, "AfterUpMs"),
                      TraceLoggingUInt8(b.category, "Category"), TraceLoggingUInt8(b.action, "Action"),
                      TraceLoggingUInt8(b.token, "Token"), TraceLoggingUInt8(b.tid, "Tid"),
                      TraceLoggingUInt16(b.bufsz, "BufSize"), TraceLoggingUInt16(b.timeout, "Timeout"),
                      TraceLoggingUInt16(b.ssn, "Ssn"), TraceLoggingUInt16(b.status, "Status"),
                      TraceLoggingUInt16(b.reason, "Reason"), TraceLoggingUInt8(b.initiator, "Initiator"),
                      TraceLoggingUInt8(b.amsdu, "Amsdu"), TraceLoggingUInt8(b.policy, "Immediate"),
                      TraceLoggingHexUInt16(b.params, "Params"), TraceLoggingUInt32((ULONG)bytes, "Bytes"),
                      TraceLoggingBinary(frame, (ULONG)(bytes > 64 ? 64 : bytes), "Frame64"));
    return TRUE;
}

static void M4dHandle(WcnM4dState *d, uint32_t id, const uint8_t *body, size_t bytes)
{
    ULONG elapsed = (ULONG)(BootMilliseconds() - d->sent_ms);
    if (id == WcnWmiEvScan) {
        WcnScanEvent ev;
        if (!WcnM4dScanEvent(body, bytes, &ev)) {
            ++d->malformed;
            return;                   /* raw bytes are already in WmiRx */
        }
        ++d->scan_events;
        d->events |= ev.event_type;
        TraceLoggingWrite(WcnTrace, "M4dScanEvent", TraceLoggingHexUInt32(ev.event_type, "EventType"),
                          TraceLoggingUInt32(ev.reason, "Reason"),
                          TraceLoggingUInt32(ev.channel_freq, "ChannelFreq"),
                          TraceLoggingUInt32(ev.scan_req_id, "ScanReqId"),
                          TraceLoggingHexUInt32(ev.scan_id, "ScanId"), TraceLoggingUInt32(ev.vdev_id, "VdevId"),
                          TraceLoggingUInt32(elapsed, "ElapsedMs"));
        if (ev.scan_id == WcnScanId &&
            (ev.event_type & (WcnScanEvCompleted | WcnScanEvStartFailed | WcnScanEvDequeued))) {
            d->reason = ev.reason;
            d->done = TRUE;
        }
    } else {
        WcnMgmtRx rx;
        int target = -1;
        ULONG raw;
        if (!WcnM4dMgmtRx(body, bytes, &rx)) {
            ++d->malformed;
            return;
        }
        ++d->mgmt_rx;
        if (rx.has_ssid && (rx.fc & 0xFC) == 0x80) ++d->beacons;
        for (int i = 0; i < 2; ++i) {
            size_t len = strlen(M4dTargets[i].ssid);
            if (rx.has_ssid && rx.chan_freq == M4dTargets[i].mhz && RtlEqualMemory(rx.bssid, M4dTargets[i].bssid, 6) &&
                rx.ssid_len == len && RtlEqualMemory(rx.ssid, M4dTargets[i].ssid, len)) {
                target = i;
                ++d->target[i];
            }
        }
        if (rx.has_ssid && rx.ssid_len == d->ssid_len && RtlEqualMemory(rx.ssid, d->ssid, d->ssid_len)) {
            /* M5a1 candidate: parsed as ieee80211_recv_probe_resp; the strongest (SNR) accepted frame wins. */
            WcnBss bss;
            int parsed = WcnM5aParseBss(rx.frame, rx.buf_len, rx.chan_freq, &bss);
            BOOLEAN taken = FALSE;
            ++d->ssid_frames;
            if (parsed != WcnBssOk) {
                ++d->ssid_rejected;
            } else if (rx.buf_len > M5aFrameMax) {
                ++d->ssid_too_long;   /* not truncated: a cut frame could hide HT elements */
            } else if (!d->best_found || rx.snr > d->best_snr) {
                RtlCopyMemory(d->best_frame, rx.frame, rx.buf_len);
                d->best_len = rx.buf_len;
                d->best_snr = rx.snr;
                d->best_freq = rx.chan_freq;
                d->best_found = TRUE;
                taken = TRUE;
            }
            TraceLoggingWrite(WcnTrace, "M5aCandidate", TraceLoggingUInt32(d->round, "Round"),
                              TraceLoggingUInt32(d->ssid_frames, "Index"),
                              TraceLoggingBinary(rx.bssid, 6, "Bssid"),
                              TraceLoggingHexUInt16(rx.fc, "FrameControl"),
                              TraceLoggingUInt32(rx.chan_freq, "ChanFreq"), TraceLoggingUInt32(rx.snr, "Snr"),
                              TraceLoggingInt32(rx.rssi, "Rssi"), TraceLoggingUInt32(rx.buf_len, "BufLen"),
                              TraceLoggingInt32(parsed, "Parse"), TraceLoggingBoolean(taken, "Taken"));
        }
        if (d->mgmt_rx > M4dMgmtTraceMax) return;
        raw = rx.buf_len > 64 ? 64 : rx.buf_len;
        TraceLoggingWrite(WcnTrace, "M4dMgmtRx", TraceLoggingUInt32(d->mgmt_rx, "Index"),
                          TraceLoggingHexUInt16(rx.fc, "FrameControl"),
                          TraceLoggingBinary(rx.bssid, 6, "Bssid"),
                          TraceLoggingCountedString((const char *)rx.ssid, rx.ssid_len, "Ssid"),
                          TraceLoggingBoolean(rx.has_ssid != 0, "HasSsid"),
                          TraceLoggingUInt32(rx.chan_freq, "ChanFreq"), TraceLoggingUInt32(rx.channel, "Channel"),
                          TraceLoggingUInt32(rx.snr, "Snr"), TraceLoggingInt32(rx.rssi, "Rssi"),
                          TraceLoggingUInt32(rx.rate, "Rate"), TraceLoggingUInt32(rx.phy_mode, "PhyMode"),
                          TraceLoggingHexUInt32(rx.status, "Status"), TraceLoggingUInt32(rx.buf_len, "BufLen"),
                          TraceLoggingInt32(target, "Target"), TraceLoggingUInt32(elapsed, "ElapsedMs"),
                          TraceLoggingBinary(rx.frame, raw, "Frame64"));
    }
}

/* M5b events: 1 = taken, 0 = left to the generic path. Every body is already raw in WmiRx. */
/* M7-3: answers to the disconnect. FALSE: not one of them, or not decodable (the caller logs it raw). */
static BOOLEAN M7Handle(WcnM4dState *d, uint32_t id, const uint8_t *body, size_t bytes)
{
    uint32_t vdev = 0;
    uint8_t mac[6] = {0};
    if (id == WcnWmiEvMgmtTxCompl) {
        WcnMgmtTxCompl c;
        if (!WcnM5bTxCompl(body, bytes, &c) || c.desc_id != M7DeauthDesc) return FALSE;
        TraceLoggingWrite(WcnTrace, "M7DeauthCompl", TraceLoggingUInt32(c.desc_id, "DescId"),
                          TraceLoggingUInt32(c.status, "Status"), TraceLoggingUInt32(c.pdev_id, "PdevId"),
                          TraceLoggingUInt32(c.ppdu_id, "PpduId"), TraceLoggingInt32((int32_t)c.ack_rssi, "AckRssi"));
        if (!d->m7_compl_seen) {
            d->m7_compl = c;
            d->m7_compl_seen = TRUE;
        }
        return TRUE;
    }
    if (id == WcnWmiEvPeerDeleteResp) {
        BOOLEAN match;
        if (!WcnM7PeerDeleteResp(body, bytes, &vdev, mac)) {
            ++d->m7_bad;
            return FALSE;
        }
        match = vdev == 0 && d->peer_mac && RtlEqualMemory(mac, d->peer_mac, 6);
        TraceLoggingWrite(WcnTrace, "M7PeerDeleteResp", TraceLoggingUInt32(vdev, "VdevId"),
                          TraceLoggingBinary(mac, 6, "Mac"), TraceLoggingBoolean(match, "Matches"));
        if (match && !d->m7_del_seen) {
            d->m7_del_seen = TRUE;
            d->m7_del_vdev = vdev;
            RtlCopyMemory(d->m7_del_mac, mac, 6);
        } else {
            ++d->m7_del_other;
        }
        return TRUE;
    }
    if (id == WcnWmiEvVdevStopped) {
        if (!WcnM7VdevStopped(body, bytes, &vdev)) {
            ++d->m7_bad;
            return FALSE;
        }
        TraceLoggingWrite(WcnTrace, "M7VdevStopped", TraceLoggingUInt32(vdev, "VdevId"),
                          TraceLoggingBoolean(vdev == 0, "Matches"));
        if (vdev == 0 && !d->m7_stopped_seen) {   /* qwz_vdev_stopped_event: any vdev wakes the waiter */
            d->m7_stopped_seen = TRUE;
            d->m7_stopped_vdev = vdev;
        } else {
            ++d->m7_stopped_other;
        }
        return TRUE;
    }
    return FALSE;
}

static BOOLEAN M5bHandle(WcnM4dState *d, uint32_t id, const uint8_t *body, size_t bytes, const uint8_t *mac)
{
    if (id == WcnWmiEvMgmtTxCompl) {
        WcnMgmtTxCompl c;
        if (!WcnM5bTxCompl(body, bytes, &c)) {
            ++d->m5b_malformed;
            return FALSE;
        }
        TraceLoggingWrite(WcnTrace, "M5bTxCompl", TraceLoggingUInt32(c.desc_id, "DescId"),
                          TraceLoggingUInt32(c.status, "Status"), TraceLoggingUInt32(c.pdev_id, "PdevId"),
                          TraceLoggingUInt32(c.ppdu_id, "PpduId"), TraceLoggingInt32((int32_t)c.ack_rssi, "AckRssi"));
        if (c.desc_id < 2) {
            d->compl[c.desc_id] = c;
            d->compl_seen[c.desc_id] = TRUE;
        } else if (c.desc_id == M7AddbaDesc && d->ba && !d->ba->compl_seen) {
            d->ba->compl = c;                /* M7-5: the ADDBA Response */
            d->ba->compl_seen = TRUE;
        }
        return TRUE;
    }
    if (id == WcnWmiEvInstallKeyCompl) {
        WcnInstallKeyDone k;
        BOOLEAN taken;
        if (!WcnInstallKeyCompl(body, bytes, &k)) {
            ++d->m5b_malformed;
            d->key_bad = TRUE;
            return FALSE;
        }
        taken = WcnKeyWaitTake(&d->key_wait, &k) != 0;
        TraceLoggingWrite(WcnTrace, "M6KeyEvent", TraceLoggingUInt32(k.vdev, "VdevId"),
                          TraceLoggingBinary(k.mac, 6, "Mac"), TraceLoggingUInt32(k.idx, "KeyIndex"),
                          TraceLoggingHexUInt32(k.flags, "KeyFlags"), TraceLoggingUInt32(k.status, "Status"),
                          TraceLoggingBoolean(taken, "Matches"),
                          TraceLoggingUInt32(d->key_wait.foreign, "Foreign"));
        if (taken) {                             /* 0.7.0.64: vdev, peer, index and type of what was sent, once */
            d->key_done = k;
            ++d->key_new;
        }
        return TRUE;
    }
    if (id == WcnWmiEvPeerAssocConf) {
        uint32_t vdev = 0;
        uint8_t peer[6] = {0};
        BOOLEAN match;
        if (!WcnM5bAssocConf(body, bytes, &vdev, peer)) {
            ++d->m5b_malformed;
            return FALSE;
        }
        match = vdev == 0 && RtlEqualMemory(peer, d->peer_mac, 6);
        ++d->confs;
        TraceLoggingWrite(WcnTrace, "M5bAssocConf", TraceLoggingUInt32(vdev, "VdevId"),
                          TraceLoggingBinary(peer, 6, "Mac"), TraceLoggingBoolean(match, "Matches"));
        if (match) d->conf_seen = TRUE;
        return TRUE;
    }
    if (id == WcnWmiEvMgmtRx) {
        WcnMgmtRx rx;
        WcnM5bRx f;
        ULONG raw;
        if (!WcnM4dMgmtRx(body, bytes, &rx)) {
            ++d->m5b_malformed;
            return FALSE;
        }
        /* M7-1: ADDBA / DELBA of the AP, passive. 0.7.0.64 (H1): RX status first: a frame with an error is counted
           and logged, never served (to_us FALSE), as qwz_mgmt_rx_event drops it */
        if (d->ba && d->peer_mac && rx.buf_len >= 24 && RtlEqualMemory(rx.frame + 10, d->peer_mac, 6)) {
            BOOLEAN rx_bad = (rx.status & WcnMgmtRxErrors) != 0;
            if (M7BaFrame(d->ba, M7BaPathMgmt, rx.frame, rx.buf_len,
                          WcnBaToUs(rx.frame, rx.buf_len, mac, d->peer_mac, rx.status & WcnMgmtRxErrors) != 0,
                          rx.status, d->up_ms)) {
                if (rx_bad) {
                    ++d->rx_errors;
                    ++d->ba->rx_bad;
                }
                return TRUE;
            }
        }
        WcnM5bClassify(rx.frame, rx.buf_len, d->peer_mac, mac, &f);
        if (f.kind == WcnM5bNotOurs) return TRUE;
        raw = rx.buf_len > 512 ? 512 : rx.buf_len;
        if (d->after_up <= M5cEventTraceMax || f.kind == WcnM5bDeauth)
            TraceLoggingWrite(WcnTrace, "M5bMgmtRx", TraceLoggingInt32(f.kind, "Kind"),
                          TraceLoggingHexUInt16(rx.fc, "FrameControl"), TraceLoggingHexUInt32(rx.status, "RxStatus"),
                          TraceLoggingUInt16(f.algo, "Algo"), TraceLoggingUInt16(f.seq, "Seq"),
                          TraceLoggingUInt16(f.status, "Status"), TraceLoggingHexUInt16(f.capinfo, "CapInfo"),
                          TraceLoggingHexUInt16(f.aid, "Aid"), TraceLoggingUInt16(f.reason, "Reason"),
                          TraceLoggingUInt32(rx.snr, "Snr"), TraceLoggingUInt32(rx.buf_len, "BufLen"),
                          TraceLoggingBinary(rx.frame, raw, "Frame"));
        if (rx.status & WcnMgmtRxErrors) {       /* dropped as in qwz_mgmt_rx_event */
            ++d->rx_errors;
        } else if (f.kind == WcnM5bAuthResp && d->m5b_sent == WcnM5bStepAuth + 1 && !d->auth_seen) {
            d->auth = f;
            d->auth_seen = TRUE;
        } else if (f.kind == WcnM5bAssocResp && d->m5b_sent == WcnM5bStepAssocReq + 1 && !d->assoc_seen) {
            d->assoc = f;
            d->assoc_seen = TRUE;
            d->assoc_len = 0;
            if (rx.buf_len <= M5aFrameMax) {
                RtlCopyMemory(d->assoc_frame, rx.frame, rx.buf_len);
                d->assoc_len = rx.buf_len;
            }
        } else if (f.kind == WcnM5bDeauth) {
            d->deauth = f;
            ++d->deauths;
        } else if (f.kind == WcnM5bShort) {
            ++d->m5b_malformed;
        }
        return TRUE;
    }
    return FALSE;
}

/* Raw bytes of an M4b message or of any M4b receive, in 512-byte pieces. */
static void M4bTraceRaw(const char *name, unsigned index, const char *what, const uint8_t *p, unsigned bytes)
{
    unsigned offset = 0;
    if (!strcmp(name, "WmiTx")) bytes = (unsigned)WcnWmiLoggedBytes(p, bytes);   /* never a key */
    do {
        ULONG chunk = bytes - offset > 512 ? 512 : bytes - offset;
        TraceLoggingWrite(WcnTrace, "M4bRaw", TraceLoggingString(name, "Kind"),
                          TraceLoggingUInt32(index, "Index"), TraceLoggingString(what, "Command"),
                          TraceLoggingUInt32(bytes, "Bytes"), TraceLoggingUInt32(offset, "Offset"),
                          TraceLoggingBinary(p + offset, chunk, "Hex"));
        offset += 512;
    } while (offset < bytes);
}

static void M4bTxCompletion(const WcnM2 *s, unsigned pipe, const char *event)
{
    for (unsigned i = 0; i < WcnCeRingCount; ++i) {
        const WcnCeRing *r = &s->ce_layout.rings[i];
        uint32_t tail;
        if (r->kind != WcnCeTx || r->pipe != pipe) continue;
        tail = *(volatile uint32_t *)(s->ce_mapping.cpu + r->writeback);
        TraceLoggingWrite(WcnTrace, "M4TxCompletion", TraceLoggingString(event, "Stage"),
                          TraceLoggingUInt32(r->pipe, "Pipe"),
                          TraceLoggingUInt32(r->posted, "Posted"),
                          TraceLoggingUInt32(r->words, "Words"),
                          TraceLoggingHexUInt32(tail, "TailWriteback"),
                          TraceLoggingBoolean(tail / r->words == r->posted, "AllComplete"));
    }
}

/* Observation only (0.7.0.29): state at a WMI credit timeout. Registers are logged raw with their
   addresses; nothing is written and the M4b behaviour is unchanged. */
static void M4bTimeoutState(WcnCeMmio *io, const WcnM2 *s, unsigned wmi_pipe,
                            unsigned host_events, unsigned sys_err_events)
{
    WcnBootMmio *m = &io->adapter->bar.registers;
    uint32_t ee = UINT32_MAX;
    ULONG status = WcnMmioRead(m, 0x48);
    m->io.read(m, WcnBhi, WcnBhiExecEnv, &ee);
    TraceLoggingWrite(WcnTrace, "M4bTimeoutMhi", TraceLoggingHexUInt32(status, "MhiStatus"),
                      TraceLoggingBoolean(status != MAXULONG && (status & WcnMhiSysErr) != 0, "SysErr"),
                      TraceLoggingHexUInt32(ee, "ExecutionEnvironment"),
                      TraceLoggingUInt32(host_events, "HostEventsInM4b"),
                      TraceLoggingUInt32(sys_err_events, "SysErrEventsInM4b"));
    for (unsigned i = 0; i < WcnCeRingCount; ++i) {
        const WcnCeRing *r = &s->ce_layout.rings[i];
        uint32_t hp = UINT32_MAX, tp = UINT32_MAX, wb;
        BOOLEAN hp_ok, tp_ok;
        if (r->pipe != 1 && r->pipe != 2 && r->pipe != wmi_pipe) continue;
        wb = *(volatile uint32_t *)(s->ce_mapping.cpu + r->writeback);
        hp_ok = CeAccess(io, r->head, &hp, FALSE);
        tp_ok = CeAccess(io, r->head + 4, &tp, FALSE);
        TraceLoggingWrite(WcnTrace, "M4bTimeoutCe", TraceLoggingUInt32(r->pipe, "Pipe"),
                          TraceLoggingString(r->kind == WcnCeRx ? "rx" : r->kind == WcnCeStatus ?
                                             "status" : "tx", "Kind"),
                          TraceLoggingUInt32(r->slots, "Slots"), TraceLoggingUInt32(r->words, "Words"),
                          TraceLoggingUInt32(r->posted, "HostPosted"),
                          TraceLoggingUInt32(r->consumer, "HostConsumer"),
                          TraceLoggingUInt32(r->kind == WcnCeRx ?
                                             (r->posted + r->slots - r->consumer) % r->slots : 0,
                                             "RxBuffersFree"),
                          TraceLoggingHexUInt32(wb, "Writeback"),
                          TraceLoggingHexUInt32(r->head, "Reg0Address"),
                          TraceLoggingHexUInt32(hp, "Reg0"), TraceLoggingBoolean(hp_ok, "Reg0Read"),
                          TraceLoggingHexUInt32(r->head + 4, "Reg4Address"),
                          TraceLoggingHexUInt32(tp, "Reg4"), TraceLoggingBoolean(tp_ok, "Reg4Read"));
    }
    M4bTxCompletion(s, wmi_pipe, "M4bCreditTimeout");
    /* 0.7.0.30: did the card move any M4a ring pointer slot? Posted = value the host wrote. */
    for (unsigned i = 0; i < WcnM4aRingCount; ++i) {
        const WcnM4aRingSpec *r = &WcnM4aRings[i];
        const uint8_t *cpu = s->m3b_dma.m4a_cpu[i];
        size_t bytes = (size_t)r->entries * r->entry_words * 4;
        uint32_t head = cpu ? *(volatile const uint32_t *)(cpu + bytes) : UINT32_MAX;
        uint32_t tail = cpu ? *(volatile const uint32_t *)(cpu + bytes + 4) : UINT32_MAX;
        TraceLoggingWrite(WcnTrace, "M4bTimeoutM4aSlots", TraceLoggingString(r->name, "Ring"),
                          TraceLoggingHexUInt32(s->m3b_dma.m4a_head[i], "HeadSlotDma"),
                          TraceLoggingHexUInt32(head, "Head"),
                          TraceLoggingHexUInt32(i == 0 ? s->m3b_dma.refill_head_posted : 0, "HeadPosted"),
                          TraceLoggingHexUInt32(s->m3b_dma.m4a_tail[i], "TailSlotDma"),
                          TraceLoggingHexUInt32(tail, "Tail"),
                          TraceLoggingHexUInt32(0, "TailPosted"));
    }
}

static BOOLEAN M4aOverlaps(const WcnCommonBuffer *b, uint64_t start, uint64_t end)
{
    uint64_t base = (uint64_t)b->logical.QuadPart;
    return b->cpu && start < base + b->length && base < end;
}

/* 0.7.0.30: as qwz_dp_rxbufs_replenish before HTT SRING_SETUP: 4095 buffers of 2048 bytes below
   4 GB on rx_refill_buf, head slot = 4095 entries. Buffers are retained with the rings until
   power-off; SPT stays zero (no host RX processing). */
static BOOLEAN M4aPostRefill(WcnM2 *s)
{
    WcnM3bDma *dma = &s->m3b_dma;
    const ULONG block_bytes = WcnSptEntries * WcnRefillBufferBytes;
    uint8_t *ring = dma->m4a_cpu[0];
    uint64_t first = 0, last = 0;
    unsigned posted = 0;
    if (!ring) return FALSE;
    for (unsigned b = 0; b < ARRAYSIZE(dma->rxbuf); ++b) {
        uint8_t *cpu = NULL;
        uint64_t address = 0, start, end;
        BOOLEAN overlap = FALSE;
        NTSTATUS status = M2CommonBuffer(s->dma, &dma->rxbuf[b], block_bytes, PAGE_SIZE, &cpu, &address);
        if (NT_SUCCESS(status)) {
            dma->rxbuf_cpu[b] = cpu;
            dma->rxbuf_dma[b] = address;
            start = (uint64_t)dma->rxbuf[b].logical.QuadPart;
            end = start + dma->rxbuf[b].length;
            for (unsigned j = 0; j < DpRingCount; ++j) overlap |= M4aOverlaps(&dma->ring[j], start, end);
            for (unsigned j = 0; j < DpBanks; ++j) overlap |= M4aOverlaps(&dma->links[j], start, end);
            overlap |= M4aOverlaps(&dma->spt, start, end);
            for (unsigned j = 0; j < WcnM4aRingCount; ++j) overlap |= M4aOverlaps(&dma->m4a[j], start, end);
            for (unsigned j = 0; j < b; ++j) overlap |= M4aOverlaps(&dma->rxbuf[j], start, end);
            for (unsigned k = 0; k < WcnSptEntries && posted < WcnRefillBuffers && !overlap; ++k) {
                uint64_t buffer = address + (uint64_t)k * WcnRefillBufferBytes;
                if (!WcnRefillEntry(ring + (size_t)posted * WcnRefillEntryBytes, buffer, posted)) {
                    overlap = TRUE;
                    break;
                }
                if (!posted) first = buffer;
                last = buffer;
                ++posted;
            }
        }
        TraceLoggingWrite(WcnTrace, "M4aRefillBlock", TraceLoggingUInt32(b, "Block"),
                          TraceLoggingHexUInt64(NT_SUCCESS(status) ? address : 0, "Dma"),
                          TraceLoggingUInt32(block_bytes, "Bytes"),
                          TraceLoggingUInt32(posted, "PostedTotal"),
                          TraceLoggingBoolean(overlap, "OverlapOrBadEntry"),
                          TraceLoggingNTStatus(status, "Status"));
        if (!NT_SUCCESS(status) || overlap) return FALSE;
    }
    if (posted != WcnRefillBuffers) return FALSE;
    dma->refill_head_posted = WcnRefillHead(posted);
    KeMemoryBarrier();
    *(volatile uint32_t *)(ring + (size_t)WcnM4aRings[0].entries * WcnM4aRings[0].entry_words * 4) =
        dma->refill_head_posted;
    KeMemoryBarrier();
    TraceLoggingWrite(WcnTrace, "M4aRefill", TraceLoggingUInt32(posted, "Buffers"),
                      TraceLoggingUInt32(WcnRefillBufferBytes, "BufferBytes"),
                      TraceLoggingHexUInt64(first, "FirstDma"), TraceLoggingHexUInt64(last, "LastDma"),
                      TraceLoggingUInt32(dma->refill_head_posted, "HeadWords"),
                      TraceLoggingHexUInt32(dma->m4a_head[0], "HeadSlot"),
                      TraceLoggingBinary(ring, 16, "FirstEntries"),
                      TraceLoggingBinary(ring + (size_t)(posted - 1) * WcnRefillEntryBytes,
                                         WcnRefillEntryBytes, "LastEntry"));
    return TRUE;
}

/* Allocates the four RXDMA rings below 4 GB and posts refill buffers (M4aPostRefill). */
static BOOLEAN M4aPrepareRings(WcnM2 *s)
{
    WcnM3bDma *dma = &s->m3b_dma;
    for (unsigned i = 0; i < WcnM4aRingCount; ++i) {
        const WcnM4aRingSpec *r = &WcnM4aRings[i];
        ULONG bytes = (ULONG)r->entries * r->entry_words * 4;
        uint8_t *cpu;
        uint64_t address, start, end;
        BOOLEAN overlap = FALSE;
        NTSTATUS status = M2CommonBuffer(s->dma, &dma->m4a[i], bytes + 8, WcnCeAlignment, &cpu, &address);
        if (NT_SUCCESS(status)) {
            start = (uint64_t)dma->m4a[i].logical.QuadPart;
            end = start + dma->m4a[i].length;
            for (unsigned j = 0; j < DpRingCount; ++j) overlap |= M4aOverlaps(&dma->ring[j], start, end);
            for (unsigned j = 0; j < DpBanks; ++j) overlap |= M4aOverlaps(&dma->links[j], start, end);
            overlap |= M4aOverlaps(&dma->spt, start, end);
            for (unsigned j = 0; j < i; ++j) overlap |= M4aOverlaps(&dma->m4a[j], start, end);
            dma->m4a_ring[i] = (uint32_t)address;
            dma->m4a_head[i] = (uint32_t)(address + bytes);
            dma->m4a_tail[i] = (uint32_t)(address + bytes + 4);
            dma->m4a_cpu[i] = cpu;
        }
        TraceLoggingWrite(WcnTrace, "M4aRing", TraceLoggingString(r->name, "Ring"),
                          TraceLoggingHexUInt32(r->hal_id, "QwzRingId"),
                          TraceLoggingUInt32(r->entries, "Entries"),
                          TraceLoggingUInt32(r->entry_words, "EntryWords"),
                          TraceLoggingHexUInt32(dma->m4a_ring[i], "Dma"),
                          TraceLoggingHexUInt32(dma->m4a_head[i], "HeadSlot"),
                          TraceLoggingHexUInt32(dma->m4a_tail[i], "TailSlot"),
                          TraceLoggingBoolean(overlap, "Overlap"),
                          TraceLoggingNTStatus(status, "Status"));
        if (!NT_SUCCESS(status) || overlap) return FALSE;
    }
    return M4aPostRefill(s);
}

/* M5a2: one block below 4 GB for the 17 REO queue descriptors (qwz allocates one per tid with
   HAL_LINK_DESC_ALIGN; here each tid starts on a 512-byte multiple of a 128-byte aligned block). */
static BOOLEAN M5a2PrepareReo(WcnM2 *s)
{
    WcnM3bDma *dma = &s->m3b_dma;
    uint8_t *cpu = NULL;
    uint64_t address = 0, start = 0, end = 0;
    BOOLEAN overlap = FALSE;
    NTSTATUS status = M2CommonBuffer(s->dma, &dma->reo, WcnReoBlockBytes, WcnReoDescAlign, &cpu, &address);
    if (NT_SUCCESS(status)) {
        start = (uint64_t)dma->reo.logical.QuadPart;
        end = start + dma->reo.length;
        for (unsigned j = 0; j < DpRingCount; ++j) overlap |= M4aOverlaps(&dma->ring[j], start, end);
        for (unsigned j = 0; j < DpBanks; ++j) overlap |= M4aOverlaps(&dma->links[j], start, end);
        overlap |= M4aOverlaps(&dma->spt, start, end);
        for (unsigned j = 0; j < WcnM4aRingCount; ++j) overlap |= M4aOverlaps(&dma->m4a[j], start, end);
        for (unsigned j = 0; j < ARRAYSIZE(dma->rxbuf); ++j) overlap |= M4aOverlaps(&dma->rxbuf[j], start, end);
        if (address + WcnReoBlockBytes > 0x100000000ull || (address & (WcnReoDescAlign - 1))) overlap = TRUE;
    }
    TraceLoggingWrite(WcnTrace, "M5a2ReoBlock", TraceLoggingHexUInt64(address, "Dma"),
                      TraceLoggingUInt32(WcnReoBlockBytes, "Bytes"),
                      TraceLoggingUInt32(WcnReoQosBytes, "QosTidBytes"),
                      TraceLoggingUInt32(WcnReoQueueBytes, "NonQosTidBytes"),
                      TraceLoggingBoolean(overlap, "OverlapOrBadAddress"), TraceLoggingNTStatus(status, "Status"));
    if (!NT_SUCCESS(status) || overlap) return FALSE;
    dma->reo_cpu = cpu;
    dma->reo_dma = (uint32_t)address;
    return TRUE;
}

/* M5b: one block below 4 GB for the two transmitted management frames. */
static BOOLEAN M5bPrepareTx(WcnM2 *s)
{
    WcnM3bDma *dma = &s->m3b_dma;
    const ULONG want = 2 * WcnM5bFrameMax;
    uint8_t *cpu = NULL;
    uint64_t address = 0, start, end;
    BOOLEAN overlap = FALSE;
    NTSTATUS status = M2CommonBuffer(s->dma, &dma->mgmt, want, WcnM5bFrameMax, &cpu, &address);
    if (NT_SUCCESS(status)) {
        start = (uint64_t)dma->mgmt.logical.QuadPart;
        end = start + dma->mgmt.length;
        for (unsigned j = 0; j < DpRingCount; ++j) overlap |= M4aOverlaps(&dma->ring[j], start, end);
        for (unsigned j = 0; j < DpBanks; ++j) overlap |= M4aOverlaps(&dma->links[j], start, end);
        overlap |= M4aOverlaps(&dma->spt, start, end);
        for (unsigned j = 0; j < WcnM4aRingCount; ++j) overlap |= M4aOverlaps(&dma->m4a[j], start, end);
        for (unsigned j = 0; j < ARRAYSIZE(dma->rxbuf); ++j) overlap |= M4aOverlaps(&dma->rxbuf[j], start, end);
        overlap |= M4aOverlaps(&dma->reo, start, end);
        if (address + want > 0x100000000ull || (address & 3)) overlap = TRUE;
    }
    TraceLoggingWrite(WcnTrace, "M5bTxBlock", TraceLoggingHexUInt64(address, "Dma"),
                      TraceLoggingUInt32(want, "Bytes"), TraceLoggingBoolean(overlap, "OverlapOrBadAddress"),
                      TraceLoggingNTStatus(status, "Status"));
    if (!NT_SUCCESS(status) || overlap) return FALSE;
    dma->mgmt_cpu = cpu;
    dma->mgmt_dma = (uint32_t)address;
    return TRUE;
}

/* Body of an M5b step in s->body; 0 = error. The frames are written before they are published. */
static unsigned M5bBody(WcnM2 *s, unsigned step, const uint8_t *mac, uint32_t rx_chains)
{
    const uint8_t *bssid = s->m5a_bss.bssid;
    const size_t cap = sizeof(s->body);
    unsigned slot = step == WcnM5bStepAssocReq ? 1 : 0;
    uint8_t *frame = s->m3b_dma.mgmt_cpu + slot * WcnM5bFrameMax;
    size_t n;
    switch (step) {
    case WcnM5bStepAuth:
    case WcnM5bStepAssocReq:
        n = step == WcnM5bStepAuth ? WcnM5bAuthFrame(bssid, mac, frame, WcnM5bFrameMax) :
            WcnM5bAssocFrame(&s->m5a_bss, &s->m5a_dec, mac, rx_chains, frame, WcnM5bFrameMax);
        if (!n) return 0;
        KeMemoryBarrier();
        return (unsigned)WcnM5bMgmtSendBody(0, slot, (uint64_t)s->m3b_dma.mgmt_dma + slot * WcnM5bFrameMax,
                                            frame, n, s->body, cap);
    case WcnM5bStepHemu:
        return (unsigned)WcnM5aSetParamBody(0, WcnVdevParamHemuMode, 0, s->body, cap);
    case WcnM5bStepPeerAssoc:
        return (unsigned)WcnM5bPeerAssocBody(0, bssid, &s->m5b_peer, 1, rx_chains, s->body, cap);
    case WcnM5bStepPeerAssocRun:
        return (unsigned)WcnM5bPeerAssocBody(0, bssid, &s->m5b_peer, 0, rx_chains, s->body, cap);
    case WcnM5bStepSmps:
        return (unsigned)WcnM5a2PeerSetParamBody(0, bssid, WcnPeerParamMimoPs,
                                                 WcnM5bSmpsValue(s->m5b_peer.htcaps), s->body, cap);
    case WcnM5bStepVdevUp:
        return (unsigned)WcnM5bVdevUpBody(0, s->m5b_peer.aid, bssid, s->body, cap);
    case WcnM5bStepAuthorize:
        return (unsigned)WcnM5a2PeerSetParamBody(0, bssid, WcnPeerParamAuthorize, 1, s->body, cap);
    default:
        return 0;
    }
}

/* M6 step 3: the command of WcnM6.key; s->body is secret until it is wiped after the send. */
static unsigned M6KeyBody(WcnM2 *s, int key, const char **command)
{
    const uint8_t *bssid = s->m5a_bss.bssid;
    switch (key) {
    case WcnM6KeyPtk:
        *command = "WMI VDEV_INSTALL_KEY PTK";
        return (unsigned)WcnInstallKeyBody(0, bssid, 0, WcnWmiKeyPairwise, NULL, s->wpa.ptk + WcnTk,
                                           s->body, sizeof(s->body));
    case WcnM6KeyGtk:
        *command = "WMI VDEV_INSTALL_KEY GTK";
        return (unsigned)WcnInstallKeyBody(0, bssid, s->wpa.gtk_index, WcnWmiKeyGroup, s->wpa.gtk_rsc, s->wpa.gtk,
                                           s->body, sizeof(s->body));
    default:
        *command = WcnM5bStepName(WcnM5bStepAuthorize);
        return M5bBody(s, WcnM5bStepAuthorize, NULL, 0);
    }
}

static size_t M4aBody(const WcnM2 *s, unsigned index, uint8_t *out, const char **command)
{
    const WcnM3bDma *dma = &s->m3b_dma;
    if (index < WcnM4aRingCount) {
        *command = "HTT SRING_SETUP";
        return WcnHttSringSetupBody(out, &WcnM4aRings[index], dma->m4a_ring[index],
                                    dma->m4a_head[index], dma->m4a_tail[index]);
    }
    *command = "HTT RX_RING_SELECTION_CFG";
    return WcnHttRxSelectionBody(out, index - WcnM4aRingCount);
}

static void M3bTraceFrame(unsigned *count, const char *direction, unsigned pipe,
                          const uint8_t *frame, unsigned bytes)
{
    if (*count >= 16) return;
    ++*count;
    if (bytes > 8) bytes = 8 + (unsigned)WcnWmiLoggedBytes(frame + 8, bytes - 8);   /* never a key */
    for (unsigned offset = 0; offset < bytes; offset += 512) {
        ULONG chunk = bytes - offset;
        if (chunk > 512) chunk = 512;
        TraceLoggingWrite(WcnTrace, "HtcWmiFrame", TraceLoggingUInt32(*count, "Packet"),
                          TraceLoggingString(direction, "Direction"), TraceLoggingUInt32(pipe, "Pipe"),
                          TraceLoggingUInt32(bytes, "Bytes"), TraceLoggingUInt32(offset, "Offset"),
                          TraceLoggingBinary(frame + offset, chunk, "Hex"));
    }
}

static void M3bTraceMemoryRequests(const uint8_t *body, unsigned bytes, unsigned count)
{
    unsigned offset = 4;
    TraceLoggingWrite(WcnTrace, "M3bMemoryRequestsStop", TraceLoggingUInt32(count, "Count"));
    while (offset + 4 <= bytes) {
        unsigned length = body[offset] | ((unsigned)body[offset + 1] << 8);
        unsigned tag = body[offset + 2] | ((unsigned)body[offset + 3] << 8);
        if (length > bytes - offset - 4) break;
        if (tag == WcnWmiTagArrayStruct || tag == WcnWmiTagHostMemReq) {
            unsigned total = length + 4;
            for (unsigned chunk = 0; chunk < total; chunk += 512) {
                unsigned size = total - chunk;
                if (size > 512) size = 512;
                TraceLoggingWrite(WcnTrace, "WmiMemoryRequestRaw",
                                  TraceLoggingUInt32(count, "Count"),
                                  TraceLoggingUInt32(tag, "Tag"),
                                  TraceLoggingUInt32(offset, "TlvOffset"),
                                  TraceLoggingUInt32(chunk, "ChunkOffset"),
                                  TraceLoggingBinary(body + offset + chunk, size, "Hex"));
            }
        }
        offset += length + 4;
    }
}

/* 0.7.0.64 (H1): the key of the last INSTALL_KEY leaves its CE buffer once the card has read the descriptor (the
   read index of its ring is past the slot), not on the answer of the firmware. force: now, whatever the card did. */
static void M6KeyFrameWipe(WcnM2 *s, BOOLEAN force)
{
    const WcnCeRing *r;
    uint32_t tail;
    int consumed;
    if (!s->key_frame) return;
    r = &s->ce_layout.rings[s->key_ring];
    tail = *(volatile uint32_t *)(s->ce_mapping.cpu + r->writeback);
    KeMemoryBarrier();
    consumed = WcnCeTxConsumed(r, tail, s->key_slot);
    if (!consumed || !s->key_sent_us) {
        if (!force) return;
        ++s->key_wipes_forced;
    }
    RtlSecureZeroMemory(s->key_frame, WcnCcmpKeyBytes);
    s->key_frame = NULL;
    if (consumed && s->key_sent_us) {
        uint64_t us = QpcMicroseconds() - s->key_sent_us;
        if (us > s->key_wipe_max_us) s->key_wipe_max_us = us;
        ++s->key_wipes;
        TraceLoggingWrite(WcnTrace, "M6KeyWipe", TraceLoggingUInt32(s->key_wipes, "Count"),
                          TraceLoggingUInt64(us, "SendToWipeUs"));
    }
    s->key_sent_us = 0;
}

static WcnResult M3bSend(WcnCeMmio *io, WcnM2 *s, WcnHtc *htc, unsigned ep,
                        unsigned bytes, unsigned *traced, BOOLEAN init)
{
    uint8_t *arena = s->ce_mapping.cpu;
    for (unsigned i = 0; i < WcnCeRingCount; ++i) {
        WcnCeRing *r = &s->ce_layout.rings[i];
        size_t offset;
        uint32_t tail;
        WcnResult result;
        uint8_t *frame;
        BOOLEAN key_send;
        uint16_t before = htc->endpoints[ep].credits;
        if (r->kind != WcnCeTx || r->pipe != htc->endpoints[ep].tx_pipe) continue;
        if (!bytes || bytes + WcnHtcHeader > r->buffer_bytes) return WcnInvalid;
        if (s->key_frame && s->key_ring == i) M6KeyFrameWipe(s, FALSE);   /* before its slot can come round again */
        tail = *(volatile uint32_t *)(arena + r->writeback);
        KeMemoryBarrier();
        result = WcnCeTxSlot(r, tail, &offset);
        if (result != WcnOk) return result;
        frame = arena + offset;
        result = WcnHtcHeaderWrite(htc, ep, bytes, frame);
        if (ep && ep == htc->wmi && (result == WcnOk || result == WcnMissing))
            WcnLoadCredit(&s->load, htc->endpoints[ep].credits, result == WcnMissing, BootMilliseconds());
        if (result != WcnOk) return result;
        RtlCopyMemory(frame + WcnHtcHeader, s->body, bytes);
        key_send = WcnWmiLoggedBytes(s->body, bytes) < bytes;
        if (key_send) {
            M6KeyFrameWipe(s, TRUE);         /* one key frame at a time: no pointer is lost */
            s->key_frame = frame + WcnHtcHeader + WcnInstallKeyBodyBytes - WcnCcmpKeyBytes;
            s->key_ring = i;
            s->key_slot = r->posted;         /* WcnCeTxDescriptor below takes this slot */
        }
        bytes += WcnHtcHeader;
        if (WcnCeTxDescriptor(r, arena, s->ce_mapping.device_address + offset, bytes) != WcnOk)
            return WcnInvalid;

        M3bTraceFrame(traced, "TX", r->pipe, frame, bytes);
        if (init) s->m3b_dma.memory_published = TRUE;
        KeMemoryBarrier();
        if (key_send) s->key_sent_us = QpcMicroseconds();
        if (!CeWrite(io, WcnCeShadowBase + i * 4, r->posted * r->words)) {
            if (key_send) s->key_sent_us = 0;
            return WcnInvalid;
        }
        TraceLoggingWrite(WcnTrace, "HtcCreditBalance", TraceLoggingUInt32(ep, "Endpoint"),
                          TraceLoggingUInt16(before, "Previous"),
                          TraceLoggingUInt16(htc->endpoints[ep].credits, "Balance"));
        return WcnOk;
    }
    return WcnInvalid;
}

/* 0.7.0.64 (H1): the one whitelist of every raw receive in ETW (WMI: WmiRx, SERVICE_AVAILABLE, unknown events; HTT:
   T2H, PEER_UNMAP): at most cap bytes; once an INSTALL_KEY was sent only what WcnKeyedLoggedBytes allows (WMI) or
   WcnKeyedRawBytes (HTT). */
static ULONG M3bRawBytes(const WcnM4dState *scan, BOOLEAN wmi, const uint8_t *body, size_t bytes, size_t cap)
{
    return (ULONG)WcnRawLoggedBytes(scan->keyed, wmi, body, bytes, cap);
}

static WcnResult M3bReceive(WcnHtc *htc, WcnWmi *wmi, unsigned pipe,
                           const uint8_t *p, unsigned bytes, WcnM3bStage *stage, WcnM4dState *scan)
{
    WcnHtcPacket packet;
    uint32_t id = 0;
    WcnResult result;
    BOOLEAN trace = *stage != M5aWait || ++scan->after_up <= M5cEventTraceMax;
    if (!trace && scan->m7_active && scan->m7_raw) {   /* M7-3: the receives of the disconnect, raw */
        --scan->m7_raw;
        trace = TRUE;
    }
    if (*stage == HtcWaitReady) {
        WcnHtcReady ready;
        result = WcnDecodeHtcReady(p, bytes, &ready);
        if (result != WcnOk) return result;
        WcnHtcStart(htc, ready);
        TraceLoggingWrite(WcnTrace, "HtcReady", TraceLoggingUInt32(pipe, "Pipe"),
                          TraceLoggingUInt16(ready.credits, "Credits"),
                          TraceLoggingUInt16(ready.credit_size, "CreditSize"),
                          TraceLoggingUInt8(ready.endpoints, "Endpoints"));
        *stage = HtcSendHtt;
        return WcnOk;
    }
    result = WcnHtcReceive(htc, pipe, p, bytes, &packet);
    if (result != WcnOk) return result;
    for (unsigned ep = 0; ep < WcnHtcEndpoints; ++ep) {
        if (packet.credits[ep] && trace)
            TraceLoggingWrite(WcnTrace, "HtcCreditReport", TraceLoggingUInt32(ep, "Endpoint"),
                              TraceLoggingUInt16(packet.credits[ep], "Returned"),
                              TraceLoggingUInt16(htc->endpoints[ep].credits, "Balance"));
    }
    if (!packet.bytes) return WcnOk;
    if (packet.endpoint == 0) {
        unsigned service, ep;
        if (*stage != HtcWaitHtt && *stage != HtcWaitWmi) return WcnMissing;
        service = *stage == HtcWaitHtt ? WcnHtcHtt : WcnHtcWmi;
        if (WcnHtcConnect(htc, service, &packet) != WcnOk) return WcnInvalid;
        ep = service == WcnHtcWmi ? htc->wmi : htc->htt;
        TraceLoggingWrite(WcnTrace, "HtcConnected", TraceLoggingHexUInt32(service, "Service"),
                          TraceLoggingUInt32(ep, "Endpoint"),
                          TraceLoggingUInt16(htc->endpoints[ep].limit, "MaxMessage"),
                          TraceLoggingUInt16(htc->endpoints[ep].credits, "Credits"));
        *stage = service == WcnHtcHtt ? HtcSendWmi : HtcSetup;
        return WcnOk;
    }
    if (packet.endpoint == htc->htt && *stage >= M4aPrepare) {
        /* M4a: any T2H is logged raw and not decoded (SRING_SETUP has no response). */
        ULONG raw = M3bRawBytes(scan, FALSE, packet.body, packet.bytes, 512);
        WcnPeerMap map;
        int decoded;
        if (trace)
            TraceLoggingWrite(WcnTrace, "HttT2hRaw", TraceLoggingUInt32(*stage, "Stage"),
                          TraceLoggingUInt32((ULONG)packet.bytes, "Bytes"),
                          TraceLoggingBinary(packet.body, raw, "Hex"));
        decoded = WcnM5a2PeerMap(packet.body, packet.bytes, &map);
        if (decoded < 0) {
            ++scan->map_short;   /* raw bytes above; the wait runs on to its 3 s limit */
        } else if (decoded > 0) {
            /* qwz_peer_map_event: only the created peer (same MAC, same vdev) is taken */
            BOOLEAN match = scan->peer_mac && map.vdev_id == 0 && RtlEqualMemory(map.mac, scan->peer_mac, 6);
            TraceLoggingWrite(WcnTrace, "M5a2PeerMap", TraceLoggingUInt32(map.type, "Type"),
                              TraceLoggingUInt32(map.vdev_id, "VdevId"), TraceLoggingUInt32(map.peer_id, "PeerId"),
                              TraceLoggingBinary(map.mac, 6, "Mac"),
                              TraceLoggingUInt32(map.hw_peer_id, "HwPeerId"),
                              TraceLoggingHexUInt32(map.ast_hash, "AstHash"),
                              TraceLoggingBoolean(match, "Matches"), TraceLoggingUInt32(*stage, "Stage"));
            if (match && !scan->map_seen) {
                scan->map_seen = TRUE;
                scan->map = map;
            } else {
                ++scan->maps_ignored;
            }
        } else if (packet.bytes >= 4 && ((packet.body[0] == WcnHttT2hPeerUnmap) ||
                                         (packet.body[0] == WcnHttT2hPeerUnmap2))) {
            ++scan->unmaps;      /* qwz_peer_unmap_event; raw bytes above */
            if (scan->m7_active) {
                /* M7-3: qwz/ath12k take only the peer id of an unmap */
                WcnPeerUnmap u;
                int got = WcnM7PeerUnmap(packet.body, packet.bytes, &u);
                BOOLEAN match = got > 0 && scan->map_seen && u.peer_id == scan->map.peer_id;
                TraceLoggingWrite(WcnTrace, "M7PeerUnmap", TraceLoggingInt32(got, "Decoded"),
                                  TraceLoggingUInt32(u.type, "Type"), TraceLoggingUInt32(u.vdev_id, "VdevId"),
                                  TraceLoggingUInt32(u.peer_id, "PeerId"), TraceLoggingBinary(u.mac, 6, "Mac"),
                                  TraceLoggingUInt32(scan->map.peer_id, "MapPeerId"),
                                  TraceLoggingBoolean(match, "Matches"),
                                  TraceLoggingBinary(packet.body, M3bRawBytes(scan, FALSE, packet.body, packet.bytes, 16),
                                                     "Raw"));
                if (match && !scan->m7_unmap_seen) {
                    scan->m7_unmap_seen = TRUE;
                    scan->m7_unmap = u;
                } else {
                    ++scan->m7_unmaps_other;
                }
            }
        }
        return WcnOk;
    }
    if (packet.endpoint == htc->htt) {
        uint8_t major = 0, minor = 0;
        if (*stage != HttWaitVersion) return WcnMissing;
        result = WcnHttVersion(packet.body, packet.bytes, &major, &minor);
        if (result != WcnMissing)
            TraceLoggingWrite(WcnTrace, "HttVersion", TraceLoggingUInt8(major, "Major"),
                              TraceLoggingUInt8(minor, "Minor"));
        if (result != WcnOk) return result;
        *stage = M4aPrepare;
        return WcnOk;
    }
    if (packet.endpoint != htc->wmi) return WcnInvalid;
    if (*stage >= M4bSend && trace)
        M4bTraceRaw("WmiRx", 0, "WMI RX", packet.body,
                    (unsigned)M3bRawBytes(scan, TRUE, packet.body, packet.bytes, packet.bytes));
    result = WcnWmiEvent(wmi, packet.body, packet.bytes, &id);
    if (trace)
        TraceLoggingWrite(WcnTrace, "WmiEvent", TraceLoggingHexUInt32(id, "Id"),
                          TraceLoggingUInt32((ULONG)packet.bytes, "Bytes"),
                          TraceLoggingUInt32(result, "Decode"), TraceLoggingUInt32(*stage, "Stage"));
    if (id == WcnWmiAvailable && result == WcnInvalid) {
        /* As in qwz: a malformed SERVICE_AVAILABLE is logged and skipped, not fatal. */
        ULONG raw = M3bRawBytes(scan, TRUE, packet.body, packet.bytes, 512);
        TraceLoggingWrite(WcnTrace, "WmiServiceAvailableRaw",
                          TraceLoggingUInt32((ULONG)packet.bytes, "Bytes"),
                          TraceLoggingBinary(packet.body, raw, "Hex"));
        return WcnOk;
    }
    if (result == WcnMissing && id == WcnWmiEvVdevStartResp && *stage == M5aWaitResp) {
        /* qwz_vdev_start_resp_event (qwz.c:10600): a non-zero status is only reported, setup is done. */
        int decoded = WcnM5aVdevStartResp(packet.body, packet.bytes, &scan->resp);
        if (decoded == 0) {
            ++scan->resp_malformed;   /* raw bytes are in WmiRx; keep waiting until the 1 s limit */
            return WcnOk;
        }
        if (decoded < 0) {
            /* reviewer 0.7.0.35: TLV shorter than 36 bytes is an error; raw bytes are in WmiRx */
            scan->resp_short = TRUE;
            TraceLoggingWrite(WcnTrace, "M5aVdevStartRespShort",
                              TraceLoggingUInt32((ULONG)scan->resp.tlv_bytes, "TlvBytes"));
            return WcnOk;
        }
        scan->resp_seen = TRUE;
        if (scan->resp.tlv_bytes > WcnVdevStartRespBytes)
            TraceLoggingWrite(WcnTrace, "M5aVdevStartRespTail",
                              TraceLoggingUInt32((ULONG)scan->resp.tlv_bytes, "TlvBytes"),
                              TraceLoggingUInt32((ULONG)scan->resp.tail_offset, "BodyOffset"),
                              TraceLoggingBinary(packet.body + scan->resp.tail_offset,
                                                 (ULONG)(scan->resp.tlv_bytes - WcnVdevStartRespBytes), "Hex"));
        TraceLoggingWrite(WcnTrace, "M5aVdevStartResp", TraceLoggingUInt32(scan->resp.vdev_id, "VdevId"),
                          TraceLoggingUInt32(scan->resp.requestor_id, "RequestorId"),
                          TraceLoggingUInt32(scan->resp.resp_type, "RespType"),
                          TraceLoggingUInt32(scan->resp.status, "Status"),
                          TraceLoggingHexUInt32(scan->resp.chain_mask, "ChainMask"),
                          TraceLoggingUInt32(scan->resp.smps_mode, "SmpsMode"),
                          TraceLoggingUInt32(scan->resp.mac_id, "MacId"),
                          TraceLoggingUInt32(scan->resp.cfgd_tx_streams, "CfgdTxStreams"),
                          TraceLoggingUInt32(scan->resp.cfgd_rx_streams, "CfgdRxStreams"),
                          TraceLoggingUInt32((ULONG)scan->resp.tlv_bytes, "TlvBytes"));
        return WcnOk;
    }
    if (result == WcnMissing && scan->m7_active && M7Handle(scan, id, packet.body, packet.bytes))
        return WcnOk;
    if (result == WcnMissing && scan->m5b_active && M5bHandle(scan, id, packet.body, packet.bytes, wmi->mac))
        return WcnOk;
    if (result == WcnMissing && *stage == M4dWait && (id == WcnWmiEvScan || id == WcnWmiEvMgmtRx)) {
        M4dHandle(scan, id, packet.body, packet.bytes);
        return WcnOk;
    }
    if (result == WcnMissing) {
        /* Unhandled WMI event (e.g. 0xB00B, 0x1D021): first 64 bytes raw, not decoded. */
        ULONG raw = M3bRawBytes(scan, TRUE, packet.body, packet.bytes, 64);
        if (trace)
            TraceLoggingWrite(WcnTrace, "WmiUnknownRaw", TraceLoggingHexUInt32(id, "Id"),
                              TraceLoggingUInt32((ULONG)packet.bytes, "Bytes"),
                              TraceLoggingBinary(packet.body, raw, "Hex"));
        return result;
    }
    if (result != WcnOk) return result;
    if (id == WcnWmiServiceReady && wmi->count) {
        M3bTraceMemoryRequests(packet.body, (unsigned)packet.bytes, wmi->count);
        return WcnInvalid;
    }
    if (id == WcnWmiReady) {
        if (*stage != WmiWaitReady) return WcnInvalid;
        TraceLoggingWrite(WcnTrace, "WmiReady", TraceLoggingUInt32(wmi->status, "Status"),
                          TraceLoggingBinary(wmi->mac, sizeof(wmi->mac), "Mac"));
        *stage = WmiSendDbs;
    }
    if (id == WcnWmiHwModeResponse && *stage == WmiWaitDbs) *stage = HttSendVersion;
    return WcnOk;
}

/* One pass over the CE status rings, every receive through M3bReceive (the loop of M3bRun, also used by the M7-3
   disconnect). 0 nothing received, 1 something received, 2 the stage became M3bDone, -1 I/O or receive failure. */
static int M3bPollCe(WcnCeMmio *io, WcnM2 *s, WcnHtc *htc, WcnWmi *wmi, WcnM3bStage *stage, WcnM4dState *scan,
                     unsigned *traced)
{
    int received = 0;
    for (unsigned i = 1; i < WcnCeRingCount; ++i) {
        WcnCeRing *status = &s->ce_layout.rings[i], *rx = status - 1;
        const uint8_t *p;
        uint32_t producer;
        unsigned bytes = 0;
        WcnResult polled;
        if (status->kind != WcnCeStatus) continue;
        producer = *(volatile uint32_t *)(s->ce_mapping.cpu + status->writeback);
        KeMemoryBarrier();
        if (rx->pipe == 2 && *stage >= M4bSend && producer < status->slots * status->words &&
            producer % status->words == 0) {
            /* passive counter: CE2 status entries written back but not yet consumed */
            unsigned backlog = (producer / status->words + status->slots - status->consumer) % status->slots;
            if (backlog > scan->ce2_max) {
                scan->ce2_max = backlog;
                scan->ce2_stage = *stage;
            }
        }
        polled = WcnCePollRx(rx, status, s->ce_mapping.cpu, producer, &bytes, &p);
        if (polled == WcnMissing) continue;
        if (polled != WcnOk) {
            TraceLoggingWrite(WcnTrace, "CeBadCompletion", TraceLoggingUInt32(rx->pipe, "Pipe"),
                              TraceLoggingHexUInt32(producer, "Producer"),
                              TraceLoggingUInt32(status->consumer, "Consumer"));
            return -1;
        }
        received = 1;
        if (!scan->keyed) M3bTraceFrame(traced, "RX", rx->pipe, p, bytes);
        polled = M3bReceive(htc, wmi, rx->pipe, p, bytes, stage, scan);
        if (polled != WcnOk && polled != WcnMissing) return -1;
        if (*stage == M3bDone) return 2;
        WcnCeRecycle(rx, status);
        KeMemoryBarrier();
        if (!CeWrite(io, WcnCeShadowBase + i * 4, status->consumer * status->words) ||
            !CeWrite(io, WcnCeShadowBase + (i - 1) * 4, rx->posted * rx->words))
            return -1;
    }
    return received;
}

/* Inputs of set_antenna (M4b) and add_interface (M4c) from SERVICE_READY/EXT/AVAILABLE and READY,
   as qwz derives pdev->cap. Everything is logged; M4b does not start if the capabilities are not usable. */
static BOOLEAN M4PrepareInputs(const WcnWmi *wmi, WcnM4bInput *m4b, WcnM4cInput *m4c,
                               uint8_t plan[WcnM4cSteps], unsigned *steps)
{
    const WcnWmiCaps *c = &wmi->caps;
    BOOLEAN mbss = WcnWmiHasService(wmi, WcnWmiServiceMbssInVdevStart) != 0;
    RtlZeroMemory(m4c, sizeof(*m4c));
    RtlCopyMemory(m4c->mac, wmi->mac, sizeof(m4c->mac));
    m4c->supported_bands = c->supported_bands;
    m4c->tx_chain_mask = c->tx_chain_mask;
    m4c->rx_chain_mask = c->rx_chain_mask;
    m4c->hw_min_tx_power = wmi->hw_min_tx_power;
    m4c->hw_max_tx_power = wmi->hw_max_tx_power;
    m4c->mbss_in_vdev_start = mbss;
    m4b->tx_chain_mask = c->state == WcnCapsOk ? c->tx_chain_mask : 0;
    m4b->rx_chain_mask = c->state == WcnCapsOk ? c->rx_chain_mask : 0;
    *steps = c->state == WcnCapsOk ? WcnM4cPlan(m4c, plan) : 0;
    TraceLoggingWrite(WcnTrace, "M4Caps", TraceLoggingUInt32(c->state, "CapsState"),
                      TraceLoggingUInt32(c->num_hw_modes, "NumHwModes"), TraceLoggingUInt32(c->hw_modes, "HwModes"),
                      TraceLoggingUInt32(c->pref_mode, "PrefHwMode"), TraceLoggingHexUInt32(c->pref_phy_map, "PrefPhyMap"),
                      TraceLoggingUInt32(c->tot_phy, "TotPhy"), TraceLoggingUInt32(c->mac_phys, "MacPhyCaps"),
                      TraceLoggingUInt32(c->num_phy, "NumPhy"), TraceLoggingUInt32(c->radios, "Radios"),
                      TraceLoggingHexUInt32(c->supported_bands, "SupportedBands"),
                      TraceLoggingHexUInt32(c->tx_chain_mask, "TxChainMask"),
                      TraceLoggingHexUInt32(c->rx_chain_mask, "RxChainMask"),
                      TraceLoggingUInt32(WcnChainCount(c->tx_chain_mask), "TxChains"),
                      TraceLoggingUInt32(WcnChainCount(c->rx_chain_mask), "RxChains"),
                      TraceLoggingUInt32(wmi->hw_min_tx_power, "HwMinTxPower"),
                      TraceLoggingUInt32(wmi->hw_max_tx_power, "HwMaxTxPower"),
                      TraceLoggingUInt32(WcnM4cTxPowerValue(m4c), "TxPowerHalfDbm"),
                      TraceLoggingUInt32(WcnM4cNss(m4c), "Nss"),
                      TraceLoggingBoolean(mbss, "MbssParamInVdevStart"),
                      TraceLoggingBinary(wmi->mac, sizeof(wmi->mac), "Mac"),
                      TraceLoggingUInt32(*steps, "M4cSteps"));
    for (unsigned i = 0; i < c->mac_phys; ++i)
        TraceLoggingWrite(WcnTrace, "M4MacPhyCap", TraceLoggingUInt32(i, "Index"),
                          TraceLoggingHexUInt32(c->phy[i].bands, "Bands"),
                          TraceLoggingHexUInt32(c->phy[i].tx_2g, "Tx2g"), TraceLoggingHexUInt32(c->phy[i].rx_2g, "Rx2g"),
                          TraceLoggingHexUInt32(c->phy[i].tx_5g, "Tx5g"), TraceLoggingHexUInt32(c->phy[i].rx_5g, "Rx5g"));
    /* Doubtful capabilities or power range: stop before M4b (CLAUDE.md 5). */
    return c->state == WcnCapsOk && *steps && WcnM4cTxPowerValue(m4c) != 0;
}

/* M5a1 end of stage: outcome, BSS choice, VDEV_START_RESP and the passive counters. */
static void M5aStopTrace(const char *outcome, const WcnM4dState *d, const WcnHtc *htc, unsigned sent,
                         unsigned host_events, unsigned sys_err, unsigned m5a2_sent, uint32_t reo_dma)
{
    if (d->m5b_active)
        TraceLoggingWrite(WcnTrace, "M5bStop", TraceLoggingString(outcome, "Outcome"),
                          TraceLoggingUInt32(d->m5b_sent, "M5bSent"), TraceLoggingUInt32(WcnM5bSteps, "M5bPlanned"),
                          TraceLoggingBoolean(d->auth_seen, "AuthSeen"), TraceLoggingUInt16(d->auth.status, "AuthStatus"),
                          TraceLoggingBoolean(d->compl_seen[0], "AuthTxCompl"),
                          TraceLoggingUInt32(d->compl[0].status, "AuthTxStatus"),
                          TraceLoggingBoolean(d->assoc_seen, "AssocSeen"),
                          TraceLoggingUInt16(d->assoc.status, "AssocStatus"),
                          TraceLoggingHexUInt16(d->assoc.aid, "AidRaw"),
                          TraceLoggingBoolean(d->compl_seen[1], "AssocTxCompl"),
                          TraceLoggingUInt32(d->compl[1].status, "AssocTxStatus"),
                          TraceLoggingUInt32(d->confs, "AssocConfs"), TraceLoggingUInt32(d->deauths, "Deauths"),
                          TraceLoggingUInt16(d->deauth.reason, "DeauthReason"),
                          TraceLoggingUInt32(d->m5b_malformed, "Malformed"),
                          TraceLoggingUInt32(d->rx_errors, "RxErrors"),
                          TraceLoggingUInt16(htc->endpoints[htc->wmi].credits, "WmiCredits"));
    TraceLoggingWrite(WcnTrace, "M5a2Stop", TraceLoggingString(outcome, "Outcome"),
                      TraceLoggingUInt32(m5a2_sent, "M5a2Sent"), TraceLoggingUInt32(WcnM5a2Steps, "M5a2Planned"),
                      TraceLoggingBoolean(d->resp_short, "RespShort"),
                      TraceLoggingBoolean(d->map_seen, "MapSeen"), TraceLoggingUInt32(d->map.type, "MapType"),
                      TraceLoggingUInt32(d->map.peer_id, "PeerId"), TraceLoggingUInt32(d->map.vdev_id, "MapVdevId"),
                      TraceLoggingUInt32(d->map.hw_peer_id, "HwPeerId"),
                      TraceLoggingHexUInt32(d->map.ast_hash, "AstHash"),
                      TraceLoggingUInt32(d->maps_ignored, "MapsIgnored"), TraceLoggingUInt32(d->map_short, "MapShort"),
                      TraceLoggingUInt32(d->unmaps, "Unmaps"), TraceLoggingHexUInt32(reo_dma, "ReoDma"),
                      TraceLoggingHexUInt32(WcnM5a2DefaultRouting, "DefaultRouting"));
    TraceLoggingWrite(WcnTrace, "M5aStop", TraceLoggingString(outcome, "Outcome"),
                      TraceLoggingUInt32(d->round + 1, "ScanRounds"),
                      TraceLoggingUInt32(d->ssid_frames, "SsidFrames"),
                      TraceLoggingUInt32(d->ssid_rejected, "SsidRejected"),
                      TraceLoggingUInt32(d->ssid_too_long, "SsidTooLong"),
                      TraceLoggingBoolean(d->best_found, "Found"), TraceLoggingUInt32(d->best_snr, "BestSnr"),
                      TraceLoggingUInt32(d->best_freq, "BestFreq"), TraceLoggingUInt32(sent, "M5aSent"),
                      TraceLoggingBoolean(d->resp_seen, "RespSeen"),
                      TraceLoggingUInt32(d->resp.status, "RespStatus"),
                      TraceLoggingUInt32(d->resp_malformed, "RespMalformed"),
                      TraceLoggingUInt16(htc->endpoints[htc->wmi].credits, "WmiCredits"),
                      TraceLoggingUInt16(htc->ready.credits, "WmiCreditsInitial"),
                      TraceLoggingUInt32(host_events, "HostEvents"), TraceLoggingUInt32(sys_err, "SysErrEvents"),
                      TraceLoggingUInt32(d->ce2_max, "Ce2MaxBacklog"), TraceLoggingUInt32(d->ce2_stage, "Ce2MaxStage"),
                      TraceLoggingUInt32(d->gap_max_ms, "PollGapMaxMs"),
                      TraceLoggingUInt32(d->gap_stage, "PollGapStage"));
}

/* M5a1 choice: the BSS as net80211 stores it and the qwz decisions derived from it. */
static void M5aTraceChoice(const WcnM2 *s, const WcnM4dState *d, uint32_t tx, uint32_t rx, BOOLEAN mbss)
{
    const WcnBss *b = &s->m5a_bss;
    const WcnM5aDecision *m = &s->m5a_dec;
    TraceLoggingWrite(WcnTrace, "M5aBss", TraceLoggingBinary(b->bssid, 6, "Bssid"),
                      TraceLoggingCountedString((const char *)b->ssid, b->ssid_len, "Ssid"),
                      TraceLoggingUInt32(d->best_freq, "RxFreq"), TraceLoggingUInt32(b->chan, "Channel"),
                      TraceLoggingUInt32(b->freq, "Freq"), TraceLoggingUInt32(d->best_snr, "Snr"),
                      TraceLoggingUInt16(b->bintval, "BeaconInterval"),
                      TraceLoggingHexUInt16(b->capinfo, "CapInfo"),
                      TraceLoggingBinary(b->rates_ie, b->rates_ie_len, "RatesIe"),
                      TraceLoggingBinary(b->xrates_ie, b->xrates_ie_len, "XRatesIe"),
                      TraceLoggingUInt8(b->htcap_len, "HtCapLen"), TraceLoggingBinary(b->htcap, 26, "HtCap"),
                      TraceLoggingUInt8(b->htop_len, "HtOpLen"), TraceLoggingBinary(b->htop, 22, "HtOp"),
                      TraceLoggingBoolean(b->has_erp, "HasErpIe"), TraceLoggingHexUInt8(b->erp, "ErpIe"),
                      TraceLoggingUInt32(d->best_len, "FrameBytes"));
    TraceLoggingWrite(WcnTrace, "M5aDecision", TraceLoggingUInt32(m->mode, "Mode"),
                      TraceLoggingString(WcnM5aModeName(m->mode), "ModeName"),
                      TraceLoggingUInt32(m->mhz, "Mhz"), TraceLoggingUInt32(m->freq1, "CenterFreq1"),
                      TraceLoggingHexUInt32(m->info, "ChanInfo"),
                      TraceLoggingBoolean(m->supports_ht, "SupportsHt"),
                      TraceLoggingBoolean(m->chan40, "SupportsHtChan40"),
                      TraceLoggingHexUInt8(m->htop0, "HtOp0"), TraceLoggingUInt8(m->sco, "Sco"),
                      TraceLoggingBoolean(m->node_erp, "NodeErp"), TraceLoggingUInt32(m->abg_mode, "AbgMode"),
                      TraceLoggingBinary(m->rates, m->nrates, "NegotiatedRates"),
                      TraceLoggingUInt32(m->min_basic, "MinBasicRate500k"),
                      TraceLoggingUInt32(m->preamble, "Preamble"),
                      TraceLoggingHexInt32(m->hw_rate_code, "HwRateCode"),
                      TraceLoggingBoolean(m->cck_long_preamble, "CckLongPreambleChosen"),
                      TraceLoggingUInt32(tx, "TxStreams"), TraceLoggingUInt32(rx, "RxStreams"),
                      TraceLoggingBoolean(mbss, "MbssInVdevStart"));
    M4bTraceRaw("M5aBeacon", 0, "chosen beacon", s->m5a_frame, d->best_len);
}

/* M5c1: frames taken from the REO destination rings REO2SW1..4 (DpRings 9..12). */
enum { M5cRingFirst = 9, M5cRingCount = 4, M5cRingExcept = 13, M5cRingWbmErr = 4 };
C_ASSERT(sizeof(((WcnM3bDma *)0)->ring_cpu) / sizeof(uint8_t *) == DpRingCount);

typedef struct {
    uint32_t tail[M5cRingCount];         /* in 32-bit words */
    unsigned entries, kind[WcnRxKinds], push_errors, continuations, desc_traced;
    unsigned ethertype_arp, ethertype_ipv4, ethertype_ipv6, ethertype_eapol, ethertype_other;
    unsigned refilled, refill_failed;
    /* M5c3 */
    unsigned eth[WcnEthKinds], filtered, paused, no_buffer, indicated, rx_traced;
    uint32_t tcl_head, wbm_tail;         /* in 32-bit words */
    unsigned tx_eapol_traced;
    unsigned tx_sent, tx_compl, tx_ok, tx_bad, tx_bad_run, tx_mec, tx_max_ms;
    uint64_t up_ms;
    /* M6: WPA2 network. The link is down and Send closed until the keys are in the card. */
    BOOLEAN secured, m6_late;
    unsigned eapol, protected_traced[2], decrypt[8];   /* decrypt: data frames of our AP by decrypt status */
    WcnM6 m6;
    /* M6 step 5a: the replay check (rx_pn.c). 0.7.0.64: only what WcnPnPass lets through goes on; pn.count has the
       drops by reason (Replay, NoKey, Format, Off), pn_dropped all of them. */
    WcnPn pn;
    unsigned pn_traced[2], drop_replay, pn_drop_traced, pn_cand_retry, pn_cand_ring, pn_cand_unexplained;
    unsigned pn_dropped, pn_format_traced;
    /* M6 step 5b: the group key handshake (m6_rekey.c) once the keys are up. key_sending: the INSTALL_KEY being sent is
       the rekey's; key_sent: its event is awaited. pn_wait: the first group frame under the new key id is traced. */
    WcnRekey rekey;
    BOOLEAN rekey_key_sending, rekey_key_sent, rekey_pn_wait;
    unsigned rekey_g1, rekey_other, rekey_traced, rekey_pn_index, rekey_pn_seen;
    uint64_t rekey_g1_ms, rekey_key_ms;
    uint8_t tx_eapol[WcnTxSlots + 1];    /* message number of the frame in the slot, 0 = a frame of Windows */
    /* M7-2 (M7Tid0): data of our AP in the REO rings, QoS TID 0: unicast MPDU (first MSDU) and MSDU, group MSDU,
       QoS Null; non-QoS data. open_traced: RxDecrypt1 events. */
    unsigned tid0_mpdu, tid0_msdu, tid0_group, tid0_null, nonqos, open_traced;
    unsigned mpdu_traced;                /* M7-3: M7MpduStart events (first M7MpduTraceMax data frames) */
    /* M7-4 (M7ErrRings): entries of REO2SW0 [0] and WBM2SW3 [1] read so far, logged raw, PN_CHECK_FAILED, group */
    unsigned err_seen[2], err_logged[2], err_pn_failed[2], err_group[2], err_bad_head;
} WcnM5c;

/* M5c3: the only place that changes the link. Not indicated any more once Halt or Shutdown has begun (M7-10: or asked
   for WcnStopChip). */
static void SetLink(WcnAdapter *a, BOOLEAN up)
{
    NDIS_STATUS_INDICATION status;
    NDIS_LINK_STATE link;
    if (InterlockedExchange(&a->link_up, up) == up) return;
    TraceLoggingWrite(WcnTrace, "NdisLink", TraceLoggingBoolean(up, "Up"));
    if (ProbeStopping(a) || StopRequested(a)) return;
    RtlZeroMemory(&link, sizeof(link));
    link.Header.Type = NDIS_OBJECT_TYPE_DEFAULT;
    link.Header.Revision = NDIS_LINK_STATE_REVISION_1;
    link.Header.Size = NDIS_SIZEOF_LINK_STATE_REVISION_1;
    link.MediaConnectState = up ? MediaConnectStateConnected : MediaConnectStateDisconnected;
    link.MediaDuplexState = up ? MediaDuplexStateFull : MediaDuplexStateUnknown;
    link.XmitLinkSpeed = link.RcvLinkSpeed = up ? WcnNdisLinkSpeed : NDIS_LINK_SPEED_UNKNOWN;
    link.PauseFunctions = NdisPauseFunctionsUnsupported;
    RtlZeroMemory(&status, sizeof(status));
    status.Header.Type = NDIS_OBJECT_TYPE_STATUS_INDICATION;
    status.Header.Revision = NDIS_STATUS_INDICATION_REVISION_1;
    status.Header.Size = NDIS_SIZEOF_STATUS_INDICATION_REVISION_1;
    status.SourceHandle = a->miniport;
    status.StatusCode = NDIS_STATUS_LINK_STATE;
    status.StatusBuffer = &link;
    status.StatusBufferSize = sizeof(link);
    if (ExAcquireRundownProtection(&a->link_run)) {
        NdisMIndicateStatusEx(a->miniport, &status);
        ExReleaseRundownProtection(&a->link_run);
    }
}

typedef struct { NDIS_HANDLE miniport; PNET_BUFFER_LIST list; } WcnIndication;

static EXPAND_STACK_CALLOUT IndicateOnNewStack;
static VOID IndicateOnNewStack(PVOID parameter)
{
    const WcnIndication *i = parameter;
    NdisMIndicateReceiveNetBufferLists(i->miniport, i->list, NDIS_DEFAULT_PORT_NUMBER, 1,
                                       NDIS_RECEIVE_FLAGS_RESOURCES);
}

/* a->rx_frame, bytes long, goes up. NDIS_RECEIVE_FLAGS_RESOURCES: the NBL is ours again at the return, Windows
   keeps nothing of it, so Pause only has to wait for the rundown reference. Worker thread only. */
static void M5cIndicate(WcnAdapter *a, WcnM5c *c, size_t bytes)
{
    PNET_BUFFER_LIST list;
    KIRQL irql;
    BOOLEAN ok = FALSE;
    int kind;
    KeAcquireSpinLock(&a->oid_lock, &irql);
    kind = WcnEthFilter(a->rx_frame, a->mac, a->filter, a->multicast, a->multicast_count);
    KeReleaseSpinLock(&a->oid_lock, irql);
    if (kind == WcnEthDrop) {
        ++c->filtered;
        return;
    }
    if (!InterlockedCompareExchange(&a->link_up, 0, 0) || StopRequested(a) || !ExAcquireRundownProtection(&a->rx_run)) {
        ++c->paused;
        InterlockedIncrement64(&a->rx_discards);
        return;
    }
    list = NdisAllocateNetBufferAndNetBufferList(a->rx_pool, 0, 0, a->rx_mdl, 0, bytes);
    if (list) {
        /* about 10 KB of the 24 KB stack are taken by the worker: the network stack gets one of its own */
        WcnIndication i;
        list->SourceHandle = a->miniport;
        i.miniport = a->miniport;
        i.list = list;
        ok = NT_SUCCESS(KeExpandKernelStackAndCallout(IndicateOnNewStack, &i, MAXIMUM_EXPANSION_SIZE));
        NdisFreeNetBufferList(list);
    }
    if (ok) {
        ++c->indicated;
        InterlockedIncrement64(&a->rx_packets[kind]);
        InterlockedAdd64(&a->rx_bytes[kind], (LONG64)bytes);
    } else {
        ++c->no_buffer;
        InterlockedIncrement64(&a->rx_no_buffer);
    }
    ExReleaseRundownProtection(&a->rx_run);
}

static uint32_t M5cHead(const WcnM3bDma *dma, unsigned ring)
{
    const WcnDpRingSpec *r = &DpRings[ring];
    return *(volatile const uint32_t *)(dma->ring_cpu[ring] + (size_t)r->entries * r->words * 4);
}

/* M5c2: gives a consumed buffer back on rx_refill_buf with its own cookie (qwz_dp_rxbufs_replenish,
   qwz.c:13536-13655). The entry goes to the host's head; the head slot is published by M5cRefillPublish. */
static void M5cRefill(WcnM3bDma *dma, WcnM5c *c, int index)
{
    const WcnM4aRingSpec *r = &WcnM4aRings[0];
    uint32_t words = (uint32_t)r->entries * r->entry_words;
    uint8_t *ring = dma->m4a_cpu[0];
    uint32_t head = dma->refill_head_posted, next = (head + r->entry_words) % words;
    uint32_t tail = *(volatile const uint32_t *)(ring + (size_t)words * 4 + 4);
    uint8_t *buffer = dma->rxbuf_cpu[index / WcnSptEntries] + (size_t)(index % WcnSptEntries) * WcnRefillBufferBytes;
    if (tail >= words || tail % r->entry_words || next == tail) {
        ++c->refill_failed;              /* ring full or impossible tail: the buffer stays with the host */
        return;
    }
    RtlZeroMemory(buffer, WcnRxDescBytes + WcnRxRawBytes);   /* no stale msdu_done or header */
    if (!WcnRefillEntry(ring + (size_t)head * 4, dma->rxbuf_dma[index / WcnSptEntries] +
                        (uint64_t)(index % WcnSptEntries) * WcnRefillBufferBytes, (unsigned)index)) {
        ++c->refill_failed;
        return;
    }
    dma->refill_head_posted = next;
    ++c->refilled;
}

static void M5cRefillPublish(WcnM3bDma *dma)
{
    const WcnM4aRingSpec *r = &WcnM4aRings[0];
    KeMemoryBarrier();
    *(volatile uint32_t *)(dma->m4a_cpu[0] + (size_t)r->entries * r->entry_words * 4) = dma->refill_head_posted;
    KeMemoryBarrier();
}

static unsigned M5cErrors(const WcnM5c *c)
{
    unsigned n = c->push_errors;
    for (unsigned k = WcnRxFirstError; k < WcnRxKinds; ++k) n += c->kind[k];
    return n;
}

/* M6: what an EAPOL frame says about itself; its nonce, MIC and key data are not logged (build/m6-plan.md, 3). */
static void M6Eapol(WcnM5c *c, const uint8_t *eapol, size_t bytes)
{
    WcnEapolInfo e;
    int key = WcnEapolDecode(eapol, bytes, &e);
    ++c->eapol;
    if (c->eapol > M6EapolTraceMax) return;
    TraceLoggingWrite(WcnTrace, "M6Eapol", TraceLoggingUInt32(c->eapol, "Index"),
                      TraceLoggingUInt32((ULONG)(BootMilliseconds() - c->up_ms), "UpMs"),
                      TraceLoggingBoolean(key != 0, "KeyFrame"), TraceLoggingInt32(e.message, "Message"),
                      TraceLoggingHexUInt16(e.info, "KeyInfo"), TraceLoggingUInt64(e.replay, "ReplayCounter"),
                      TraceLoggingBoolean((e.info & WcnInfoMic) != 0, "Mic"),
                      TraceLoggingUInt16(e.key_bytes, "KeyLength"), TraceLoggingUInt16(e.data_bytes, "KeyDataBytes"),
                      TraceLoggingUInt8(e.version, "EapolVersion"), TraceLoggingUInt8(e.type, "EapolType"),
                      TraceLoggingUInt8(e.desc, "Descriptor"), TraceLoggingUInt16(e.body_bytes, "BodyBytes"),
                      TraceLoggingUInt32((ULONG)bytes, "Bytes"));
}

/* EAPOL can take the last WcnTxReserve slots. Caller holds tx_lock. */
static unsigned TxTakeService(WcnAdapter *a)
{
    unsigned slot = WcnTxTake(&a->txq);
    if (slot && a->txq.free_count < WcnTxReserve) ++a->backlog.reserve_used;
    return slot;
}

static BOOLEAN M6Send(WcnAdapter *a, WcnM5c *c, const uint8_t *eth, size_t bytes, unsigned message, const uint8_t *mac)
{
    unsigned slot;
    size_t n = 0;
    KIRQL irql;
    KeAcquireSpinLock(&a->tx_lock, &irql);
    slot = TxTakeService(a);
    if (slot) {
        n = WcnEthToNwifi(eth, bytes, a->bssid, mac, a->tx_cpu + (size_t)(slot - 1) * WcnTxSlotBytes, WcnTxSlotBytes);
        if (n) WcnTxPut(&a->txq, slot, (unsigned)n, (unsigned)bytes, WcnEthUnicast);
        else WcnTxGiveBack(&a->txq, slot);
    }
    KeReleaseSpinLock(&a->tx_lock, irql);
    if (!n) return FALSE;
    c->tx_eapol[slot] = (uint8_t)message;
    return TRUE;
}

/* M6 step 5b: group message 2, already native wifi with the Protected bit (WcnEapolProtected) -> a transmit slot. */
static BOOLEAN M6SendNwifi(WcnAdapter *a, WcnM5c *c, const uint8_t *frame, size_t bytes, unsigned message)
{
    unsigned slot;
    KIRQL irql;
    if (!bytes || bytes > WcnTxSlotBytes) return FALSE;
    KeAcquireSpinLock(&a->tx_lock, &irql);
    slot = TxTakeService(a);
    if (slot) {
        RtlCopyMemory(a->tx_cpu + (size_t)(slot - 1) * WcnTxSlotBytes, frame, bytes);
        WcnTxPut(&a->txq, slot, (unsigned)bytes, (unsigned)bytes, WcnEthUnicast);
    }
    KeReleaseSpinLock(&a->tx_lock, irql);
    if (!slot) return FALSE;
    c->tx_eapol[slot] = (uint8_t)message;
    return TRUE;
}

/* M6 step 5b: an EAPOL frame after the keys are up goes to m6_rekey only (the 4-way never starts again, KRACK).
   decrypted: it came with the Protected bit and the card decrypted it. Logged: what it was, never key or MIC. */
static void M6Rekey(WcnAdapter *a, WcnM2 *s, WcnM5c *c, size_t bytes, BOOLEAN decrypted)
{
    static const char *const kinds[] = {"NotOurs", "Taken", "Repeated", "Busy", "Open"};
    WcnWpaResult r;
    WcnEapolInfo e = {0};
    uint64_t now = BootMilliseconds();
    int frame = bytes > WcnEthHeader && WcnEapolDecode(a->rx_frame + WcnEthHeader, bytes - WcnEthHeader, &e);
    int kind = WcnRekeyInput(&c->rekey, &s->wpa, a->rx_frame, bytes, decrypted, &r);
    if (!frame) RtlZeroMemory(&e, sizeof(e));
    if (kind == WcnRekeyNotOurs && r.message != 11) {
        ++c->rekey_other;                /* a pairwise frame (new 4-way): not answered, the AP deauths in the end */
    } else {
        ++c->rekey_g1;
        /* 0.7.0.64 (CR10): only a new GTK opens the window of WcnM6BadDecrypt, closed by its INSTALL_KEY answer */
        if (kind == WcnRekeyTaken) WcnM6GroupTaken(&c->m6);
        c->rekey_g1_ms = now;
    }
    if (++c->rekey_traced > M6RekeyTraceMax) return;
    TraceLoggingWrite(WcnTrace, "M6RekeyG1", TraceLoggingUInt32(c->rekey_g1, "Group1"),
                      TraceLoggingUInt32((ULONG)(now - c->up_ms), "UpMs"),
                      TraceLoggingString(kinds[kind], "Result"), TraceLoggingInt32(r.message, "Message"),
                      TraceLoggingBoolean(decrypted, "Decrypted"),
                      TraceLoggingHexUInt16(e.info, "KeyInfo"), TraceLoggingUInt64(e.replay, "ReplayCounter"),
                      TraceLoggingUInt32(r.gtk_index, "KeyId"), TraceLoggingUInt32(r.gtk_bytes, "GtkBytes"),
                      TraceLoggingInt32(r.mic_ok, "MicOk"), TraceLoggingString(WcnWpaReasonName(r.reason), "Reason"),
                      TraceLoggingBinary(r.gtk_rsc, WcnPnBytes, "KeyRsc"),
                      TraceLoggingUInt32((ULONG)c->rekey.bytes, "ReplyBytes"),
                      TraceLoggingString(c->rekey.failed ? c->rekey.failed : "", "Failed"));
}

/* M6: the 4-way handshake; the worker puts the keys of M3 into the card once M4 is confirmed. a->rx_frame is the
   EAPOL frame. Once the keys are up every EAPOL frame goes to M6Rekey (step 5b). */
static void M6Handshake(WcnAdapter *a, WcnM2 *s, WcnM5c *c, size_t bytes, const uint8_t *mac, BOOLEAN decrypted)
{
    WcnWpaResult r;
    WcnM6 *m = &c->m6;
    static const char *const actions[] = {"Ignore", "SendM2", "SendM4", "SendG2", "Fail"};
    unsigned answer = 0;
    BOOLEAN queued = FALSE;
    if (m->failed) return;
    if (m->key == WcnM6KeyUp) {
        M6Rekey(a, s, c, bytes, decrypted);
        return;
    }
    WcnWpaInput(&s->wpa, a->rx_frame, bytes, FALSE, s->wpa_reply, &r);
    WcnM6Eapol(m, (unsigned)r.message, r.action == WcnWpaSendM2);   /* 0.7.0.64 (CR9): m1 = accepted M1 */
    if (r.action == WcnWpaSendM2) answer = 2;
    if (r.action == WcnWpaSendM4) {
        answer = 4;
        ++m->m3_good;
    }
    if (answer) {
        queued = M6Send(a, c, s->wpa_reply, r.reply_bytes, answer, mac);
        if (!queued) m->failed = "EapolNotQueued";
        else if (answer == 4) ++m->m4_sent;
        else if (!m->m2_sent++) m->m2_ms = BootMilliseconds();
    } else if (r.action == WcnWpaSendG2) {
        /* before the keys are up: not answered (step 5b answers it), not a GTK change (CR10): no count */
    } else if (r.action != WcnWpaIgnore) {
        m->failed = "M3Refused";
    } else if (r.reason == WcnWpaCrypto) {
        m->failed = "CryptoFailed";
    } else if (r.message == 3 && r.reason == WcnWpaBadMic) {
        m->failed = "M3BadMic";
    } else if (r.message == 3 && r.reason == WcnWpaBadWrap) {
        m->failed = "M3BadWrap";
    }
    RtlSecureZeroMemory(s->wpa_reply, sizeof(s->wpa_reply));
    if (c->eapol > M6EapolTraceMax) return;
    TraceLoggingWrite(WcnTrace, "M6Wpa", TraceLoggingUInt32(c->eapol, "Index"),
                      TraceLoggingInt32(r.message, "Message"),
                      TraceLoggingString(actions[r.action], "Action"),
                      TraceLoggingString(WcnWpaReasonName(r.reason), "Reason"),
                      TraceLoggingBoolean(queued, "Queued"), TraceLoggingUInt32((ULONG)r.reply_bytes, "ReplyBytes"),
                      TraceLoggingInt32(r.mic_ok, "MicOk"), TraceLoggingInt32(r.rsn_ok, "RsnMatch"),
                      TraceLoggingUInt32(r.gtk_index, "GtkIndex"), TraceLoggingUInt32(r.gtk_bytes, "GtkBytes"),
                      TraceLoggingBinary(r.gtk_rsc, sizeof(r.gtk_rsc), "KeyRsc"));
}

/* M6 step 3: the decryption of a data frame of our AP. Writes the 802.11 header and the 8 bytes after it (LLC/SNAP or
   the CCMP header: no secret, and an EAPOL nonce starts later) of the first encrypted frames and of the one that ends
   the stage. */
static void M6Protected(WcnM5c *c, const uint8_t *buffer, const WcnRxFrame *f, int eth, int llc, const uint8_t *bssid)
{
    const uint8_t *p = buffer + f->offset;
    unsigned header;
    const char *stop = NULL;
    if ((f->kind != WcnRxDataFromAp && f->kind != WcnRxDescError && f->kind != WcnRxBadDecap &&
         f->kind != WcnRxMismatch) || !RtlEqualMemory(f->addr2, bssid, 6)) return;
    ++c->decrypt[f->decrypt];
    if (eth == WcnEthUnknown ||
        (f->decrypt == WcnRxDecryptOk && (f->kind == WcnRxBadDecap || f->kind == WcnRxMismatch))) stop = "UnknownFormat";
    else if (WcnM6BadDecrypt(&c->m6, f->decrypt, BootMilliseconds())) stop = "BadDecrypt";
    if (stop && !c->m6.failed) c->m6.failed = stop;
    if (f->decrypt == WcnRxDecryptOpen && c->open_traced < M7OpenTraceMax) {
        /* M7-2: which frames give Decrypt1. Header and LLC only (WcnRxLoggedBytes), no payload: an EAPOL-Key
           frame carries nonce and MIC (CLAUDE.md, secrets). */
        ++c->open_traced;
        TraceLoggingWrite(WcnTrace, "RxDecrypt1", TraceLoggingUInt32(c->entries, "Index"),
                          TraceLoggingUInt32((ULONG)(BootMilliseconds() - c->up_ms), "UpMs"),
                          TraceLoggingString(WcnRxKindName(f->kind), "Kind"), TraceLoggingHexUInt16(f->fc, "FrameControl"),
                          TraceLoggingHexUInt16(f->ethertype, "Ethertype"), TraceLoggingUInt8(f->tid, "Tid"),
                          TraceLoggingUInt16(f->seq, "Seq"), TraceLoggingUInt16(f->msdu_len, "MsduLen"),
                          TraceLoggingUInt8(f->decap, "Decap"), TraceLoggingHexUInt8(f->errors, "ErrMap"),
                          TraceLoggingBinary(f->dst, 6, "Dst"), TraceLoggingBinary(f->src, 6, "Src"),
                          TraceLoggingInt32(eth, "Ethernet"), TraceLoggingInt32(c->m6.key, "KeyStep"),
                          TraceLoggingUInt32(c->rekey_g1, "RekeyG1"),
                          TraceLoggingBinary(p, WcnRxLoggedBytes(p, f), "Header"));
    }
    if (!stop && ((f->decrypt != WcnRxDecryptOk && !(f->fc & 0x4000)) ||
                  c->protected_traced[p[4] & 1] >= M6ProtectedTraceMax)) return;
    ++c->protected_traced[p[4] & 1];
    header = WcnRxLoggedBytes(p, f);
    if (f->decap == WcnRxDecapNativeWifi || f->decap == WcnRxDecapRaw) header -= 8;
    TraceLoggingWrite(WcnTrace, "M6Protected", TraceLoggingUInt32(c->entries, "Index"),
                      TraceLoggingUInt32((ULONG)(BootMilliseconds() - c->up_ms), "UpMs"),
                      TraceLoggingString(WcnRxKindName(f->kind), "Kind"), TraceLoggingUInt8(f->decrypt, "DecryptStatus"),
                      TraceLoggingBoolean((f->fc & 0x4000) != 0, "ProtectedBit"),
                      TraceLoggingUInt8(f->decap, "Decap"), TraceLoggingHexUInt8(f->errors, "ErrMap"),
                      TraceLoggingUInt16(f->msdu_len, "MsduLen"), TraceLoggingInt32(llc, "LlcOffset"),
                      TraceLoggingInt32(eth, "Ethernet"), TraceLoggingInt32(c->m6.key, "KeyStep"),
                      TraceLoggingString(stop ? stop : "", "Stop"), TraceLoggingUInt32(header, "HeaderBytes"),
                      TraceLoggingBinary(p, header, "Header"), TraceLoggingBinary(p + header, 8, "After8"));
}

/* M6 step 5a: the packet number of a decrypted frame of our AP, before an echo is dropped. TRUE: drop it (0.7.0.64:
   everything WcnPnPass does not let through, by reason in c->pn.count). The six bytes of the number are not secret.
   The descriptor is logged as M5cRxDesc logs it: without the copy of the frame from offset 272. */
static BOOLEAN M6Pn(WcnM5c *c, unsigned ring, const uint8_t *buffer, const WcnRxFrame *f)
{
    WcnPnSeen seen;
    int group = f->dst[0] & 1;
    int kind = WcnPnCheck(&c->pn, ring, buffer, WcnRefillBufferBytes, f, &seen);
    BOOLEAN pass = WcnPnPass(kind) != 0;
    if (kind == WcnPnReplay) ++c->drop_replay;
    if (!pass) ++c->pn_dropped;
    /* 0.7.0.49: unicast TID 0..15 with an old number is not dropped (REO checks it). Explained: the retry bit, or the
       last number of the slot came on another REO ring. */
    if (f->first && kind != WcnPnOk) {
        BOOLEAN other_ring = seen.last_ring != 0xFF && seen.last_ring != ring;
        if (kind == WcnPnCandidate) {
            if (seen.retry) ++c->pn_cand_retry;
            if (other_ring) ++c->pn_cand_ring;
            if (!seen.retry && !other_ring) ++c->pn_cand_unexplained;
        }
        if (c->pn_drop_traced < M6PnDropTraceMax) {
            ++c->pn_drop_traced;
            TraceLoggingWrite(WcnTrace, "M6PnDrop", TraceLoggingUInt32(c->entries, "Index"),
                              TraceLoggingUInt32((ULONG)(BootMilliseconds() - c->up_ms), "UpMs"),
                              TraceLoggingString(WcnPnName(kind), "Verdict"),
                              TraceLoggingBoolean(!pass, "Dropped"),
                              TraceLoggingBoolean(group != 0, "Group"), TraceLoggingUInt8(seen.key, "KeyId"),
                              TraceLoggingUInt8(seen.slot, "Tid"), TraceLoggingUInt32(ring + 1, "ReoRing"),
                              TraceLoggingUInt32(seen.last_ring == 0xFF ? 0 : seen.last_ring + 1u, "LastReoRing"),
                              TraceLoggingUInt16(f->seq, "Seq"), TraceLoggingBoolean(seen.retry != 0, "Retry"),
                              TraceLoggingBinary(seen.raw, WcnPnBytes, "Raw"), TraceLoggingUInt64(seen.before, "Last"));
        }
    }
    if (f->first && c->pn_traced[group] < M6PnTraceMax) {
        ++c->pn_traced[group];
        TraceLoggingWrite(WcnTrace, "M6Pn", TraceLoggingUInt32(c->entries, "Index"),
                          TraceLoggingUInt32((ULONG)(BootMilliseconds() - c->up_ms), "UpMs"),
                          TraceLoggingBoolean(group != 0, "Group"), TraceLoggingUInt32(ring + 1, "ReoRing"),
                          TraceLoggingUInt8(seen.key, "KeyId"), TraceLoggingUInt8(seen.slot, "Tid"),
                          TraceLoggingBoolean(seen.retry != 0, "Retry"),
                          TraceLoggingUInt16(f->seq, "Seq"), TraceLoggingBinary(seen.raw, WcnPnBytes, "Raw"),
                          TraceLoggingString(WcnPnName(kind), "Verdict"),
                          TraceLoggingBoolean((f->fc & 0x4000) != 0, "ProtectedBit"));
    }
    /* M6 step 5b: group frames under the key id of the last rekey; the first one after its INSTALL_KEY is traced */
    if (f->first && group && c->rekey.installed && seen.key == c->rekey.index) {
        ++c->rekey_pn_seen;
        if (c->rekey_pn_wait && c->rekey.installed <= M6RekeyTraceMax) {
            c->rekey_pn_wait = FALSE;
            TraceLoggingWrite(WcnTrace, "M6RekeyPn", TraceLoggingUInt32(c->rekey.installed, "Installed"),
                              TraceLoggingUInt32((ULONG)(BootMilliseconds() - c->up_ms), "UpMs"),
                              TraceLoggingUInt32((ULONG)(BootMilliseconds() - c->rekey_key_ms), "AfterKeyMs"),
                              TraceLoggingUInt8(seen.key, "KeyId"), TraceLoggingUInt8(seen.slot, "Tid"),
                              TraceLoggingUInt32(ring + 1, "ReoRing"), TraceLoggingUInt16(f->seq, "Seq"),
                              TraceLoggingBinary(seen.raw, WcnPnBytes, "Raw"),
                              TraceLoggingString(WcnPnName(kind), "Verdict"));
        }
    }
    if (kind == WcnPnFormat && c->pn_format_traced < M6PnFormatTraceMax) {
        ++c->pn_format_traced;           /* CLAUDE.md 5: raw bytes; dropped, its key and slot closed (rx_pn.h) */
        TraceLoggingWrite(WcnTrace, "M6PnFormat", TraceLoggingUInt32(c->entries, "Index"),
                          TraceLoggingUInt32(ring + 1, "ReoRing"), TraceLoggingUInt8(seen.key, "KeyId"),
                          TraceLoggingUInt8(seen.slot, "Tid"),
                          TraceLoggingUInt8(f->first, "FirstMsdu"), TraceLoggingUInt8(f->last, "LastMsdu"),
                          TraceLoggingBinary(seen.raw, WcnPnBytes, "Raw"),
                          TraceLoggingBinary(buffer, WcnRxPktHdr, "Desc"));
    }
    return !pass;
}

/* M7-2: our side of GET_QUEUE_STATS of TID 0: data of our AP, routed, not a continuation. The frame control of
   mpdu_start (fc_valid): data type (0x0C = 0x08), QoS subtype bit 0x80, tid of the descriptor. MPDU: the REO entry
   marks the first MSDU of its MPDU. */
static void M7Tid0(WcnM5c *c, const WcnRxFrame *f, const WcnReoEntry *e, const uint8_t *bssid)
{
    /* M7-4: type and QoS from mpdu_start (frame control and QOS_CTRL_VALID), not from the decapped header, whose
       QoS subtype native wifi has taken away (M7-3, rx_m5c.c) */
    if (!f->fc_valid || (f->mpdu_fc & 0x0C) != 0x08 || !RtlEqualMemory(f->addr2, bssid, 6)) return;
    if (!(f->mpdu_fc & 0x80) || !f->qos_valid) { ++c->nonqos; return; }
    if (f->tid) return;
    if (f->kind == WcnRxNull) { ++c->tid0_null; return; }
    if (f->kind != WcnRxDataFromAp) return;
    if (f->dst[0] & 1) { ++c->tid0_group; return; }
    ++c->tid0_msdu;
    if (e->first) ++c->tid0_mpdu;
}

/* M7-3, passive: the first data frames (mpdu_start frame_ctrl valid, type data) with two raw 16-byte windows of
   mpdu_start (M7MpduFcWindow: info4..frame_ctrl, duration; M7MpduQosWindow: addr4, qos_ctrl, ht_ctrl, info7) and
   the tid of the descriptor (info2). No PN, no payload. M7Tid0 is left as it is. */
static void M7MpduRaw(WcnM5c *c, const WcnRxFrame *f, const WcnReoEntry *e, const uint8_t *buffer)
{
    if (!f->fc_valid || (f->fc & 0x0C) != 0x08 || c->mpdu_traced >= M7MpduTraceMax) return;
    ++c->mpdu_traced;
    TraceLoggingWrite(WcnTrace, "M7MpduStart", TraceLoggingUInt32(c->mpdu_traced, "Index"),
                      TraceLoggingInt32(f->kind, "Kind"), TraceLoggingHexUInt16(f->fc, "FrameControl"),
                      TraceLoggingUInt8(f->tid, "Tid"), TraceLoggingUInt16(f->seq, "Seq"),
                      TraceLoggingUInt8(e->first, "FirstMsdu"), TraceLoggingBinary(f->addr2, 6, "Addr2"),
                      TraceLoggingBinary(buffer + WcnRxMpduStart + M7MpduFcWindow, M7MpduWindowBytes, "FcWindow"),
                      TraceLoggingBinary(buffer + WcnRxMpduStart + M7MpduQosWindow, M7MpduWindowBytes, "QosWindow"));
}

static void M5cFrame(WcnAdapter *a, WcnM2 *s, WcnM5c *c, unsigned ring, const uint8_t *entry, const WcnReoEntry *e, int index,
                     const uint8_t *buffer, const uint8_t *bssid, const uint8_t *mac)
{
    WcnRxFrame f;
    BOOLEAN routed = e->push_reason == WcnReoPushRouting, bad, replay;
    size_t bytes = 0;
    int eth = WcnEthNotData, llc = -1;
    WcnRxDecode(buffer, WcnRefillBufferBytes, bssid, mac, &f);
    if (!routed) {
        ++c->push_errors;
    } else if (e->continuation) {
        ++c->continuations;              /* part of an MSDU that spans buffers: raw bytes only */
    } else {
        if (e->first) s->load.rx_mpdu = WcnLoadAdd(s->load.rx_mpdu, 1);
        s->load.rx_bytes = WcnLoadAdd(s->load.rx_bytes, f.msdu_len);
        ++c->kind[f.kind];
        M7Tid0(c, &f, e, bssid);
        M7MpduRaw(c, &f, e, buffer);
        if (f.kind == WcnRxNotData) {
            /* M7-1: a non-data 802.11 frame in a data ring (WcnRxDecode checked offset + msdu_len, msdu_len >= 24).
               A Block Ack action frame is counted as such; anything else: its first bytes raw, the path unknown.
               0.7.0.64 (H1): served only when addr1 is this station and addr2 the BSSID, as on the MGMT path */
            const uint8_t *p = buffer + f.offset;
            if (!M7BaFrame(&s->ba, M7BaPathData, p, f.msdu_len,
                           WcnBaToUs(p, f.msdu_len, mac, bssid, 0) != 0, 0, c->up_ms) &&
                s->ba.not_data_raw < M7NotDataRawMax) {
                ++s->ba.not_data_raw;
                TraceLoggingWrite(WcnTrace, "RxNotDataRaw", TraceLoggingUInt32(ring + 1, "ReoRing"),
                                  TraceLoggingHexUInt16(f.fc, "FrameControl"), TraceLoggingUInt16(f.msdu_len, "MsduLen"),
                                  TraceLoggingUInt8(f.decap, "Decap"), TraceLoggingUInt8(f.tid, "Tid"),
                                  TraceLoggingBinary(p, f.msdu_len > 64 ? 64 : f.msdu_len, "Frame64"));
            }
        }
        replay = c->secured && f.kind == WcnRxDataFromAp && f.decrypt == WcnRxDecryptOk &&
                 RtlEqualMemory(f.addr2, bssid, 6) && M6Pn(c, ring, buffer, &f);
        if (f.kind == WcnRxDataFromAp) {
            if (f.ethertype == 0x0806) ++c->ethertype_arp;
            else if (f.ethertype == 0x0800) ++c->ethertype_ipv4;
            else if (f.ethertype == 0x86DD) ++c->ethertype_ipv6;
            else if (f.ethertype == 0x888E) ++c->ethertype_eapol;
            else ++c->ethertype_other;
        }
        eth = c->secured ? WcnRxToEthernetRsn(buffer, WcnRefillBufferBytes, &f, mac, a->rx_frame, sizeof(a->rx_frame),
                                              &bytes, &llc) :
                           WcnRxToEthernet(buffer, WcnRefillBufferBytes, &f, mac, a->rx_frame, sizeof(a->rx_frame), &bytes);
        ++c->eth[eth];
        if (replay) {
            /* M6 step 5a: neither Windows nor the handshake gets it */
        } else if (eth == WcnEthOk && (a->rx_frame[12] << 8 | a->rx_frame[13]) == WcnEthEapol) {
            M6Eapol(c, a->rx_frame + WcnEthHeader, bytes - WcnEthHeader);
            if (c->secured) M6Handshake(a, s, c, bytes, mac, f.decrypt == WcnRxDecryptOk);
        }
        else if (eth == WcnEthOk) {
            unsigned before = c->indicated;
            M5cIndicate(a, c, bytes);
            if (c->indicated != before) ++*(a->rx_frame[0] & 1 ? &c->m6.group_up : &c->m6.unicast_up);
        }
        if (c->secured) M6Protected(c, buffer, &f, eth, llc, bssid);
    }
    bad = !routed || e->continuation || f.kind >= WcnRxFirstError;
    if (bad) InterlockedIncrement64(&a->rx_errors);
    if (c->rx_traced >= M5cRxTraceMax) return;   /* counters only from here on */
    ++c->rx_traced;
    TraceLoggingWrite(WcnTrace, "M5cRx", TraceLoggingUInt32(c->entries, "Index"),
                      TraceLoggingUInt32(ring + 1, "ReoRing"),
                      TraceLoggingString(!routed ? "PushError" : e->continuation ? "Continuation" :
                                         WcnRxKindName(f.kind), "Kind"),
                      TraceLoggingHexUInt16(f.ethertype, "Ethertype"),
                      TraceLoggingInt32(eth, "Ethernet"), TraceLoggingUInt32((ULONG)bytes, "EthernetBytes"),
                      TraceLoggingUInt8(f.decrypt, "DecryptStatus"), TraceLoggingInt32(llc, "LlcOffset"),
                      TraceLoggingUInt32(c->indicated, "Indicated"),
                      TraceLoggingBinary(f.dst, 6, "Dst"), TraceLoggingBinary(f.src, 6, "Src"),
                      TraceLoggingBinary(f.addr2, 6, "Addr2"),
                      TraceLoggingUInt16(f.msdu_len, "MsduLen"), TraceLoggingHexUInt16(f.fc, "FrameControl"),
                      TraceLoggingUInt8(f.decap, "Decap"), TraceLoggingUInt8(f.pad, "L3Pad"),
                      TraceLoggingHexUInt8(f.errors, "ErrMap"), TraceLoggingUInt8(f.fc_valid, "FcValid"),
                      TraceLoggingUInt8(f.first, "FirstMsdu"), TraceLoggingUInt8(f.last, "LastMsdu"),
                      TraceLoggingUInt8(f.tid, "Tid"), TraceLoggingUInt16(f.seq, "Seq"),
                      TraceLoggingUInt16(f.sw_peer_id, "SwPeerId"), TraceLoggingUInt16(e->peer_id, "ReoPeerId"),
                      TraceLoggingHexUInt32(f.phy_meta, "PhyMeta"),
                      TraceLoggingUInt8(e->push_reason, "PushReason"), TraceLoggingUInt8(e->error_code, "ReoErrorCode"),
                      TraceLoggingUInt32((ULONG)index, "Buffer"),
                      TraceLoggingBinary(entry, WcnReoEntryBytes, "ReoEntry"),
                      TraceLoggingBinary(buffer + WcnRxDescBytes + f.pad,
                                         bad || c->rx_traced <= M5cRxRawMax ?
                                             WcnRxLoggedBytes(buffer + WcnRxDescBytes + f.pad, &f) : 0, "Header"));
    if (c->desc_traced < M5cRxRawMax || bad) {
        ++c->desc_traced;
        TraceLoggingWrite(WcnTrace, "M5cRxDesc", TraceLoggingUInt32(c->entries, "Index"),
                          TraceLoggingBinary(buffer, WcnRxPktHdr, "Desc"));
    }
}

/* Takes every new entry of the four rings. FALSE: an entry does not name a buffer we posted, or a head
   pointer is impossible; nothing is read through such an entry (CLAUDE.md 5). *io_ok: MMIO result. */
static BOOLEAN M5cDrain(WcnCeMmio *io, WcnM2 *s, WcnM5c *c, const uint8_t *mac, BOOLEAN *io_ok)
{
    WcnM3bDma *dma = &s->m3b_dma;
    *io_ok = TRUE;
    for (unsigned n = 0; n < M5cRingCount; ++n) {
        const WcnDpRingSpec *r = &DpRings[M5cRingFirst + n];
        const uint8_t *ring = dma->ring_cpu[M5cRingFirst + n];
        uint32_t words = (uint32_t)r->entries * r->words, head = M5cHead(dma, M5cRingFirst + n);
        uint32_t start = c->tail[n];
        unsigned budget = 512;
        KeMemoryBarrier();               /* head before entries and buffers */
        if (head >= words || head % r->words) {
            TraceLoggingWrite(WcnTrace, "M5cBadEntry", TraceLoggingUInt32(n + 1, "ReoRing"),
                              TraceLoggingHexUInt32(head, "Head"), TraceLoggingHexUInt32(start, "Tail"),
                              TraceLoggingString("bad head", "Why"),
                              TraceLoggingBinary(ring + (size_t)start * 4, WcnReoEntryBytes, "ReoEntry"));
            return FALSE;
        }
        while (c->tail[n] != head && budget--) {
            const uint8_t *entry = ring + (size_t)c->tail[n] * 4;
            WcnReoEntry e;
            int index;
            ++c->entries;
            s->load.issued = WcnLoadAdd(s->load.issued, 1);
            WcnReoDecode(entry, &e);
            index = e.link_desc ? -1 : WcnRxBufferIndex(e.cookie);
            if (index < 0 || !dma->rxbuf_cpu[index / WcnSptEntries] ||
                e.paddr != dma->rxbuf_dma[index / WcnSptEntries] +
                           (uint64_t)(index % WcnSptEntries) * WcnRefillBufferBytes) {
                TraceLoggingWrite(WcnTrace, "M5cBadEntry", TraceLoggingUInt32(n + 1, "ReoRing"),
                                  TraceLoggingHexUInt32(head, "Head"), TraceLoggingHexUInt32(c->tail[n], "Tail"),
                                  TraceLoggingString("not our buffer", "Why"),
                                  TraceLoggingBinary(entry, WcnReoEntryBytes, "ReoEntry"));
                return FALSE;
            }
            M5cFrame(io->adapter, s, c, n, entry, &e, index,
                     dma->rxbuf_cpu[index / WcnSptEntries] + (size_t)(index % WcnSptEntries) * WcnRefillBufferBytes,
                     s->m5a_bss.bssid, mac);
            {
                unsigned before = c->refilled;
                M5cRefill(dma, c, index);
                if (before != c->refilled) s->load.returned = WcnLoadAdd(s->load.returned, 1);
                else s->load.shortage = WcnLoadAdd(s->load.shortage, 1);
            }
            c->tail[n] = (c->tail[n] + r->words) % words;
            if (c->pn.count[0][WcnPnFormat] || c->pn.count[1][WcnPnFormat]) break;
        }
        if (c->tail[n] != start) {
            M5cRefillPublish(dma);
            KeMemoryBarrier();
            if (!CeWrite(io, r->head + 4, c->tail[n])) {
                *io_ok = FALSE;
                return FALSE;
            }
        }
        if (c->pn.count[0][WcnPnFormat] || c->pn.count[1][WcnPnFormat]) break;
    }
    return TRUE;
}

/* 0.7.0.39: snapshot of the receive path, reads only. Pointer slots are in 32-bit words; the registers show
   whether the card still has the rings as programmed and whether it moved a head the slot does not show. */
static void M5cDiag(WcnCeMmio *io, const WcnM2 *s, const char *when)
{
    static const struct { uint32_t address; const char *name; } regs[] = {
        {DpReo, "REO_GEN_ENABLE"}, {DpReo + 0x04, "REO_DEST_CTRL_IX0"}, {DpReo + 0x08, "REO_DEST_CTRL_IX1"},
        {DpReo + 0x0c, "REO_DEST_CTRL_IX2"}, {DpReo + 0x10, "REO_DEST_CTRL_IX3"},
        {DpReo + 0x50, "REO_COOKIE_CFG0"}, {DpReo + 0x54, "REO_COOKIE_CFG1"}, {DpReo + 0xb7c, "REO_MISC_CTRL"}
    };
    const WcnM3bDma *dma = &s->m3b_dma;
    for (unsigned i = 0; i < WcnM4aRingCount; ++i) {
        const WcnM4aRingSpec *r = &WcnM4aRings[i];
        size_t bytes = (size_t)r->entries * r->entry_words * 4;
        const uint8_t *cpu = dma->m4a_cpu[i];
        if (!cpu) continue;
        TraceLoggingWrite(WcnTrace, "M5cDiagRx", TraceLoggingString(when, "When"),
                          TraceLoggingString(r->name, "Ring"),
                          TraceLoggingHexUInt32(*(volatile const uint32_t *)(cpu + bytes), "HeadSlot"),
                          TraceLoggingHexUInt32(*(volatile const uint32_t *)(cpu + bytes + 4), "TailSlot"),
                          TraceLoggingHexUInt32(i == 0 ? dma->refill_head_posted : 0, "HeadPosted"),
                          TraceLoggingUInt32(r->entry_words, "EntryWords"),
                          TraceLoggingBinary(cpu, 32, "First32"));
    }
    for (unsigned i = 0; i < DpRingCount; ++i) {
        const WcnDpRingSpec *r = &DpRings[i];
        uint32_t base = 0, size = 0, misc = 0, head = 0, tail = 0;
        BOOLEAN ok = CeAccess(io, r->base, &base, FALSE) && CeAccess(io, r->base + 4, &size, FALSE) &&
                     CeAccess(io, r->base + 0x10, &misc, FALSE) && CeAccess(io, r->head, &head, FALSE) &&
                     CeAccess(io, r->head + 4, &tail, FALSE);
        TraceLoggingWrite(WcnTrace, "M5cDiagRing", TraceLoggingString(when, "When"),
                          TraceLoggingUInt32(r->id, "RingId"), TraceLoggingBoolean(ok, "Read"),
                          TraceLoggingHexUInt32(head, "HeadReg"), TraceLoggingHexUInt32(tail, "TailReg"),
                          TraceLoggingHexUInt32(M5cHead(dma, i), "Slot"), TraceLoggingUInt32(r->words, "EntryWords"),
                          TraceLoggingHexUInt32(base, "BaseReg"),
                          TraceLoggingBoolean(base >= (uint32_t)dma->ring[i].logical.QuadPart &&
                                              base - (uint32_t)dma->ring[i].logical.QuadPart < dma->ring[i].length,
                                              "BaseInRing"),
                          TraceLoggingHexUInt32(size, "SizeReg"), TraceLoggingHexUInt32(misc, "MiscReg"));
    }
    for (unsigned i = 0; i < ARRAYSIZE(regs); ++i) {
        uint32_t value = 0;
        BOOLEAN ok = CeAccess(io, regs[i].address, &value, FALSE);
        TraceLoggingWrite(WcnTrace, "M5cDiagReg", TraceLoggingString(when, "When"),
                          TraceLoggingString(regs[i].name, "Register"), TraceLoggingBoolean(ok, "Read"),
                          TraceLoggingHexUInt32(value, "Value"));
    }
}

/* M5c3 step 3: TCL data ring 0 (DpRings[6]), completions in WBM2SW0 (DpRings[2]). */
enum { M5cRingTcl = 6, M5cRingWbmTx = 2 };
C_ASSERT(WcnTxReserve > 0 && WcnTxReserve < WcnTxSlots);
C_ASSERT(sizeof(WcnTxWait) == 24);
C_ASSERT(sizeof(WcnTxQueue) == 9232);
C_ASSERT(WcnTxSlots <= 512 - 1);   /* the TCL ring cannot fill: every slot in it is in flight */

static BOOLEAN M5cPrepareTx(WcnM2 *s)
{
    WcnM3bDma *dma = &s->m3b_dma;
    uint8_t *cpu = NULL;
    uint64_t address = 0, start, end;
    BOOLEAN overlap = FALSE;
    NTSTATUS status = M2CommonBuffer(s->dma, &dma->tx, WcnTxBlockBytes, WcnTxSlotBytes, &cpu, &address);
    if (NT_SUCCESS(status)) {
        start = (uint64_t)dma->tx.logical.QuadPart;
        end = start + dma->tx.length;
        for (unsigned j = 0; j < DpRingCount; ++j) overlap |= M4aOverlaps(&dma->ring[j], start, end);
        for (unsigned j = 0; j < DpBanks; ++j) overlap |= M4aOverlaps(&dma->links[j], start, end);
        overlap |= M4aOverlaps(&dma->spt, start, end);
        for (unsigned j = 0; j < WcnM4aRingCount; ++j) overlap |= M4aOverlaps(&dma->m4a[j], start, end);
        for (unsigned j = 0; j < ARRAYSIZE(dma->rxbuf); ++j) overlap |= M4aOverlaps(&dma->rxbuf[j], start, end);
        overlap |= M4aOverlaps(&dma->reo, start, end) || M4aOverlaps(&dma->mgmt, start, end);
        if (address + WcnTxBlockBytes > 0x100000000ull) overlap = TRUE;
    }
    TraceLoggingWrite(WcnTrace, "M5cTxBlock", TraceLoggingHexUInt64(address, "Dma"),
                      TraceLoggingUInt32(WcnTxBlockBytes, "Bytes"),
                      TraceLoggingBoolean(overlap, "OverlapOrBadAddress"), TraceLoggingNTStatus(status, "Status"));
    if (!NT_SUCCESS(status) || overlap) return FALSE;
    dma->tx_cpu = cpu;
    dma->tx_dma = (uint32_t)address;
    return TRUE;
}

/* NULL = the worker, and with windows Send too, may fill slots from now on; otherwise the stop outcome. */
static const char *M5cTxOpen(WcnCeMmio *io, WcnM2 *s, const WcnPeerMap *map, BOOLEAN windows)
{
    WcnAdapter *a = io->adapter;
    WcnM3bDma *dma = &s->m3b_dma;
    uint32_t bank = 0;
    KIRQL irql;
    if (map->type != WcnHttT2hPeerMap2) return "TxNoPeerMap2";   /* no AST index and hash */
    if (!M5cPrepareTx(s)) return "TxAllocFailed";
    if (!CeWrite(io, WcnTclBankRegister, WcnTclBankConfig) || !CeAccess(io, WcnTclBankRegister, &bank, FALSE))
        return "TxMmioFailed";
    TraceLoggingWrite(WcnTrace, "M5cTxBank", TraceLoggingHexUInt32(bank, "Readback"));
    if (bank != WcnTclBankConfig) return "TxBankFailed";
    dma->tx_published = TRUE;            /* from here on the block stays until power-off */
    KeAcquireSpinLock(&a->tx_lock, &irql);
    RtlCopyMemory(a->bssid, s->m5a_bss.bssid, sizeof(a->bssid));
    a->tx_cpu = dma->tx_cpu;
    WcnTxQueueInit(&a->txq);
    a->tx_open = windows;
    a->tx_protect = !windows;
    KeReleaseSpinLock(&a->tx_lock, irql);
    return NULL;
}

/* Pending slots -> TCL entries, one doorbell. NULL or the stop outcome. */
static const char *M5cTxSubmit(WcnCeMmio *io, WcnM2 *s, WcnM5c *c, const WcnPeerMap *map)
{
    WcnAdapter *a = io->adapter;
    WcnM3bDma *dma = &s->m3b_dma;
    uint64_t batch_bytes = 0, batch_mpdu = 0;
    const WcnDpRingSpec *r = &DpRings[M5cRingTcl];
    uint32_t words = (uint32_t)r->entries * r->words, head = c->tcl_head;
    for (;;) {
        uint8_t *entry = dma->ring_cpu[M5cRingTcl] + (size_t)head * 4;
        unsigned slot, bytes;
        KIRQL irql;
        KeAcquireSpinLock(&a->tx_lock, &irql);
        slot = WcnTxNext(&a->txq, BootMilliseconds());
        bytes = a->txq.bytes[slot];
        KeReleaseSpinLock(&a->tx_lock, irql);
        if (!slot) break;
        if (!WcnTclEntry(entry, (uint64_t)dma->tx_dma + (slot - 1) * WcnTxSlotBytes, bytes, slot,
                         map->hw_peer_id, map->ast_hash)) return "TxEntryFailed";
        ++batch_mpdu;
        batch_bytes += bytes;
        if (++c->tx_sent <= M5cTxTraceMax)
            TraceLoggingWrite(WcnTrace, "M5cTx", TraceLoggingUInt32(c->tx_sent, "Index"),
                              TraceLoggingUInt32(slot, "Slot"), TraceLoggingUInt32(bytes, "Bytes"),
                              TraceLoggingBinary(entry, WcnTclEntryBytes, "TclEntry"),
                              TraceLoggingBinary(dma->tx_cpu + (size_t)(slot - 1) * WcnTxSlotBytes,
                                                 WcnTxNwifiHeader, "Header"));
        head = (head + r->words) % words;
    }
    if (head == c->tcl_head) return NULL;
    WcnLoadTcl(&s->load, head, M5cHead(dma, M5cRingTcl), words, r->words);
    KeMemoryBarrier();                   /* frames and entries before the doorbell */
    if (!CeWrite(io, r->head, head)) return "MmioFailed";
    s->load.tx_mpdu = WcnLoadAdd(s->load.tx_mpdu, batch_mpdu);
    s->load.tx_bytes = WcnLoadAdd(s->load.tx_bytes, batch_bytes);
    c->tcl_head = head;
    return NULL;
}

/* WBM2SW0: frees the slots. A completion that is not one of our frames in flight is logged raw and ends the
   stage (CLAUDE.md 5); qwz would skip it. */
static const char *M5cTxCompletions(WcnCeMmio *io, WcnM2 *s, WcnM5c *c)
{
    WcnAdapter *a = io->adapter;
    const WcnDpRingSpec *r = &DpRings[M5cRingWbmTx];
    const uint8_t *ring = s->m3b_dma.ring_cpu[M5cRingWbmTx];
    uint32_t words = (uint32_t)r->entries * r->words, head = M5cHead(&s->m3b_dma, M5cRingWbmTx), start = c->wbm_tail;
    const char *stop = NULL;
    KeMemoryBarrier();                   /* head before entries */
    if (head >= words || head % r->words) {
        TraceLoggingWrite(WcnTrace, "M5cTxBadHead", TraceLoggingHexUInt32(head, "Head"),
                          TraceLoggingHexUInt32(start, "Tail"));
        return "TxBadHead";
    }
    while (!stop && c->wbm_tail != head) {
        const uint8_t *entry = ring + (size_t)c->wbm_tail * 4;
        BOOLEAN from_card, mec;
        unsigned slot = 0, kind = 0, eth_bytes = 0;
        uint64_t sent = 0;
        ULONG took = 0;
        WcnTxStatus t;
        WcnTxComplete(entry, &t);
        ++c->tx_compl;
        from_card = t.source == WcnTxSourceTqm || t.source == WcnTxSourceFw;
        mec = t.source == WcnTxSourceFw && t.reason == WcnTxFwMecNotify;   /* qwz: nothing is freed */
        if (from_card && !mec) {
            KIRQL irql;
            KeAcquireSpinLock(&a->tx_lock, &irql);
            slot = WcnTxDone(&a->txq, t.cookie, t.paddr, s->m3b_dma.tx_dma);
            if (slot) {
                kind = a->txq.kind[slot];
                eth_bytes = a->txq.eth_bytes[slot];
                sent = a->txq.sent_ms[slot];
            }
            KeReleaseSpinLock(&a->tx_lock, irql);
        }
        if (slot) {
            unsigned eapol = c->tx_eapol[slot];
            s->load.completed = WcnLoadAdd(s->load.completed, 1);
            c->tx_eapol[slot] = 0;
            took = (ULONG)(BootMilliseconds() - sent);
            if (took > c->tx_max_ms) c->tx_max_ms = took;
            c->tx_bad_run = t.ok ? 0 : c->tx_bad_run + 1;
            if (t.ok) ++c->tx_ok;
            else ++c->tx_bad;
            if (eapol) {                 /* ours, not in the statistics of Windows */
                if (eapol == M6Group2) WcnRekeyTxDone(&c->rekey, t.ok);
                else WcnM6TxDone(&c->m6, eapol, t.ok, BootMilliseconds());
                if (++c->tx_eapol_traced <= M6EapolTraceMax)
                    TraceLoggingWrite(WcnTrace, "M6Tx", TraceLoggingUInt32(eapol, "Message"),
                                  TraceLoggingBoolean(t.ok, "Ok"), TraceLoggingUInt8(t.source, "Source"),
                                  TraceLoggingUInt8(t.reason, "Status"), TraceLoggingUInt8(t.tries, "Tries"),
                                  TraceLoggingInt8((INT8)t.ack_rssi, "AckRssi"), TraceLoggingUInt32(took, "TookMs"),
                                  TraceLoggingUInt32(slot, "Slot"));
            } else if (t.ok) {
                InterlockedIncrement64(&a->tx_packets[kind]);
                InterlockedAdd64(&a->tx_bytes[kind], (LONG64)eth_bytes);
            } else {
                InterlockedIncrement64(&a->tx_errors);
            }
        } else if (mec) {
            ++c->tx_mec;
        } else {
            stop = "TxForeignCompletion";
        }
        if (stop || c->tx_compl <= M5cTxTraceMax)
            TraceLoggingWrite(WcnTrace, "M5cTxCompl", TraceLoggingUInt32(c->tx_compl, "Index"),
                              TraceLoggingUInt32(slot, "Slot"), TraceLoggingUInt32(took, "TookMs"),
                              TraceLoggingUInt8(t.source, "Source"), TraceLoggingUInt8(t.reason, "Reason"),
                              TraceLoggingUInt8(t.ok, "Ok"), TraceLoggingHexUInt32(t.cookie, "Cookie"),
                              TraceLoggingHexUInt64(t.paddr, "Dma"),
                              TraceLoggingUInt8(t.tries, "Tries"), TraceLoggingInt8((INT8)t.ack_rssi, "AckRssi"),
                              TraceLoggingUInt16(t.peer_id, "PeerId"), TraceLoggingBinary(entry, 32, "Raw"));
        c->wbm_tail = (c->wbm_tail + r->words) % words;
    }
    if (stop) return stop;
    if (c->wbm_tail != start) {
        KeMemoryBarrier();
        if (!CeWrite(io, r->head + 4, c->wbm_tail)) return "MmioFailed";
    }
    return NULL;
}

/* NULL, or the stop outcome: a frame is in flight for too long. */
static const char *M5cTxStuck(WcnAdapter *a, uint64_t now)
{
    unsigned slot, pending, in_flight;
    uint64_t sent = 0;
    KIRQL irql;
    KeAcquireSpinLock(&a->tx_lock, &irql);
    slot = WcnTxOldest(&a->txq);
    if (slot) sent = a->txq.sent_ms[slot];
    pending = a->txq.pending_count;
    in_flight = a->txq.in_flight;
    KeReleaseSpinLock(&a->tx_lock, irql);
    if (!slot || now < sent + M5cTxStuckMs) return NULL;
    TraceLoggingWrite(WcnTrace, "M5cTxStuck", TraceLoggingUInt32(slot, "Slot"),
                      TraceLoggingUInt32((ULONG)(now - sent), "AgeMs"), TraceLoggingUInt32(pending, "Pending"),
                      TraceLoggingUInt32(in_flight, "InFlight"));
    return "TxStuck";
}

/* The keys are in the card: Windows may send. */
static void TxOpenWindows(WcnAdapter *a)
{
    KIRQL irql;
    KeAcquireSpinLock(&a->tx_lock, &irql);
    a->tx_open = TRUE;
    KeReleaseSpinLock(&a->tx_lock, irql);
}

/* M8-1: detach under tx_lock; NDIS may re-enter Send during completion.
   A rundown reference spans every detached chain until ownership is returned. */
static void TxComplete(WcnAdapter *a, PNET_BUFFER_LIST list)
{
    if (list) NdisMSendNetBufferListsComplete(a->miniport, list,
        KeGetCurrentIrql() == DISPATCH_LEVEL ? NDIS_SEND_COMPLETE_FLAGS_DISPATCH_LEVEL : 0);
}

/* Caller holds tx_lock. Stable compaction also works across the end of the ring. */
static PNET_BUFFER_LIST TxRemove(WcnAdapter *a, BOOLEAN all, PVOID id, NDIS_STATUS status)
{
    WcnTxBacklog *q = &a->backlog;
    PNET_BUFFER_LIST done = NULL, *tail = &done;
    unsigned keep = 0;
    for (unsigned i = 0; i < q->depth; ++i) {
        WcnTxWait entry = q->fifo[(q->head + i) % WcnTxWaitMax];
        PNET_BUFFER_LIST n = entry.list;
        if (!all && NDIS_GET_NET_BUFFER_LIST_CANCEL_ID(n) != id) {
            q->fifo[(q->head + keep++) % WcnTxWaitMax] = entry;
        } else {
            NET_BUFFER_LIST_STATUS(n) = status;
            *tail = n;
            tail = &NET_BUFFER_LIST_NEXT_NBL(n);
        }
    }
    *tail = NULL;
    while (q->depth > keep) q->fifo[(q->head + --q->depth) % WcnTxWaitMax].list = NULL;
    return done;
}

/* Worker, including M7Disconnect. Slots already copied are drained separately. */
static void TxClose(WcnAdapter *a)
{
    PNET_BUFFER_LIST done = NULL;
    KIRQL irql;
    KeAcquireSpinLock(&a->tx_lock, &irql);
    a->tx_open = FALSE;
    if (a->backlog.depth && ExAcquireRundownProtection(&a->tx_run))
        done = TxRemove(a, TRUE, NULL, NDIS_STATUS_REQUEST_ABORTED); /* depth > 0, all detached */
    KeReleaseSpinLock(&a->tx_lock, irql);
    if (done) {
        TxComplete(a, done);
        ExReleaseRundownProtection(&a->tx_run);
    }
}

/* Pause and Halt are serialized by NDIS at PASSIVE_LEVEL. */
static void TxSuspend(WcnAdapter *a, BOOLEAN halt)
{
    PNET_BUFFER_LIST done;
    BOOLEAN active;
    KIRQL irql;
    KeAcquireSpinLock(&a->tx_lock, &irql);
    active = !a->tx_paused;
    a->tx_paused = TRUE;
    if (halt) a->tx_open = FALSE;
    done = TxRemove(a, TRUE, NULL, halt ? NDIS_STATUS_REQUEST_ABORTED : NDIS_STATUS_PAUSED);
    KeReleaseSpinLock(&a->tx_lock, irql);
    TxComplete(a, done);
    if (active) ExWaitForRundownProtectionRelease(&a->tx_run);
}

static void TxDrain(WcnAdapter *a);

/* Entries of the error rings: only looked at, their tail is not moved, so the head is the count. */
static unsigned M5cErrorEntries(const WcnM2 *s, unsigned ring)
{
    return M5cHead(&s->m3b_dma, ring) / DpRings[ring].words;
}

/* M7-4 p.3: the entries REO2SW0 and WBM2SW3 got since the last look, read only: their buffers do not come back and
   the tail is not moved, so the stage still ends at M5cExceptMax / M5cWbmErrMax (a stop). The first M7ErrRawMax of
   each ring go out raw with the ring and the code WcnReoErrDecode reads (masks from tools/reo-constants.ps1);
   PN_CHECK_FAILED and group frames are counted for all. TRUE: an entry of a group frame (the stage stops). */
static BOOLEAN M7ErrRings(const WcnM2 *s, WcnM5c *c)
{
    static const unsigned rings[2] = {M5cRingExcept, M5cRingWbmErr};
    const WcnM3bDma *dma = &s->m3b_dma;
    BOOLEAN group = FALSE;
    for (unsigned n = 0; n < 2; ++n) {
        const WcnDpRingSpec *r = &DpRings[rings[n]];
        uint32_t head = M5cHead(dma, rings[n]);
        unsigned entries = head / r->words;
        if (r->words * 4 != WcnErrEntryBytes || head % r->words || entries >= r->entries || entries < c->err_seen[n]) {
            if (!c->err_bad_head++)          /* nothing is read through it (CLAUDE.md 5) */
                TraceLoggingWrite(WcnTrace, "ReoErrBadHead", TraceLoggingString(n ? "WBM2SW3" : "REO2SW0", "Ring"),
                                  TraceLoggingHexUInt32(head, "Head"), TraceLoggingUInt32(c->err_seen[n], "Seen"));
            continue;
        }
        if (entries == c->err_seen[n]) continue;
        KeMemoryBarrier();                   /* head before the entries */
        for (unsigned i = c->err_seen[n]; i < entries; ++i) {
            const uint8_t *entry = dma->ring_cpu[rings[n]] + (size_t)i * WcnErrEntryBytes;
            WcnReoErr e;
            (void)WcnReoErrDecode(n ? WcnErrRingWbm : WcnErrRingReo, entry, WcnErrEntryBytes, &e);
            c->err_pn_failed[n] += e.pn_check_failed;
            c->err_group[n] += e.group;
            if (e.group) group = TRUE;
            if (c->err_logged[n] >= M7ErrRawMax) continue;
            ++c->err_logged[n];
            TraceLoggingWrite(WcnTrace, "ReoErrRaw", TraceLoggingString(n ? "WBM2SW3" : "REO2SW0", "Ring"),
                              TraceLoggingUInt32(i, "Entry"), TraceLoggingHexUInt32(e.info0, "Info0"),
                              TraceLoggingUInt8(e.error_code, "ErrorCode"), TraceLoggingBoolean(e.reo_code, "ReoCode"),
                              TraceLoggingUInt8(e.push_reason, "PushReason"), TraceLoggingUInt8(e.buffer_type, "BufferType"),
                              TraceLoggingUInt8(e.src_module, "SrcModule"), TraceLoggingUInt8(e.desc_type, "DescType"),
                              TraceLoggingBoolean(e.cc, "Cc"), TraceLoggingHexUInt32(e.mpdu_info0, "MpduInfo0"),
                              TraceLoggingHexUInt32(e.msdu_info0, "MsduInfo0"), TraceLoggingBoolean(e.group, "Group"),
                              TraceLoggingBoolean(e.group_qwz, "GroupQwz"), TraceLoggingBoolean(e.group_ath12k, "GroupAth12k"),
                              TraceLoggingBoolean(e.pn_check_failed, "PnCheckFailed"),
                              TraceLoggingUInt32(c->err_pn_failed[0] + c->err_pn_failed[1], "PnCheckFailedTotal"),
                              TraceLoggingUInt32((ULONG)(BootMilliseconds() - c->up_ms), "UpMs"),
                              TraceLoggingBinary(entry, WcnErrEntryBytes, "Raw32"));
        }
        c->err_seen[n] = entries;
    }
    return group;
}

static ULONG CurrentFilter(WcnAdapter *a)
{
    KIRQL irql;
    ULONG filter;
    KeAcquireSpinLock(&a->oid_lock, &irql);
    filter = a->filter;
    KeReleaseSpinLock(&a->oid_lock, irql);
    return filter;
}

/* Cumulative from the first DP traffic, minute clock starts at AUTHORIZE.
   Issued = buffers consumed via REO. Returned = those posted back to refill. */
static void M7LoadTrace(WcnAdapter *a, const WcnM2 *s, const WcnM5c *c, const WcnM4dState *d, unsigned sys_err, BOOLEAN final)
{
    const WcnLoad *l = &s->load;
    uint64_t start = c->m6.keys_ms ? c->m6.keys_ms : c->up_ms;
    KIRQL irql;
    uint64_t queued, wait_ms, reserve, full, oversize;
    unsigned maximum, depth;
    KeAcquireSpinLock(&a->tx_lock, &irql);
    queued = a->backlog.queued;
    maximum = a->backlog.maximum;
    depth = a->backlog.depth;
    wait_ms = a->backlog.wait_max_ms;
    reserve = a->backlog.reserve_used;
    full = a->backlog.full;
    oversize = a->backlog.oversize;
    KeReleaseSpinLock(&a->tx_lock, irql);
    TraceLoggingWrite(WcnTrace, "M7Load",
                      TraceLoggingUInt64(queued, "TxQueued"),
                      TraceLoggingUInt32(maximum, "TxQueueMax"),
                      TraceLoggingUInt32(depth, "TxQueueDepth"),
                      TraceLoggingUInt64(wait_ms, "TxQueueWaitMaxMs"),
                      TraceLoggingInt64(a->tx_no_slot, "TxNoSlot"),
                      TraceLoggingUInt64(reserve, "TxReserveUsed"),
                      TraceLoggingUInt64(full, "TxQueueFull"),
                      TraceLoggingUInt64(oversize, "TxOversize"),
                      TraceLoggingInt64(a->tx_discards, "TxDiscards"),
                      TraceLoggingBoolean(final, "Final"),
                      TraceLoggingUInt64(BootMilliseconds() - start, "ElapsedMs"),
                      TraceLoggingUInt64(l->rx_mpdu, "RxMpdu"),
                      TraceLoggingUInt64(l->rx_bytes, "RxBytes"),
                      TraceLoggingUInt64(l->tx_mpdu, "TxMpdu"),
                      TraceLoggingUInt64(l->tx_bytes, "TxBytes"),
                      TraceLoggingUInt64(WcnRefillBuffers, "RefillInitial"),
                      TraceLoggingUInt64(l->issued, "RefillIssued"),
                      TraceLoggingUInt64(l->returned, "RefillReturned"),
                      TraceLoggingUInt64(l->shortage, "RefillShortage"),
                      TraceLoggingUInt64(d->ce2_max, "Ce2Max"),
                      TraceLoggingUInt64(l->tcl_max, "TclMax"),
                      TraceLoggingUInt64(l->tcl_bad, "TclBadPointer"),
                      TraceLoggingUInt64(l->credit_min, "WmiMin"),
                      TraceLoggingUInt64(l->credit_seen, "WmiCreditSeen"),
                      TraceLoggingUInt64(l->long_waits, "WmiWaitOver1s"),
                      TraceLoggingUInt64(l->tx_mpdu, "TxSent"),
                      TraceLoggingUInt64(l->completed, "WbmCompleted"),
                      TraceLoggingUInt64(c->tx_bad, "TxBad"),
                      TraceLoggingUInt64(c->drop_replay, "DropReplay"),
                      TraceLoggingUInt64(c->pn_dropped, "PnDropped"),
                      TraceLoggingUInt64(c->pn.count[0][WcnPnOk], "PnOkUnicast"),
                      TraceLoggingUInt64(c->pn.count[1][WcnPnOk], "PnOkGroup"),
                      TraceLoggingUInt64(c->pn.count[0][WcnPnCandidate], "PnCandidates"),
                      TraceLoggingUInt64((uint64_t)c->err_pn_failed[0] + c->err_pn_failed[1], "PnCheckFailed"),
                      TraceLoggingUInt64(c->err_seen[0], "ReoErrors"),
                      TraceLoggingUInt64(c->err_seen[1], "WbmErrors"),
                      TraceLoggingUInt64(c->push_errors, "ReoPushErrors"),
                      TraceLoggingUInt64(c->err_bad_head, "ReoBadHead"),
                      TraceLoggingUInt64(c->rekey.installed, "RekeyInstalled"),
                      TraceLoggingUInt64(c->rekey.answered, "RekeyAnswered"),
                      TraceLoggingUInt64((uint64_t)sys_err + s->load_sys_err, "SysErr"),
                      TraceLoggingUInt64((uint64_t)c->pn.count[0][WcnPnReplay] + c->pn.count[1][WcnPnReplay], "PnDropReplay"),
                      TraceLoggingUInt64((uint64_t)c->pn.count[0][WcnPnNoKey] + c->pn.count[1][WcnPnNoKey], "PnDropNoKey"),
                      TraceLoggingUInt64((uint64_t)c->pn.count[0][WcnPnFormat] + c->pn.count[1][WcnPnFormat], "PnDropFormat"),
                      TraceLoggingUInt64((uint64_t)c->pn.count[0][WcnPnOff] + c->pn.count[1][WcnPnOff], "PnDropOff"));
}

static void M5cCountTrace(WcnAdapter *a, const WcnM2 *s, const WcnM5c *c, const WcnM4dState *d, unsigned sys_err)
{
    TraceLoggingWrite(WcnTrace, "M5cCount",
                      TraceLoggingUInt32((ULONG)(BootMilliseconds() - c->up_ms), "UpMs"),
                      TraceLoggingUInt32(c->entries, "Entries"), TraceLoggingUInt32(c->indicated, "Indicated"),
                      TraceLoggingUInt32(c->kind[WcnRxDataFromAp], "DataFromAp"),
                      TraceLoggingUInt32(M5cErrors(c), "RxErrors"), TraceLoggingUInt32(d->rx_errors, "MgmtRxErrors"),
                      TraceLoggingUInt32(d->deauths, "Deauths"), TraceLoggingUInt32(sys_err, "SysErrEvents"),
                      TraceLoggingUInt32(c->refilled, "Refilled"), TraceLoggingUInt32(c->refill_failed, "RefillFailed"),
                      TraceLoggingUInt32(c->eth[WcnEthEcho], "EchoDropped"),
                      TraceLoggingUInt32(c->eth[WcnEthNotData], "EthNotData"),
                      TraceLoggingUInt32(c->eth[WcnEthHeaderBad], "EthHeaderBad"),
                      TraceLoggingUInt32(c->eth[WcnEthProtected], "EthProtected"),
                      TraceLoggingUInt32(c->eth[WcnEthNoSnap], "EthNoSnap"),
                      TraceLoggingUInt32(c->eth[WcnEthTooLong], "EthTooLong"),
                      TraceLoggingUInt32(c->eth[WcnEthOpen], "EthOpen"),
                      TraceLoggingUInt32(c->eth[WcnEthUnknown], "EthUnknown"),
                      TraceLoggingUInt32(c->decrypt[WcnRxDecryptOk], "Decrypted"),
                      TraceLoggingUInt32(c->m6.group_up, "GroupUp"), TraceLoggingUInt32(c->m6.unicast_up, "UnicastUp"),
                      TraceLoggingInt32(c->m6.key, "KeyStep"),
                      TraceLoggingUInt32(c->eapol, "Eapol"), TraceLoggingUInt32(c->m6.m1, "EapolM1"),
                      TraceLoggingUInt32(c->filtered, "Filtered"), TraceLoggingUInt32(c->paused, "Paused"),
                      TraceLoggingUInt32(c->no_buffer, "NoBuffer"),
                      TraceLoggingInt64(a->rx_packets[WcnEthUnicast], "Unicast"),
                      TraceLoggingInt64(a->rx_packets[WcnEthMulticast], "Multicast"),
                      TraceLoggingInt64(a->rx_packets[WcnEthBroadcast], "Broadcast"),
                      TraceLoggingInt64(a->tx_discards, "TxDiscards"), TraceLoggingInt64(a->tx_errors, "TxErrors"),
                      TraceLoggingUInt32(c->tx_sent, "TxSent"), TraceLoggingUInt32(c->tx_compl, "TxCompletions"),
                      TraceLoggingUInt32(c->tx_ok, "TxOk"), TraceLoggingUInt32(c->tx_bad, "TxBad"),
                      TraceLoggingUInt32(c->tx_mec, "TxMec"), TraceLoggingInt64(a->tx_no_slot, "TxNoSlot"),
                      TraceLoggingUInt32(a->txq.in_flight, "TxInFlight"), TraceLoggingUInt32(c->tx_max_ms, "TxMaxMs"),
                      TraceLoggingHexUInt32(CurrentFilter(a), "PacketFilter"),
                      TraceLoggingUInt32(a->multicast_count, "MulticastCount"),
                      TraceLoggingUInt32(M5cErrorEntries(s, M5cRingExcept), "ReoExceptions"),
                      TraceLoggingUInt32(M5cErrorEntries(s, M5cRingWbmErr), "WbmErrors"),
                      TraceLoggingUInt32(d->after_up, "EventsAfterUp"),
                      TraceLoggingUInt32(d->gap_max_ms, "PollGapMaxMs"));
}

static void M5cStopTrace(WcnAdapter *a, const char *outcome, const WcnM2 *s, const WcnM5c *c, const WcnM4dState *d,
                         unsigned sys_err)
{
    const WcnM3bDma *dma = &s->m3b_dma;
    static const unsigned extra[2] = {M5cRingExcept, M5cRingWbmErr};
    unsigned errors = M5cErrors(c);
    M7LoadTrace(a, s, c, d, sys_err, TRUE);
    M5cCountTrace(a, s, c, d, sys_err);
    for (unsigned n = 0; n < M5cRingCount; ++n)
        TraceLoggingWrite(WcnTrace, "M5cRing", TraceLoggingUInt32(n + 1, "ReoRing"),
                          TraceLoggingHexUInt32(M5cHead(dma, M5cRingFirst + n), "Head"),
                          TraceLoggingHexUInt32(c->tail[n], "Tail"));
    /* error rings: only looked at, their tail is not moved */
    for (unsigned n = 0; n < 2; ++n) {
        TraceLoggingWrite(WcnTrace, "M5cErrorRing", TraceLoggingString(n ? "WBM2SW3" : "REO2SW0", "Ring"),
                          TraceLoggingUInt32(M5cErrorEntries(s, extra[n]), "Entries"),
                          TraceLoggingBinary(dma->ring_cpu[extra[n]], 8 * WcnReoEntryBytes, "First8"));
    }
    TraceLoggingWrite(WcnTrace, "M5cStop", TraceLoggingString(outcome, "Outcome"),
                      /* the stage has no end of its own: only a stop by Windows is a success */
                      TraceLoggingBoolean(!errors && !c->refill_failed && !d->rx_errors && !d->deauths && !sys_err &&
                                          !strcmp(outcome, "Cancelled"), "Success"),
                      TraceLoggingUInt32(c->refilled, "Refilled"), TraceLoggingUInt32(c->refill_failed, "RefillFailed"),
                      TraceLoggingUInt32(c->kind[WcnRxDataFromAp], "DataFromAp"),
                      TraceLoggingUInt32(errors, "RxErrors"), TraceLoggingUInt32(d->rx_errors, "MgmtRxErrors"),
                      TraceLoggingUInt32(d->deauths, "Deauths"), TraceLoggingUInt16(d->deauth.reason, "DeauthReason"),
                      TraceLoggingUInt32(c->entries, "Entries"),
                      TraceLoggingUInt32(c->kind[WcnRxDataOther], "DataOther"),
                      TraceLoggingUInt32(c->kind[WcnRxNull], "Null"), TraceLoggingUInt32(c->kind[WcnRxNotData], "NotData"),
                      TraceLoggingUInt32(c->kind[WcnRxInternal], "Internal"),
                      TraceLoggingUInt32(c->kind[WcnRxForeign], "Foreign"),
                      TraceLoggingUInt32(c->kind[WcnRxNotDone], "NotDone"),
                      TraceLoggingUInt32(c->kind[WcnRxBadLength], "BadLength"),
                      TraceLoggingUInt32(c->kind[WcnRxDescError], "DescError"),
                      TraceLoggingUInt32(c->kind[WcnRxBadDecap], "BadDecap"),
                      TraceLoggingUInt32(c->kind[WcnRxMismatch], "Mismatch"),
                      TraceLoggingUInt32(c->push_errors, "PushErrors"),
                      TraceLoggingUInt32(c->continuations, "Continuations"),
                      TraceLoggingUInt32(c->ethertype_arp, "Arp"), TraceLoggingUInt32(c->ethertype_ipv4, "Ipv4"),
                      TraceLoggingUInt32(c->ethertype_ipv6, "Ipv6"), TraceLoggingUInt32(c->ethertype_eapol, "Eapol"),
                      TraceLoggingUInt32(c->m6.m1, "EapolM1"),
                      TraceLoggingUInt32(c->ethertype_other, "OtherEthertype"),
                      TraceLoggingUInt32(sys_err, "SysErrEvents"),
                      /* M7-1: REO rings 20/21 observed, Block Ack frames of the AP (MGMT_RX / data ring) */
                      TraceLoggingUInt32(dma->reo_probes, "ReoProbes"), TraceLoggingUInt32(dma->reo_nonzero, "ReoNonZero"),
                      TraceLoggingUInt32(dma->reo_turns * DpRings[M7RingReoStatus].entries + dma->reo_status_seen, "ReoStatuses"),
                      TraceLoggingUInt32(dma->reo_unexpected, "ReoUnexpected"),
                      TraceLoggingUInt32(dma->reo_hp_bad, "ReoHpBad"),
                      TraceLoggingUInt32(dma->reo_pending.count, "ReoPending"),
                      /* M7-2: the one GET_QUEUE_STATS of TID 0 and our count of the same queue */
                      TraceLoggingUInt32(dma->reo_not_expected, "ReoNotExpected"),
                      TraceLoggingString(dma->reo_cmd_result ? dma->reo_cmd_result : "", "ReoCmd"),
                      TraceLoggingUInt32(dma->reo_cmd_ms, "ReoCmdMs"), TraceLoggingBoolean(dma->reo_qs_ok, "ReoQsOk"),
                      TraceLoggingUInt32(dma->reo_qs_mpdu, "ReoQsNumMpdu"), TraceLoggingUInt32(dma->reo_qs_msdu, "ReoQsNumMsdu"),
                      /* M7-4: PN check of REO on TID 0..15, stats of TID 0 and 16 */
                      TraceLoggingString(dma->reo_pn_result ? dma->reo_pn_result : "", "ReoPn"),
                      TraceLoggingUInt32(dma->reo_pn_ok, "ReoPnSuccess"), TraceLoggingUInt32(dma->reo_pn_us, "ReoPnUs"),
                      TraceLoggingUInt32(dma->reo_qs_count, "ReoQsSuccess"),
                      TraceLoggingUInt64(dma->reo_qs_pn[0], "ReoQsPnTid0"), TraceLoggingUInt64(dma->reo_qs_pn[1], "ReoQsPnTid16"),
                      TraceLoggingUInt32(c->err_pn_failed[0] + c->err_pn_failed[1], "PnCheckFailed"),
                      TraceLoggingUInt32(c->err_group[0] + c->err_group[1], "ErrGroup"),
                      TraceLoggingUInt32(c->err_seen[0], "ErrSeenReo"), TraceLoggingUInt32(c->err_seen[1], "ErrSeenWbm"),
                      TraceLoggingUInt32(c->err_bad_head, "ErrBadHead"),
                      TraceLoggingString(s->ba.result ? s->ba.result : "", "BaResult"),
                      TraceLoggingUInt32(s->ba.accepted, "BaAccepted"), TraceLoggingUInt32(s->ba.resp_acked, "AddbaRespAcked"),
                      TraceLoggingUInt32(c->tid0_mpdu, "RxTid0Mpdu"), TraceLoggingUInt32(c->tid0_msdu, "RxTid0Msdu"),
                      TraceLoggingUInt32(c->tid0_group, "RxTid0Group"), TraceLoggingUInt32(c->tid0_null, "RxTid0QosNull"),
                      TraceLoggingUInt32(c->nonqos, "RxNonQos"),
                      TraceLoggingUInt32(s->ba.kind[M7BaPathMgmt][WcnBaAddbaReq], "AddbaReqMgmt"),
                      TraceLoggingUInt32(s->ba.kind[M7BaPathData][WcnBaAddbaReq], "AddbaReqData"),
                      TraceLoggingUInt32(s->ba.kind[M7BaPathMgmt][WcnBaDelba] + s->ba.kind[M7BaPathData][WcnBaDelba],
                                         "Delba"),
                      TraceLoggingUInt32(s->ba.kind[M7BaPathMgmt][WcnBaAddbaResp] +
                                         s->ba.kind[M7BaPathData][WcnBaAddbaResp], "AddbaResp"),
                      TraceLoggingUInt32(s->ba.kind[M7BaPathMgmt][WcnBaOtherAction] + s->ba.kind[M7BaPathData][WcnBaOtherAction] +
                                         s->ba.kind[M7BaPathMgmt][WcnBaShort] + s->ba.kind[M7BaPathData][WcnBaShort] +
                                         s->ba.kind[M7BaPathMgmt][WcnBaProtected] + s->ba.kind[M7BaPathData][WcnBaProtected],
                                         "BaRaw"),
                      TraceLoggingUInt32(s->ba.not_data_raw, "RxNotDataRaw"));
    /* M7-5: the Block Ack sessions of the stage */
    TraceLoggingWrite(WcnTrace, "M7BaStop", TraceLoggingString(s->ba.result ? s->ba.result : "", "Result"),
                      TraceLoggingUInt32(s->ba.accepted, "Accepted"), TraceLoggingUInt32(s->ba.resp_sent, "RespSent"),
                      TraceLoggingUInt32(s->ba.refused, "RefusedDelayed"), TraceLoggingUInt32(s->ba.rx_bad, "RxBad"),
                      TraceLoggingUInt32(s->ba.resp_acked, "RespAcked"), TraceLoggingUInt32(s->ba.repeats, "Repeats"),
                      TraceLoggingUInt32(s->ba.delba_rx, "DelbaRx"), TraceLoggingUInt32(s->ba.delba_ignored, "DelbaIgnored"),
                      TraceLoggingUInt32(s->ba.closed, "Closed"), TraceLoggingUInt32(s->ba.reo_failed, "ReoFailed"),
                      TraceLoggingUInt32(s->ba.before_auth, "AddbaBeforeAuth"), TraceLoggingUInt32(s->ba.overflow, "Overflow"),
                      TraceLoggingUInt32(s->ba.queued, "LeftQueued"), TraceLoggingHexUInt16(s->ba.active_mask, "ActiveMask"),
                      TraceLoggingUInt16(s->ba.tid[0].window, "Tid0Window"), TraceLoggingUInt16(s->ba.tid[0].ssn, "Tid0Ssn"),
                      TraceLoggingUInt16(s->ba.tid[0].timeout, "Tid0Timeout"),
                      TraceLoggingUInt32(s->ba.tid[0].active ? (ULONG)(BootMilliseconds() - s->ba.tid[0].start_ms) : 0,
                                         "Tid0ActiveMs"));
}

/* M6 step 5a: a key is in the card, its numbers start at Key RSC (PTK: 0). Only a key that is the one we sent. */
static void M6PnKey(WcnM5c *c, const WcnM2 *s, const WcnM4dState *d)
{
    const WcnInstallKeyDone *k = &d->key_done;
    BOOLEAN pairwise = k->flags == WcnWmiKeyPairwise;
    BOOLEAN ours = !d->key_bad && k->status == 0 && RtlEqualMemory(k->mac, d->peer_mac, 6) &&
                   (pairwise ? k->idx == 0 : k->flags == WcnWmiKeyGroup && k->idx == s->wpa.gtk_index && k->idx != 0);
    if (ours) WcnPnKey(&c->pn, k->idx, pairwise ? NULL : s->wpa.gtk_rsc);
    TraceLoggingWrite(WcnTrace, "M6PnKey", TraceLoggingUInt32(k->idx, "KeyIndex"), TraceLoggingBoolean(ours, "Taken"),
                      TraceLoggingBinary(pairwise ? (const uint8_t *)"\0\0\0\0\0" : s->wpa.gtk_rsc, WcnPnBytes, "Rsc"));
}

/* M6 step 5b: the answer to the INSTALL_KEY of a new GTK. Checked as M6PnKey does; WcnRekeyKeyDone puts the RSC of
   group message 1 into the replay check and wipes wpa.gtk. Logged: index, status, RSC, never the key. */
static void M6RekeyKey(WcnM5c *c, WcnM2 *s, const WcnM4dState *d, uint64_t now)
{
    const WcnInstallKeyDone *k = &d->key_done;
    BOOLEAN ours = !d->key_bad && RtlEqualMemory(k->mac, d->peer_mac, 6) && k->flags == WcnWmiKeyGroup &&
                   k->idx == c->rekey.index && k->idx != 0;
    c->rekey_key_sent = FALSE;
    if (!ours) c->rekey.failed = "RekeyKeyOther";
    else WcnRekeyKeyDone(&c->rekey, &s->wpa, &c->pn, k->status, now);
    if (!c->rekey.failed) {
        c->rekey_pn_wait = TRUE;
        WcnM6GroupKeyed(&c->m6, now);  /* 0.7.0.64 (CR10): the window of the GTK change is closed */
    }
    TraceLoggingWrite(WcnTrace, "M6RekeyKey", TraceLoggingUInt32(c->rekey.installed, "Installed"),
                      TraceLoggingUInt32((ULONG)(now - c->up_ms), "UpMs"),
                      TraceLoggingUInt32((ULONG)(now - c->rekey_key_ms), "AfterSendMs"),
                      TraceLoggingUInt32(k->idx, "KeyIndex"), TraceLoggingHexUInt32(k->flags, "KeyFlags"),
                      TraceLoggingUInt32(k->status, "Status"), TraceLoggingBoolean(ours, "Ours"),
                      TraceLoggingBinary(s->wpa.gtk_rsc, WcnPnBytes, "Rsc"),
                      TraceLoggingString(c->rekey.failed ? c->rekey.failed : "", "Failed"));
}

static void M6StopTrace(const char *outcome, const WcnM5c *c, const WcnM4dState *d, unsigned sys_err)
{
    const WcnM6 *m = &c->m6;
    uint64_t now = BootMilliseconds();
    TraceLoggingWrite(WcnTrace, "M6Stop", TraceLoggingString(outcome, "Outcome"),
                      TraceLoggingBoolean(!strcmp(outcome, "KeysOk") && !sys_err, "Success"),
                      TraceLoggingUInt32((ULONG)(now - m->up_ms), "UpMs"),
                      TraceLoggingUInt32(m->m1, "M1"), TraceLoggingUInt32(m->m1_refused, "M1Refused"),
                      TraceLoggingUInt32(m->m2_sent, "M2Sent"), TraceLoggingUInt32(d->key_wait.foreign, "KeyEventsForeign"),
                      TraceLoggingUInt32(m->m2_ok, "M2TxOk"), TraceLoggingUInt32(m->m2_bad, "M2TxBad"),
                      TraceLoggingUInt32(m->m3, "M3"), TraceLoggingUInt32(m->m3_good, "M3Accepted"),
                      TraceLoggingUInt32(m->m4_sent, "M4Sent"), TraceLoggingUInt32(m->m4_ok, "M4TxOk"),
                      TraceLoggingUInt32(m->m4_bad, "M4TxBad"),
                      TraceLoggingInt32(m->key, "KeyStep"), TraceLoggingUInt32(m->group1, "Group1"),
                      TraceLoggingUInt32(m->keys_ms ? (ULONG)(m->keys_ms - m->m4_ms) : 0, "KeysAfterM4Ms"),
                      TraceLoggingUInt32(m->keys_ms ? (ULONG)(now - m->keys_ms) : 0, "LinkUpMs"),
                      TraceLoggingUInt32(m->group_up, "GroupUp"), TraceLoggingUInt32(m->unicast_up, "UnicastUp"),
                      TraceLoggingUInt32(c->decrypt[0], "Decrypt0"), TraceLoggingUInt32(c->decrypt[1], "Decrypt1"),
                      TraceLoggingUInt32(c->decrypt[2], "Decrypt2"), TraceLoggingUInt32(c->decrypt[3], "Decrypt3"),
                      TraceLoggingUInt32(c->decrypt[4], "Decrypt4"), TraceLoggingUInt32(c->decrypt[5], "Decrypt5"),
                      TraceLoggingUInt32(c->eth[WcnEthOpen], "OpenDropped"),
                      TraceLoggingUInt32(c->eth[WcnEthProtected], "ProtectedDropped"),
                      TraceLoggingUInt32(c->drop_replay, "DropReplay"),
                      TraceLoggingUInt32(c->pn_dropped, "PnDropped"),
                      TraceLoggingUInt32(c->pn.count[0][WcnPnReplay], "PnReplayUnicastNonQos"),
                      TraceLoggingUInt32(c->pn.count[0][WcnPnNoKey] + c->pn.count[1][WcnPnNoKey], "PnDropNoKey"),
                      TraceLoggingUInt32(c->pn.count[0][WcnPnFormat] + c->pn.count[1][WcnPnFormat], "PnDropFormat"),
                      TraceLoggingUInt32(c->pn.count[0][WcnPnOff] + c->pn.count[1][WcnPnOff], "PnDropOff"),
                      TraceLoggingUInt32(c->pn.count[0][WcnPnOk], "PnOkUnicast"),
                      TraceLoggingUInt32(c->pn.count[1][WcnPnOk], "PnOkGroup"),
                      TraceLoggingUInt32(c->pn.count[0][WcnPnCandidate], "PnCandidates"),
                      TraceLoggingUInt32(c->pn_cand_retry, "PnCandRetry"),
                      TraceLoggingUInt32(c->pn_cand_ring, "PnCandOtherRing"),
                      TraceLoggingUInt32(c->pn_cand_unexplained, "PnCandUnexplained"),
                      TraceLoggingUInt32(c->rekey_g1, "RekeyGroup1"), TraceLoggingUInt32(c->rekey.taken, "RekeyTaken"),
                      TraceLoggingUInt32(c->rekey.repeated, "RekeyRepeated"),
                      TraceLoggingUInt32(c->rekey.installed, "RekeyInstalled"),
                      TraceLoggingUInt32(c->rekey.answered, "RekeyAnswered"),
                      TraceLoggingUInt32(c->rekey.unanswered, "RekeyUnanswered"),
                      TraceLoggingUInt32(c->rekey.busy, "RekeyBusy"), TraceLoggingUInt32(c->rekey.plain, "RekeyPlain"),
                      TraceLoggingUInt32(c->rekey_other, "RekeyOther"), TraceLoggingUInt32(c->rekey.index, "RekeyKeyId"),
                      TraceLoggingUInt32(c->rekey_pn_seen, "RekeyPnSeen"),
                      TraceLoggingString(c->rekey.failed ? c->rekey.failed : "", "RekeyFailed"),
                      TraceLoggingUInt64(WcnPnLast(&c->pn, 0), "PnLastPtk"),
                      TraceLoggingUInt64(WcnPnLast(&c->pn, 1), "PnLastGtk1"),
                      TraceLoggingUInt64(WcnPnLast(&c->pn, 2), "PnLastGtk2"),
                      TraceLoggingUInt32(d->deauths, "Deauths"), TraceLoggingUInt16(d->deauth.reason, "DeauthReason"),
                      TraceLoggingUInt32(sys_err, "SysErrEvents"));
}

/* M7 D5b R0 (build/m7-d5b-plan.md): reads only, after the link went down. Nothing is written to the card except the
   window selector 0x310C, which CeAccess sets for every register above 0x80000, as M5cDiag does just before.
   0x1F8060C (WLAON_SOC_RESET_CAUSE) is cleared by a read: not read. A read of 0xFFFFFFFF fails (CeMmioLost). */
static void M7R0(WcnCeMmio *io)
{
    static const struct { uint32_t address; const char *name; } regs[] = {
        {0x2C, "MHI_BHIE_OFFSET"}, {0x38, "MHICTRL"}, {0x48, "MHISTATUS"}, {0x3008, "PCIE_SOC_GLOBAL_RESET"},
        {0x1F80500, "PCIE_Q6_COOKIE_ADDR"}, {0x1F80504, "WLAON_WARM_SW_ENTRY"}
    };
    uint32_t bhie = 0;
    unsigned failed = 0;
    for (unsigned i = 0; i < ARRAYSIZE(regs); ++i) {
        uint32_t value = 0;
        BOOLEAN ok = CeAccess(io, regs[i].address, &value, FALSE);
        failed += !ok;
        if (i == 0) bhie = value;
        TraceLoggingWrite(WcnTrace, "M7R0Reg", TraceLoggingString(regs[i].name, "Register"),
                          TraceLoggingHexUInt32(regs[i].address, "Address"), TraceLoggingBoolean(ok, "Read"),
                          TraceLoggingHexUInt32(value, "Value"));
    }
    TraceLoggingWrite(WcnTrace, "M7R0", TraceLoggingUInt32(failed, "Failed"), TraceLoggingHexUInt32(bhie, "BhieOffset"),
                      TraceLoggingBoolean(bhie == M7R0BhieOffset, "BhieAsExpected"));
}

/* M7-6, D5b R1 (build/m7-d5b-plan.md steps 1, 3-5): the order is in d5b_r1.c (model test tests/r1.c); here are its
   operations on the card. Register access as everywhere (CeAccess: 0xFFFFFFFF fails), doorbells as M1Doorbell. */
enum { M7R1QuietMs = 10000, M7R1SampleMs = 100, M7R1RegAtMs = 5000, M7R1Regions = 5, M7R1RawQmi = 4,
       M7R1CommandDb = 0x70 /* the command doorbell of M1StartChannel */,
       M7R1Ch21Raw = 64,                /* M7-7 p.4: raw bytes of a channel 21 packet in M7R1Ch21 */
       M7PingWindowAtMs = 120000        /* M7-7 p.3: the control window starts 120 s after AUTHORIZE (ping runs) */ };
typedef struct {
    WcnCeMmio *io; WcnHostController *host; WcnM2 *s; unsigned qmi_ctrl, qmi_other;
    WcnHost cursor;                     /* M7-7, R2: private cursor of the control ring (nothing consumed) */
} WcnR1Ctx;

static int R1Read(void *c, uint32_t address, uint32_t *value)
{
    return CeAccess(((WcnR1Ctx *)c)->io, address, value, FALSE);
}
static int R1ReadEe(void *c, uint32_t *value)
{
    WcnBootMmio *m = &((WcnR1Ctx *)c)->io->adapter->bar.registers;
    *value = UINT32_MAX;
    return m->io.read(m, WcnBhi, WcnBhiExecEnv, value) && *value != UINT32_MAX;
}
static int R1Write(void *c, uint32_t address, uint32_t value) { return CeWrite(((WcnR1Ctx *)c)->io, address, value); }
static void R1Doorbell(void *c, uint32_t offset, uint64_t value)
{
    M1Doorbell(&((WcnR1Ctx *)c)->io->adapter->bar.registers, offset, value);
}
static void R1Quiesce(void *c) { InterlockedExchange(&((WcnR1Ctx *)c)->io->adapter->quiescing, 1); }
static WcnResult R1Poll(void *c, unsigned ring, WcnEvent *e)
{
    WcnR1Ctx *x = c;
    return WcnPollHostEvent(x->host, &x->io->adapter->bar.registers, ring, e);
}
static uint64_t R1Now(void *c) { UNREFERENCED_PARAMETER(c); return BootMilliseconds(); }
static void R1Wait(void *c, unsigned ms)
{
    LARGE_INTEGER delay;
    UNREFERENCED_PARAMETER(c);
    delay.QuadPart = -10000LL * ms;
    KeDelayExecutionThread(KernelMode, FALSE, &delay);
}

static void R1Event(const char *what, unsigned ring, unsigned index, const WcnEvent *e)
{
    TraceLoggingWrite(WcnTrace, "M7R1Event", TraceLoggingString(what, "What"), TraceLoggingUInt32(ring, "Ring"),
                      TraceLoggingUInt32(index, "Index"), TraceLoggingHexUInt64(e->pointer, "Pointer"),
                      TraceLoggingHexUInt32(e->data, "Data"), TraceLoggingHexUInt32(e->control, "Control"),
                      TraceLoggingUInt8((uint8_t)(e->control >> 16), "Type"), TraceLoggingUInt8((uint8_t)(e->data >> 24), "Code"));
}

/* M7-7 p.4: every channel 21 packet from WLAN_MODE OFF on: up to 64 bytes raw and the QRTR header (the whole
   packet is in IpcrPacket too when it came through R1QmiOff) */
static void R1Ch21(const char *where, unsigned slot, const uint8_t *rx, unsigned length)
{
    WcnQrtrPacket p = {0};
    BOOLEAN decoded = WcnDecodeQrtr(rx, length, &p) != 0;
    UINT16 raw = (UINT16)(length < M7R1Ch21Raw ? length : M7R1Ch21Raw);
    TraceLoggingWrite(WcnTrace, "M7R1Ch21", TraceLoggingString(where, "Where"), TraceLoggingUInt32(slot, "Slot"),
                      TraceLoggingUInt32(length, "Bytes"), TraceLoggingBinary(rx, raw, "Raw"),
                      TraceLoggingBoolean(decoded, "Qrtr"), TraceLoggingUInt32(p.type, "Type"),
                      TraceLoggingUInt32(p.node, "Node"), TraceLoggingUInt32(p.port, "Port"),
                      TraceLoggingUInt32(p.dst_node, "DstNode"), TraceLoggingUInt32(p.dst_port, "DstPort"),
                      TraceLoggingBoolean((BOOLEAN)(p.confirm != 0), "Confirm"), TraceLoggingUInt32((ULONG)p.size, "Size"));
}

/* M7-7: a ring 1 event R1 read out: a channel 21 transfer gives its IPCR buffer to R1Ch21 */
static void R1Data(void *c, const WcnEvent *e)
{
    WcnR1Ctx *x = c;
    WcnIpcr *ipcr = x->s->ipcr;
    unsigned slot, length;
    if (!ipcr || (e->control >> 24) != WcnIpcrRx) return;
    if (WcnIpcrTransferDone(e, WcnIpcrRx, (uint64_t)ipcr->ring[1].logical.QuadPart, ipcr->rx_done, IpcrRxSlots,
                            IpcrRxBytes, &slot, &length) != WcnOk) {
        R1Event("DrainBadRx", 1, 0, e);
        return;
    }
    ++ipcr->rx_done;
    R1Ch21("Drain", slot, (const uint8_t *)ipcr->rx.cpu + slot * IpcrRxBytes, length);
}

static WcnResult R2Peek(void *c, WcnEvent *e) { return WcnReadPendingHostEvent(&((WcnR1Ctx *)c)->cursor, 0, e); }
/* M7-7 p.3: the M3 request is the last write: the gate closes right after it, whether the write went or not */
static int R2Write(void *c, uint32_t address, uint32_t value)
{
    int ok = CeWrite(((WcnR1Ctx *)c)->io, address, value);
    InterlockedExchange(&((WcnR1Ctx *)c)->io->adapter->bar.registers.frozen, 1);
    return ok;
}

/* M7-7: writes refused after the M3 request, per site (expected 0 everywhere); M7-8: AllowedR3 = the passes R3 used (2) */
static void M7R2Gate(WcnAdapter *a, const char *point)
{
    LONG total = 0;
    for (unsigned i = 0; i < WcnMmioSites; ++i) total += a->bar.registers.blocked[i];
    TraceLoggingWrite(WcnTrace, "M7R2Gate", TraceLoggingString(point, "Point"),
                      TraceLoggingBoolean(a->bar.registers.frozen != 0, "Frozen"), TraceLoggingLong(total, "BlockedAfterM3"),
                      TraceLoggingLong(a->bar.registers.allowed[WcnMmioSiteCeWrite] + a->bar.registers.allowed[WcnMmioSiteBoot], "AllowedR3"),
                      /* M7-9: all passes of R3 + R4 (2 + 8, or 2 + 10 with the MHI RESET on SYSERR) */
                      TraceLoggingLong(a->bar.registers.allowed[WcnMmioSiteCeWrite] + a->bar.registers.allowed[WcnMmioSiteBoot] +
                                       a->bar.registers.allowed[WcnMmioSiteCeWindow], "Allowed"),
                      TraceLoggingLong(a->bar.registers.allowed[WcnMmioSiteCeWindow], "AllowedCeWindow"),
                      TraceLoggingBoolean(a->bar.registers.sealed != 0, "Sealed"),
                      TraceLoggingLong(a->bar.registers.blocked[WcnMmioSiteBoot], "Boot"),
                      TraceLoggingLong(a->bar.registers.blocked[WcnMmioSiteHostDoorbell], "HostDoorbell"),
                      TraceLoggingLong(a->bar.registers.blocked[WcnMmioSiteM1Doorbell], "M1Doorbell"),
                      TraceLoggingLong(a->bar.registers.blocked[WcnMmioSiteCeWindow], "CeWindow"),
                      TraceLoggingLong(a->bar.registers.blocked[WcnMmioSiteCeWrite], "CeWrite"));
}

/* step 1: WLAN_MODE OFF over the QMI path of the cold session (same server, next txn), then the MHI event rings are
   served as M2Exchange does until the answer of that txn or the timeout */
static WcnR1Qmi R1QmiOff(void *c, unsigned timeout_ms, uint16_t *result, uint16_t *error)
{
    WcnR1Ctx *x = c;
    WcnAdapter *a = x->io->adapter;
    WcnBootMmio *m = &a->bar.registers;
    WcnM2 *s = x->s;
    WcnIpcr *ipcr = s->ipcr;
    uint64_t start = BootMilliseconds();
    size_t body, bytes;
    *result = *error = UINT16_MAX;
    if (!ipcr || !s->qmi_server_valid) return WcnR1QmiNotSent;
    body = WcnWlfwModeBody(s->body, WlfwModeOff);
    ++s->txn;
    bytes = WcnEncodeQmiRequest(s->frame, sizeof(s->frame), s->qmi_server, s->txn, WlfwWlanMode, s->body, body);
    TraceLoggingWrite(WcnTrace, "M7R1QmiRequest", TraceLoggingUInt16(WlfwWlanMode, "Message"),
                      TraceLoggingUInt16(s->txn, "Txn"), TraceLoggingUInt32(WlfwModeOff, "Mode"),
                      TraceLoggingUInt32(ipcr->tx_posted, "TxSlot"), TraceLoggingUInt32(ipcr->tx_done, "TxDone"),
                      TraceLoggingUInt32(ipcr->rx_done, "RxDone"), TraceLoggingUInt32((ULONG)bytes, "Bytes"));
    if (!bytes || !M1Send(a, x->host, ipcr, "WLAN_MODE OFF", s->frame, (unsigned)bytes)) return WcnR1QmiNotSent;
    while (BootMilliseconds() - start < timeout_ms) {
        WcnEvent e;
        WcnQrtrPacket packet;
        WcnWlfwMessage msg;
        unsigned slot, length, channel;
        const uint8_t *rx;
        WcnResult polled = WcnPollHostEvent(x->host, m, 0, &e);
        if (polled == WcnOk) {
            if (x->qmi_ctrl < M7R1RawQmi) R1Event("QmiCtrl", 0, x->qmi_ctrl, &e);
            ++x->qmi_ctrl;
            if (WcnMhiControlEventIsSysErr(&e)) return WcnR1QmiSysErr;
            continue;
        }
        if (polled != WcnMissing) return WcnR1QmiRingBad;
        polled = WcnPollHostEvent(x->host, m, 1, &e);
        if (polled == WcnMissing) {
            R1Wait(c, WcnR1PollMs);
            continue;
        }
        if (polled != WcnOk) return WcnR1QmiRingBad;
        channel = e.control >> 24;
        if (channel == WcnIpcrTx) {
            if (WcnIpcrTransferDone(&e, channel, (uint64_t)ipcr->ring[0].logical.QuadPart, ipcr->tx_done,
                                    ipcr->tx_posted, IpcrTxBytes, &slot, &length) != WcnOk) {
                R1Event("QmiBadTx", 1, 0, &e);
                return WcnR1QmiRingBad;
            }
            ipcr->tx_done = slot + 1;
            continue;
        }
        if (channel != WcnIpcrRx ||
            WcnIpcrTransferDone(&e, channel, (uint64_t)ipcr->ring[1].logical.QuadPart, ipcr->rx_done, IpcrRxSlots,
                                IpcrRxBytes, &slot, &length) != WcnOk) {
            R1Event("QmiBadRx", 1, 0, &e);
            return WcnR1QmiRingBad;
        }
        ++ipcr->rx_done;
        rx = (const uint8_t *)ipcr->rx.cpu + slot * IpcrRxBytes;
        M1Packet("RX", slot, rx, length);
        R1Ch21("QmiOff", slot, rx, length);
        if (!WcnDecodeQrtr(rx, length, &packet) || WcnWlfwDecode(&packet, s->qmi_server, &msg) <= 0) {
            ++x->qmi_other;
            continue;
        }
        if (msg.type == 2 && msg.id == WlfwWlanMode && msg.txn == s->txn) {
            if (!WcnWlfwResult(&msg, result, error)) *result = *error = UINT16_MAX;
            TraceLoggingWrite(WcnTrace, "M7R1QmiResponse", TraceLoggingUInt16(msg.txn, "Txn"),
                              TraceLoggingUInt16(*result, "Result"), TraceLoggingUInt16(*error, "Error"),
                              TraceLoggingUInt32((ULONG)(BootMilliseconds() - start), "Ms"));
            return WcnR1QmiAnswered;
        }
        ++x->qmi_other;
        TraceLoggingWrite(WcnTrace, "M7R1QmiOther", TraceLoggingUInt8(msg.type, "Type"),
                          TraceLoggingHexUInt16(msg.id, "Message"), TraceLoggingUInt16(msg.txn, "Txn"));
    }
    return WcnR1QmiTimeout;
}

static void R1Regs(const char *point, const WcnR1Regs *g)
{
    TraceLoggingWrite(WcnTrace, "M7R1Reg", TraceLoggingString(point, "Point"), TraceLoggingBoolean((BOOLEAN)g->read, "Read"),
                      TraceLoggingHexUInt32(g->mhictrl, "MhiCtrl"), TraceLoggingHexUInt32(g->mhistatus, "MhiStatus"),
                      TraceLoggingUInt32((g->mhistatus >> 8) & 0xffu, "MhiState"),
                      TraceLoggingBoolean((g->mhistatus & WcnR1MhiSysErr) != 0, "SysErr"),
                      TraceLoggingUInt32(g->ee, "Ee"));
}

static uint32_t R1Sum(const void *p, size_t bytes)
{
    const volatile uint32_t *w = p;
    uint32_t sum = 0;
    if (!p) return 0;
    for (size_t i = 0; i < bytes / 4; ++i) sum = ((sum << 1) | (sum >> 31)) ^ w[i];
    return sum;
}

/* 10 s of our own memory, every 100 ms (data): MHI arena (event rings, contexts), IPCR RX buffers, CE arena (rings,
   writeback, buffers), DP rings with their pointer slots, RX refill buffers. Control events seen on a copy of the
   cursor (nothing consumed, no doorbell); baseline = events already pending at the start (R2 leaves them unconsumed).
   M7-6: after STOP. M7-7: "Ping" (control window while ping runs, taken one sample per pass of the stage loop,
   no register read), "AfterM3" (after R2, MHISTATUS / EE at 5 s), "AfterR1" (R2 found no M0). */
static int R3BhiRead(void *c, uint32_t offset, uint32_t *value);   /* M7-8, below */
static void R3Regs(const char *point, const WcnR3Regs *g);
typedef struct {
    const char *window;
    BOOLEAN regs, started, finished, read5, failed, bhi;   /* bhi: M7-8, BHI INTVEC / status at 5 s too */
    uint64_t start;
    unsigned k, samples, pending, baseline, sys_err, changed[M7R1Regions], first[M7R1Regions];
    uint32_t last[M7R1Regions];
    WcnR1Regs at5;
} WcnQuiet;

static void QuietBegin(WcnQuiet *q, const char *window, unsigned baseline, BOOLEAN regs)
{
    RtlZeroMemory(q, sizeof(*q));
    q->window = window;
    q->baseline = q->pending = baseline;
    q->regs = regs;
    q->started = TRUE;
    q->start = BootMilliseconds();
}

static uint64_t QuietDue(const WcnQuiet *q) { return q->start + (uint64_t)q->k * M7R1SampleMs; }

/* sample q->k; FALSE: the window is over (all samples taken, or the register read at 5 s failed) */
static BOOLEAN QuietSample(WcnQuiet *q, WcnR1Ctx *x)
{
    WcnM2 *s = x->s;
    WcnM3bDma *d = &s->m3b_dma;
    uint32_t sum[M7R1Regions];
    unsigned mask = 0, events = 0, k = q->k;
    WcnHost cursor = x->host->host;
    WcnEvent e = {0};
    sum[0] = R1Sum(x->host->host.cpu, WCN_HOST_ARENA_BYTES);
    sum[1] = s->ipcr ? R1Sum(s->ipcr->rx.cpu, s->ipcr->rx.length) : 0;
    sum[2] = R1Sum(s->ce_mapping.cpu, s->ce_layout.bytes);
    sum[3] = 0;
    for (unsigned i = 0; i < DpRingCount; ++i) sum[3] ^= R1Sum(d->ring[i].cpu, d->ring[i].length);
    for (unsigned i = 0; i < WcnM4aRingCount; ++i) sum[3] ^= R1Sum(d->m4a[i].cpu, d->m4a[i].length);
    sum[4] = 0;
    for (unsigned i = 0; i < ARRAYSIZE(d->rxbuf); ++i) sum[4] ^= R1Sum(d->rxbuf[i].cpu, d->rxbuf[i].length);
    while (events < WcnMhiMaxEventSlots && WcnReadPendingHostEvent(&cursor, 0, &e) == WcnOk) {
        if (WcnMhiControlEventIsSysErr(&e)) ++q->sys_err;
        ++events;
    }
    if (events > q->pending) {
        R1Event("QuietCtrl", 0, events, &e);
        q->pending = events;
    }
    for (unsigned i = 0; i < M7R1Regions; ++i) {
        if (k && sum[i] != q->last[i]) {
            mask |= 1u << i;
            if (!q->changed[i]++) q->first[i] = (unsigned)(BootMilliseconds() - q->start);
        }
        q->last[i] = sum[i];
    }
    ++q->samples;
    TraceLoggingWrite(WcnTrace, "M7R1Quiet", TraceLoggingString(q->window, "Window"), TraceLoggingUInt32(k, "Index"),
                      TraceLoggingUInt32((ULONG)(BootMilliseconds() - q->start), "Ms"),
                      TraceLoggingHexUInt32(sum[0], "MhiArena"), TraceLoggingHexUInt32(sum[1], "IpcrRx"),
                      TraceLoggingHexUInt32(sum[2], "CeArena"), TraceLoggingHexUInt32(sum[3], "DpRings"),
                      TraceLoggingHexUInt32(sum[4], "RxBuf"), TraceLoggingHexUInt32(mask, "Changed"),
                      TraceLoggingUInt32(events, "CtrlPending"));
    if (q->regs && k * M7R1SampleMs == M7R1RegAtMs) {
        q->read5 = TRUE;
        q->at5.read = R1Read(x, WcnR1MhiCtrl, &q->at5.mhictrl) && R1Read(x, WcnR1MhiStatus, &q->at5.mhistatus) &&
                      R1ReadEe(x, &q->at5.ee);
        R1Regs("After5s", &q->at5);
        if (q->bhi) {                      /* M7-8: after R3, the full R3 register set at 5 s (read only) */
            WcnR3Regs g = {0};
            g.mhictrl = q->at5.mhictrl;
            g.mhistatus = q->at5.mhistatus;
            g.ee = q->at5.ee;
            g.intvec_read = q->at5.read && R3BhiRead(x, WcnBhiIntVec, &g.intvec);   /* 0xFFFFFFFF: recorded, no stop */
            g.read = q->at5.read && R3BhiRead(x, WcnBhiStatus, &g.bhi_status);
            R3Regs("After5s", &g);
            if (!g.read) q->at5.read = 0;
        }
        if (!q->at5.read) {                /* 0xFFFFFFFF: no more reads */
            q->failed = TRUE;
            return FALSE;
        }
    }
    return ++q->k <= M7R1QuietMs / M7R1SampleMs;
}

static void QuietEnd(WcnQuiet *q)
{
    unsigned regions = 0;
    for (unsigned i = 0; i < M7R1Regions; ++i) regions += q->changed[i] != 0;
    q->finished = TRUE;
    TraceLoggingWrite(WcnTrace, "M7R1QuietSummary", TraceLoggingString(q->window, "Window"),
                      TraceLoggingUInt32(q->samples, "Samples"), TraceLoggingUInt32(regions, "RegionsChanged"),
                      TraceLoggingUInt32(q->changed[0], "MhiArenaChanged"), TraceLoggingUInt32(q->first[0], "MhiArenaFirstMs"),
                      TraceLoggingUInt32(q->changed[1], "IpcrRxChanged"), TraceLoggingUInt32(q->first[1], "IpcrRxFirstMs"),
                      TraceLoggingUInt32(q->changed[2], "CeArenaChanged"), TraceLoggingUInt32(q->first[2], "CeArenaFirstMs"),
                      TraceLoggingUInt32(q->changed[3], "DpRingsChanged"), TraceLoggingUInt32(q->first[3], "DpRingsFirstMs"),
                      TraceLoggingUInt32(q->changed[4], "RxBufChanged"), TraceLoggingUInt32(q->first[4], "RxBufFirstMs"),
                      TraceLoggingUInt32(q->pending, "CtrlPending"), TraceLoggingUInt32(q->baseline, "CtrlBaseline"),
                      TraceLoggingUInt32(q->pending - q->baseline, "CtrlNew"), TraceLoggingUInt32(q->sys_err, "CtrlSysErr"),
                      TraceLoggingBoolean(q->read5, "Read5s"), TraceLoggingBoolean((BOOLEAN)q->at5.read, "Read5sOk"),
                      TraceLoggingHexUInt32(q->at5.mhistatus, "MhiStatus5s"), TraceLoggingUInt32(q->at5.ee, "Ee5s"),
                      TraceLoggingBoolean(q->read5 && q->at5.read && !(q->at5.mhistatus & WcnR1MhiSysErr) && !q->sys_err,
                                          "SysErrFree5s"));
}

/* M7-8, D5b R3 operations: BHI registers from the BHI base (WcnBootMmio, base read from MHI_BHI_OFFSET at bind);
   the two writes of R3 each get a one-time pass through the closed gate, withdrawn right after the call. */
static int R3BhiRead(void *c, uint32_t offset, uint32_t *value)
{
    WcnBootMmio *m = &((WcnR1Ctx *)c)->io->adapter->bar.registers;
    *value = UINT32_MAX;
    return m->io.read(m, WcnBhi, offset, value) && *value != UINT32_MAX;
}
static int R3BhiWrite(void *c, uint32_t offset, uint32_t value)
{
    WcnBootMmio *m = &((WcnR1Ctx *)c)->io->adapter->bar.registers;
    int ok;
    WcnMmioPassOnce(m, WcnMmioSiteBoot);
    ok = m->io.write(m, WcnBhi, offset, value);
    WcnMmioPassClear(m);
    return ok;
}
static int R3WriteCtrl(void *c, uint32_t address, uint32_t value)
{
    int ok;
    WcnBootMmio *m = &((WcnR1Ctx *)c)->io->adapter->bar.registers;
    WcnMmioPassOnce(m, WcnMmioSiteCeWrite);
    ok = CeWrite(((WcnR1Ctx *)c)->io, address, value);
    WcnMmioPassClear(m);
    return ok;
}
static void R3Regs(const char *point, const WcnR3Regs *g)
{
    TraceLoggingWrite(WcnTrace, "M7R3Reg", TraceLoggingString(point, "Point"), TraceLoggingBoolean((BOOLEAN)g->read, "Read"),
                      TraceLoggingHexUInt32(g->mhictrl, "MhiCtrl"), TraceLoggingHexUInt32(g->mhistatus, "MhiStatus"),
                      TraceLoggingUInt32((g->mhistatus & WcnR2StateMask) >> WcnR2StateShift, "MhiState"),
                      TraceLoggingBoolean((g->mhistatus & WcnR1MhiSysErr) != 0, "SysErr"), TraceLoggingUInt32(g->ee, "Ee"),
                      TraceLoggingBoolean((BOOLEAN)g->intvec_read, "IntVecRead"),
                      TraceLoggingHexUInt32(g->intvec, "BhiIntVec"), TraceLoggingHexUInt32(g->bhi_status, "BhiStatus"));
}

/* M7-9, D5b R4 operations. Every write gets a one-time pass of its site: CeWrite (vectors, WARM_SW_ENTRY, 0x3008,
   MHICTRL), CeWindow (the one window select), Boot (BHI INTVEC). Reads as R1 (CeAccess, 0xFFFFFFFF fails). The WLAON
   registers go through the window R4 selected once: BAR 0x80000 + (address & 0x7FFFF), 0x310C is not written again. */
static int R4Window(void *c, uint32_t selector, uint32_t *readback)
{
    WcnAdapter *a = ((WcnR1Ctx *)c)->io->adapter;

    int ok;
    *readback = UINT32_MAX;
    if (ProbeStopping(a) || a->bar.length < 2 * WcnCeWindow) return 0;
    WcnMmioPassOnce(&a->bar.registers, WcnMmioSiteCeWindow);
    ok = WcnMmioWrite(&a->bar.registers, WcnMmioSiteCeWindow, WcnCeWindowSelect, selector);
    WcnMmioPassClear(&a->bar.registers);
    if (!ok) return 0;
    *readback = WcnMmioRead(&a->bar.registers, WcnCeWindowSelect);
    return *readback != UINT32_MAX && (*readback & 0x4000003fu) == selector;
}
static BOOLEAN R4WindowOffset(const WcnAdapter *a, uint32_t address, uint32_t *offset)
{
    if ((address & 3) || (address >> 19) != (WcnR4WindowSelect & 63u)) return FALSE;
    *offset = WcnCeWindow + (address & (WcnCeWindow - 1));
    return a->bar.length >= 4 && *offset <= a->bar.length - 4;
}
static int R4WRead(void *c, uint32_t address, uint32_t *value)
{
    WcnAdapter *a = ((WcnR1Ctx *)c)->io->adapter;
    uint32_t offset;
    *value = UINT32_MAX;
    if (ProbeStopping(a) || !R4WindowOffset(a, address, &offset)) return 0;
    *value = WcnMmioRead(&a->bar.registers, offset);
    return *value != UINT32_MAX;
}
static int R4WWrite(void *c, uint32_t address, uint32_t value)
{
    WcnAdapter *a = ((WcnR1Ctx *)c)->io->adapter;
    uint32_t offset;
    int ok;
    if (ProbeStopping(a) || !R4WindowOffset(a, address, &offset)) return 0;
    WcnMmioPassOnce(&a->bar.registers, WcnMmioSiteCeWrite);
    ok = WcnMmioWrite(&a->bar.registers, WcnMmioSiteCeWrite, offset, value);
    WcnMmioPassClear(&a->bar.registers);
    return ok;
}

/* M7-9, D5b R4 (plan steps 9-12): after a Done R3; the order is in d5b_r1.c (model test tests/r1.c). 8 writes pass
   the gate (10 with the MHI RESET on SYSERR), each once; then the passes are sealed for good, whatever the end.
   Done: PBL (EE 0, SYSERR 0, RESET 0 within 1 s). M7-10: a step of WcnStopChip, no quiet window after it. */
static void M7R4(WcnR1Ctx *x, WcnStopStep *out)
{
    WcnAdapter *a = x->io->adapter;
    const WcnR4Ref *ref = &a->open_ref;
    WcnR1Ops ops = {0};
    WcnR4Result r;
    const char *result;
    uint64_t start = BootMilliseconds();
    ops.ctx = x;
    ops.read = R1Read;
    ops.read_ee = R1ReadEe;
    ops.write = R3WriteCtrl;
    ops.peek = R2Peek;                   /* the cursor goes on from R2 and R3 */
    ops.bhi_read = R3BhiRead;
    ops.bhi_write = R3BhiWrite;
    ops.now_ms = R1Now;
    ops.wait_ms = R1Wait;
    ops.window = R4Window;
    ops.wread = R4WRead;
    ops.wwrite = R4WWrite;
    result = WcnR4Run(&ops, ref, &r);
    WcnMmioPassSeal(&a->bar.registers);
    if (r.before.read || (r.step && !strcmp(r.step, "Before"))) R1Regs("BeforeR4", &r.before);
    if (r.pbl_polls) R1Regs("Pbl", &r.pbl);
    for (unsigned i = 0; i < r.events && i < WcnR4RawEvents; ++i) R1Event("R4Ctrl", 0, i, &r.raw[i]);
    TraceLoggingWrite(WcnTrace, "M7R4Reg",
                      TraceLoggingHexUInt32(r.bhie_base, "BhieBase"),
                      TraceLoggingHexUInt32(r.vec[0], "TxVecDb"), TraceLoggingHexUInt32(r.vec[1], "TxVecStatus"),
                      TraceLoggingHexUInt32(r.vec[2], "RxVecDb"), TraceLoggingHexUInt32(r.vec[3], "RxVecStatus"),
                      TraceLoggingHexUInt32(r.window_readback, "WindowReadback"),
                      TraceLoggingHexUInt32(r.cookie, "Q6Cookie"),
                      TraceLoggingHexUInt32(r.warm_before, "WarmSwBefore"), TraceLoggingHexUInt32(r.warm_after, "WarmSwAfter"),
                      TraceLoggingHexUInt32(r.soc_first, "SocFirst"), TraceLoggingHexUInt32(r.soc_set_flush, "SocSetFlush"),
                      TraceLoggingHexUInt32(r.soc_clear_flush, "SocClearFlush"), TraceLoggingHexUInt32(r.soc_after, "SocAfter"),
                      TraceLoggingHexUInt32(r.status_pulse, "MhiStatusPulse"),
                      TraceLoggingBoolean((BOOLEAN)ref->valid, "RefValid"), TraceLoggingHexUInt32(ref->mhictrl, "RefMhiCtrl"),
                      TraceLoggingHexUInt32(ref->mhistatus, "RefMhiStatus"), TraceLoggingUInt32(ref->ee, "RefEe"));
    TraceLoggingWrite(WcnTrace, "M7R4", TraceLoggingString(result, "Result"), TraceLoggingString(r.step ? r.step : "", "Step"),
                      TraceLoggingBoolean((BOOLEAN)r.syserr_pulse, "SysErrAfterPulse"),
                      TraceLoggingBoolean((BOOLEAN)r.reset_written, "ResetWritten"),
                      TraceLoggingHexUInt32(r.reset_ctrl_last, "ResetCtrlLast"),
                      TraceLoggingHexUInt32(r.reset_status_last, "ResetStatusLast"),
                      TraceLoggingUInt32(r.reset_polls, "ResetPolls"), TraceLoggingUInt32(r.reset_ms, "ResetMs"),
                      TraceLoggingBoolean((BOOLEAN)r.intvec_written, "IntVecWritten"),
                      TraceLoggingUInt32(r.pbl_polls, "PblPolls"), TraceLoggingUInt32(r.pbl_ms, "PblMs"),
                      TraceLoggingHexUInt32(r.pbl.mhictrl, "PblMhiCtrl"), TraceLoggingHexUInt32(r.pbl.mhistatus, "PblMhiStatus"),
                      TraceLoggingUInt32(r.pbl.ee, "PblEe"), TraceLoggingBoolean((BOOLEAN)r.ref_same, "RefSame"),
                      TraceLoggingUInt32(r.events, "CtrlEvents"), TraceLoggingUInt32(r.writes, "Writes"),
                      TraceLoggingLong(a->bar.registers.allowed[WcnMmioSiteCeWrite], "AllowedCeWrite"),
                      TraceLoggingLong(a->bar.registers.allowed[WcnMmioSiteCeWindow], "AllowedCeWindow"),
                      TraceLoggingLong(a->bar.registers.allowed[WcnMmioSiteBoot], "AllowedBoot"),
                      TraceLoggingBoolean(a->bar.registers.sealed != 0, "Sealed"),
                      TraceLoggingUInt32((ULONG)(BootMilliseconds() - start), "Ms"));
    out->result = result;
    out->step = r.step;
    out->writes = r.writes;
}

/* M7-8, D5b R3 (plan step 8): MHI RESET after a Done R2; the order is in d5b_r1.c (model test tests/r1.c). Exactly
   two writes pass the gate (MHICTRL RESET, BHI INTVEC); it stays closed for everything else. M7-10: a step of
   WcnStopChip, R4 follows a Done R3 there. */
static void M7R3(WcnR1Ctx *x, WcnStopStep *out)
{
    WcnAdapter *a = x->io->adapter;
    WcnR1Ops ops = {0};
    WcnR3Result r;
    const char *result;
    uint64_t start = BootMilliseconds();
    ops.ctx = x;
    ops.read = R1Read;
    ops.read_ee = R1ReadEe;
    ops.write = R3WriteCtrl;
    ops.peek = R2Peek;                   /* the cursor goes on from R2 */
    ops.bhi_read = R3BhiRead;
    ops.bhi_write = R3BhiWrite;
    ops.now_ms = R1Now;
    ops.wait_ms = R1Wait;
    result = WcnR3Run(&ops, &r);
    if (r.before.read || (r.step && !strcmp(r.step, "Before"))) R3Regs("BeforeReset", &r.before);
    if (r.after.read || (r.step && !strcmp(r.step, "AfterReset"))) R3Regs("AfterReset", &r.after);
    for (unsigned i = 0; i < r.events && i < WcnR3RawEvents; ++i) R1Event("R3Ctrl", 0, i, &r.raw[i]);
    if (r.sys_err.control) R1Event("R3SysErr", 0, 0, &r.sys_err);
    TraceLoggingWrite(WcnTrace, "M7R3", TraceLoggingString(result, "Result"), TraceLoggingString(r.step ? r.step : "", "Step"),
                      TraceLoggingBoolean((BOOLEAN)r.reset_written, "ResetWritten"),
                      TraceLoggingHexUInt32(WcnR3MhiReset, "MhiCtrlWritten"),
                      TraceLoggingHexUInt32(r.ctrl_last, "MhiCtrlLast"), TraceLoggingHexUInt32(r.status_last, "MhiStatusLast"),
                      TraceLoggingUInt32(r.polls, "Polls"), TraceLoggingUInt32(r.ms, "ResetMs"),
                      TraceLoggingBoolean((BOOLEAN)r.intvec_written, "IntVecWritten"),
                      TraceLoggingUInt32(r.events, "CtrlEvents"), TraceLoggingUInt32(r.writes, "Writes"),
                      TraceLoggingLong(a->bar.registers.allowed[WcnMmioSiteCeWrite], "AllowedCeWrite"),
                      TraceLoggingLong(a->bar.registers.allowed[WcnMmioSiteBoot], "AllowedBoot"),
                      TraceLoggingUInt32((ULONG)(BootMilliseconds() - start), "Ms"));
    out->result = result;
    out->step = r.step;
    out->writes = r.writes;
}

/* M7-7, D5b R2 (plan step 6): M3 after a Done R1; the order is in d5b_r1.c (model test tests/r1.c). NotM0: nothing
   written. M7-10: a step of WcnStopChip; R3 follows a Done R2 there, NotM0 or a stop ends it (no quiet window). */
static void M7R2(WcnR1Ctx *x, WcnStopStep *out)
{
    WcnAdapter *a = x->io->adapter;
    WcnR1Ops ops = {0};
    WcnR2Result r;
    const char *result;
    uint64_t start = BootMilliseconds();
    uint32_t fw = UINT32_MAX;
    BOOLEAN fw_read = FALSE;
    x->cursor = x->host->host;
    ops.ctx = x;
    ops.read = R1Read;
    ops.read_ee = R1ReadEe;
    ops.write = R2Write;
    ops.peek = R2Peek;
    ops.now_ms = R1Now;
    ops.wait_ms = R1Wait;
    result = WcnR2Run(&ops, &r);
    /* force wake is left asserted as R1 set it (1): read only, after a Done M3 */
    if (!strcmp(result, "Done")) fw_read = (BOOLEAN)(R1Read(x, WcnR1ForceWake, &fw) != 0);
    if (r.before.read || (r.step && !strcmp(r.step, "Before"))) R1Regs("BeforeM3", &r.before);
    if (r.after.read || (r.step && !strcmp(r.step, "AfterM3"))) R1Regs("AfterM3", &r.after);
    for (unsigned i = 0; i < r.events && i < WcnR2RawEvents; ++i) R1Event("R2Ctrl", 0, i, &r.raw[i]);
    if (r.sys_err.control) R1Event("R2SysErr", 0, 0, &r.sys_err);
    TraceLoggingWrite(WcnTrace, "M7R2", TraceLoggingString(result, "Result"), TraceLoggingString(r.step ? r.step : "", "Step"),
                      TraceLoggingHexUInt32(r.before.mhictrl, "MhiCtrlBefore"), TraceLoggingHexUInt32(r.ctrl_written, "MhiCtrlWritten"),
                      TraceLoggingHexUInt32(r.status_last, "MhiStatusLast"),
                      TraceLoggingUInt32((r.status_last & WcnR2StateMask) >> WcnR2StateShift, "MhiState"),
                      TraceLoggingUInt32(r.polls, "Polls"), TraceLoggingUInt32(r.ms, "M3Ms"),
                      TraceLoggingUInt32(r.events, "CtrlEvents"), TraceLoggingUInt32(r.before.ee, "EeBefore"),
                      TraceLoggingUInt32(r.after.ee, "EeAfter"), TraceLoggingBoolean((BOOLEAN)r.ee_same, "EeSame"),
                      TraceLoggingBoolean(fw_read, "ForceWakeRead"), TraceLoggingHexUInt32(fw, "ForceWake"),
                      TraceLoggingBoolean(a->bar.registers.frozen != 0, "Frozen"),
                      TraceLoggingUInt32(r.writes, "Writes"), TraceLoggingUInt32((ULONG)(BootMilliseconds() - start), "Ms"));
    out->result = result;
    out->step = r.step;
    out->writes = r.writes;
}

/* M7-10: the first step of WcnStopChip, after M7Disconnect (link down) or without a link: R1 (M7-6). Whatever
   WcnStopChip ends with, nothing is written to the card after it (r1_halted). */
static void M7R1(WcnR1Ctx *x, WcnStopStep *out)
{
    static const char *const points[WcnR1Points] = {"Before", "AfterQmi", "AfterStop"};
    WcnCeMmio *io = x->io;
    WcnHostController *host = x->host;
    WcnR1Ops ops = {0};
    WcnR1Config cfg;
    WcnR1Result r;
    const char *result;
    uint64_t start = BootMilliseconds();
    ops.ctx = x;
    ops.read = R1Read;
    ops.read_ee = R1ReadEe;
    ops.write = R1Write;
    ops.doorbell = R1Doorbell;
    ops.qmi_off = R1QmiOff;
    ops.quiesce = R1Quiesce;
    ops.poll = R1Poll;
    ops.now_ms = R1Now;
    ops.wait_ms = R1Wait;
    ops.data = R1Data;               /* M7-7 p.4 */
    cfg.wake_db = io->wake_db;
    cfg.command_db = M7R1CommandDb;
    result = WcnR1Run(&ops, &host->host, &cfg, &r);
    for (unsigned i = 0; i < WcnR1Points; ++i)
        if (r.regs[i].read || (r.step && !strcmp(r.step, points[i]))) R1Regs(points[i], &r.regs[i]);
    for (unsigned i = 0; i < 2; ++i)
        if (r.stop[i].done) R1Event(i ? "Stop21Completion" : "Stop20Completion", 0, i, &r.stop[i].completion);
    for (unsigned ring = 0; ring < 2; ++ring) {
        unsigned n = r.other[ring] + r.drained[ring];
        for (unsigned i = 0; i < n && i < WcnR1RawEvents; ++i) R1Event(ring ? "Data" : "Ctrl", ring, i, &r.raw[ring][i]);
    }
    if (r.sys_err.control) R1Event("SysErr", 0, 0, &r.sys_err);
    TraceLoggingWrite(WcnTrace, "M7R1", TraceLoggingString(result, "Result"), TraceLoggingString(r.step ? r.step : "", "Step"),
                      TraceLoggingString(WcnR1QmiName(r.qmi), "Qmi"), TraceLoggingUInt16(r.qmi_result, "QmiResult"),
                      TraceLoggingUInt16(r.qmi_error, "QmiError"), TraceLoggingUInt32(r.qmi_ms, "QmiMs"),
                      TraceLoggingUInt32(x->qmi_ctrl, "QmiCtrlEvents"), TraceLoggingUInt32(x->qmi_other, "QmiOther"),
                      TraceLoggingHexUInt32(r.wake_readback, "WakeReadback"),
                      TraceLoggingBoolean((BOOLEAN)r.stop[0].sent, "Stop20Sent"), TraceLoggingBoolean((BOOLEAN)r.stop[0].done, "Stop20Done"),
                      TraceLoggingUInt32(r.stop[0].code, "Stop20Code"), TraceLoggingUInt32(r.stop[0].ms, "Stop20Ms"),
                      TraceLoggingHexUInt32(r.stop[0].context, "Ctx20"), TraceLoggingHexUInt64(r.stop[0].command, "Cmd20"),
                      TraceLoggingBoolean((BOOLEAN)r.stop[1].sent, "Stop21Sent"), TraceLoggingBoolean((BOOLEAN)r.stop[1].done, "Stop21Done"),
                      TraceLoggingUInt32(r.stop[1].code, "Stop21Code"), TraceLoggingUInt32(r.stop[1].ms, "Stop21Ms"),
                      TraceLoggingHexUInt32(r.stop[1].context, "Ctx21"), TraceLoggingHexUInt64(r.stop[1].command, "Cmd21"),
                      TraceLoggingHexUInt32(WcnIpcrChannelState(&host->host, WcnIpcrTx), "Ctx20After"),
                      TraceLoggingHexUInt32(WcnIpcrChannelState(&host->host, WcnIpcrRx), "Ctx21After"),
                      TraceLoggingUInt32(r.other[0], "CtrlOther"), TraceLoggingUInt32(r.drained[0], "CtrlDrained"),
                      TraceLoggingUInt32(r.drained[1], "DataDrained"), TraceLoggingUInt32(r.writes, "Writes"),
                      TraceLoggingUInt32((ULONG)(BootMilliseconds() - start), "Ms"));
    out->result = result;
    out->step = r.step;
    out->writes = r.writes;
}

/* M7-10: Services\wcn7850\M7Stop (reviewer 13.12, p.3): the end of WcnStopChip and what Shutdown / Halt saw, read
   after the restart (no trace runs then). No secret goes there. PASSIVE_LEVEL; the key is flushed. */
static HANDLE StopKeyOpen(void)
{
    DECLARE_UNICODE_STRING_SIZE(path, 300);
    OBJECT_ATTRIBUTES attributes;
    HANDLE key = NULL;
    ULONG disposition;
    if (!NT_SUCCESS(RtlAppendUnicodeToString(&path, WdfDriverGetRegistryPath(driver.framework))) ||
        !NT_SUCCESS(RtlAppendUnicodeToString(&path, L"\\M7Stop"))) return NULL;
    InitializeObjectAttributes(&attributes, &path, OBJ_KERNEL_HANDLE | OBJ_CASE_INSENSITIVE, NULL, NULL);
    if (!NT_SUCCESS(ZwCreateKey(&key, KEY_WRITE, &attributes, 0, NULL, REG_OPTION_NON_VOLATILE, &disposition)))
        return NULL;
    return key;
}
static void StopKeyDword(NTSTATUS *first, HANDLE key, PCWSTR name, ULONG value)
{
    UNICODE_STRING n;
    RtlInitUnicodeString(&n, name);
    NTSTATUS rc = ZwSetValueKey(key, &n, 0, REG_DWORD, &value, sizeof(value));
    if (NT_SUCCESS(*first)) *first = rc;
}
static void StopKeyString(NTSTATUS *first, HANDLE key, PCWSTR name, const char *value)
{
    WCHAR text[32];
    unsigned i = 0;
    UNICODE_STRING n;
    for (; value && value[i] && i + 1 < ARRAYSIZE(text); ++i) text[i] = (WCHAR)(UCHAR)value[i];
    text[i] = 0;
    RtlInitUnicodeString(&n, name);
    NTSTATUS rc = ZwSetValueKey(key, &n, 0, REG_SZ, text, (ULONG)((i + 1) * sizeof(WCHAR)));
    if (NT_SUCCESS(*first)) *first = rc;
}
static NTSTATUS StopKeyClose(NTSTATUS first, HANDLE key, PCWSTR time_name)
{
    LARGE_INTEGER now;
    UNICODE_STRING n;
    NTSTATUS status;
    KeQuerySystemTime(&now);
    RtlInitUnicodeString(&n, time_name);
    status = ZwSetValueKey(key, &n, 0, REG_QWORD, &now, sizeof(now));
    if (NT_SUCCESS(first)) first = status;
    status = ZwFlushKey(key);
    ZwClose(key);
    return NT_SUCCESS(first) ? status : first;
}
static const char *StopSourceName(WcnStopSource source)
{
    return source == WcnStopShutdown ? "Shutdown" : source == WcnStopHalt ? "Halt" : "None";
}
static LONG GateBlocked(WcnAdapter *a)
{
    LONG total = 0;
    for (unsigned i = 0; i < WcnMmioSites; ++i) total += a->bar.registers.blocked[i];
    return total;
}

/* M7-10, WcnStopChip operations (d5b_r1.c; model test tests/r1.c): the context the worker kept after the window */
typedef struct { WcnR1Ctx x; WcnAdapter *a; uint64_t park_ms; } WcnStopCtx;
static int StopClaim(void *c)
{
    return InterlockedCompareExchange(&((WcnStopCtx *)c)->a->stop_claimed, 1, 0) == 0;
}
static int StopLink(void *c) { return ((WcnStopCtx *)c)->x.s->m7_link; }
static int StopDisconnect(void *c) { return ((WcnStopCtx *)c)->x.s->m7_disconnected; }
static void StopStep(void *c, unsigned n, WcnStopStep *out)
{
    WcnR1Ctx *x = &((WcnStopCtx *)c)->x;
    switch (n) {
    case 1: M7R1(x, out); break;
    case 2: M7R2(x, out); break;
    case 3: M7R3(x, out); break;
    default: M7R4(x, out); break;
    }
}
static void StopRegs(void *c, WcnR1Regs *g)
{
    WcnR1Ctx *x = &((WcnStopCtx *)c)->x;
    g->mhictrl = g->mhistatus = g->ee = UINT32_MAX;
    g->read = R1Read(x, WcnR1MhiCtrl, &g->mhictrl) & R1Read(x, WcnR1MhiStatus, &g->mhistatus) & R1ReadEe(x, &g->ee);
}
static void StopRecord(void *c, const WcnStopRecord *r)
{
    WcnStopCtx *sc = c;
    WcnAdapter *a = sc->a;
    uint64_t asked = a->stop_request_ms;
    BOOLEAN parked = (BOOLEAN)(asked >= sc->park_ms);
    ULONG idle = parked ? (ULONG)(asked - sc->park_ms) : 0;
    NTSTATUS status = STATUS_UNSUCCESSFUL;
    NTSTATUS first = STATUS_SUCCESS;
    HANDLE key = StopKeyOpen();
    if (key) {
        StopKeyDword(&first, key, L"Session", (ULONG)a->session);
        StopKeyString(&first, key, L"Source", StopSourceName(r->source));
        StopKeyString(&first, key, L"Result", r->result);
        StopKeyString(&first, key, L"Step", r->step);
        StopKeyDword(&first, key, L"Stage", r->stage);
        StopKeyDword(&first, key, L"Link", (ULONG)r->link);
        StopKeyDword(&first, key, L"Disconnected", (ULONG)r->disconnected);
        StopKeyDword(&first, key, L"Parked", parked);
        StopKeyDword(&first, key, L"IdleMs", idle);
        StopKeyDword(&first, key, L"MhiCtrlBefore", r->before.mhictrl);
        StopKeyDword(&first, key, L"MhiStatusBefore", r->before.mhistatus);
        StopKeyDword(&first, key, L"EeBefore", r->before.ee);
        StopKeyDword(&first, key, L"MhiCtrlAfter", r->after.mhictrl);
        StopKeyDword(&first, key, L"MhiStatusAfter", r->after.mhistatus);
        StopKeyDword(&first, key, L"EeAfter", r->after.ee);
        StopKeyDword(&first, key, L"Writes", r->writes);
        StopKeyDword(&first, key, L"BlockedAfterM3", (ULONG)GateBlocked(a));
        status = StopKeyClose(first, key, L"TimeUtc");
    }
    TraceLoggingWrite(WcnTrace, "M7StopChip", TraceLoggingString(StopSourceName(r->source), "Source"),
                      TraceLoggingString(r->result, "Result"), TraceLoggingString(r->step, "Step"),
                      TraceLoggingUInt32(r->stage, "Stage"), TraceLoggingBoolean((BOOLEAN)r->link, "Link"),
                      TraceLoggingBoolean((BOOLEAN)r->disconnected, "Disconnected"), TraceLoggingBoolean(parked, "Parked"),
                      TraceLoggingUInt32(idle, "IdleMs"),
                      TraceLoggingHexUInt32(r->before.mhistatus, "MhiStatusBefore"), TraceLoggingUInt32(r->before.ee, "EeBefore"),
                      TraceLoggingHexUInt32(r->after.mhictrl, "MhiCtrlAfter"),
                      TraceLoggingHexUInt32(r->after.mhistatus, "MhiStatusAfter"), TraceLoggingUInt32(r->after.ee, "EeAfter"),
                      TraceLoggingUInt32(r->writes, "Writes"), TraceLoggingLong(GateBlocked(a), "BlockedAfterM3"),
                      TraceLoggingNTStatus(status, "RegistryStatus"));
}

/* M7-10: WcnStopChip by the worker, asked by Shutdown / Halt; it answers through stop_done. Whatever the end, nothing is
   written to the card after it (r1_halted: no wake release at the end of RunM3b). */
static void M7StopChip(WcnAdapter *a, WcnCeMmio *io, WcnHostController *host, WcnM2 *s, uint64_t park_ms)
{
    WcnStopCtx c = {0};
    WcnStopOps ops = {0};
    WcnStopRecord r;
    c.x.io = io;
    c.x.host = host;
    c.x.s = s;
    c.a = a;
    c.park_ms = park_ms;
    ops.ctx = &c;
    ops.claim = StopClaim;
    ops.link = StopLink;
    ops.disconnect = StopDisconnect;
    ops.step = StopStep;
    ops.regs = StopRegs;
    ops.record = StopRecord;
    WcnStopChip(&ops, a->stop_source, &r);
    if (!strcmp(r.result, "Repeat")) TraceLoggingWrite(WcnTrace, "M7StopChip", TraceLoggingString("Repeat", "Result"));
    s->r1_halted = TRUE;
    if (a->bar.registers.frozen) M7R2Gate(a, "StopEnd");
    a->reply = r.result;
    a->reply_session = a->session;
    InterlockedExchange(&a->stop_served, 1);
    KeSetEvent(&a->stop_done, IO_NO_INCREMENT, FALSE);
}

/* 0.7.0.64 (H1): the window is over: PMK, WPA state (PTK, GTK, nonces), the reply buffer, the command body and the
   CE copy of the last key are wiped before the park; the thread end wipes them again. Logged: counts only. */
static void M6Forget(WcnM2 *s)
{
    BOOLEAN key_frame = s->key_frame != NULL;
    M6KeyFrameWipe(s, TRUE);
    RtlSecureZeroMemory(s->pmk, sizeof(s->pmk));
    RtlSecureZeroMemory(s->body, sizeof(s->body));
    WcnWpaClear(&s->wpa);
    RtlSecureZeroMemory(s->wpa_reply, sizeof(s->wpa_reply));
    TraceLoggingWrite(WcnTrace, "M6Forget", TraceLoggingBoolean(key_frame, "KeyFrameLeft"),
                      TraceLoggingUInt32(s->key_wipes, "KeyWipes"),
                      TraceLoggingUInt64(s->key_wipe_max_us, "KeyWipeMaxUs"),
                      TraceLoggingUInt32(s->key_wipes_forced, "KeyWipesForced"));
}

/* M7-10 (reviewer 13.12, variant A): after the window the worker waits for the request of Shutdown / Halt; no ring is
   served (quiescing), the wake request stays asserted as in the window. Any other stop (surprise removal, D3, Initialize
   failure) ends the wait without a write. */
static void M7Park(WcnAdapter *a, WcnCeMmio *io, WcnHostController *host, WcnM2 *s)
{
    LARGE_INTEGER second;
    uint64_t begin = BootMilliseconds();
    second.QuadPart = -10000000LL;
    InterlockedExchange(&a->quiescing, 1);
    TraceLoggingWrite(WcnTrace, "M7Park", TraceLoggingBoolean((BOOLEAN)StopRequested(a), "Requested"),
                      TraceLoggingBoolean(s->m7_link, "Link"), TraceLoggingBoolean(s->m7_disconnected, "Disconnected"));
    while (!StopRequested(a) && !ProbeStopping(a))
        KeWaitForSingleObject(&a->boot_irq, Executive, KernelMode, FALSE, &second);
    if (StopRequested(a) && !ProbeStopping(a)) M7StopChip(a, io, host, s, begin);
}

/* M7-10: Shutdown / Halt side of WcnStopAsk (d5b_r1.c) */
static int StopAskRequest(void *c, WcnStopSource source)
{
    WcnAdapter *a = c;
    KIRQL irql;
    int ready;
    KeAcquireSpinLock(&a->stop_lock, &irql);
    ready = a->stop_ready || a->stop_request;
    if (ready && !a->stop_request) {
        a->stop_source = source;
        a->stop_request_ms = BootMilliseconds();
        InterlockedExchange(&a->stop_request, 1);
    }
    KeReleaseSpinLock(&a->stop_lock, irql);
    if (ready) KeSetEvent(&a->boot_irq, IO_NO_INCREMENT, FALSE);
    return ready;
}
static int StopAskWait(void *c, unsigned ms)
{
    LARGE_INTEGER limit;
    WcnAdapter *a = c;
    limit.QuadPart = -10000LL * ms;
    if (KeWaitForSingleObject(&a->stop_done, Executive, KernelMode, FALSE, &limit) != STATUS_SUCCESS) return 0;
    return a->reply_session == a->session && a->reply && a->stop_served ? 1 : -1;
}
static void StopAskSeal(void *c)
{
    WcnMmioPassSeal(&((WcnAdapter *)c)->bar.registers);
}
static void StopAskStop(void *c)
{
    WcnAdapter *a = c;
    InterlockedExchange(&a->stopping, 1);
    InterlockedExchange(&a->msi_enabled, 0);
    /* StopOnShutdown=0 includes BugCheck at arbitrary IRQL: flags only. */
}
static void StopAskNote(void *c, WcnStopSource source, const char *result)
{
    NTSTATUS first = STATUS_SUCCESS;
    HANDLE key = StopKeyOpen();
    NTSTATUS status = STATUS_UNSUCCESSFUL;
    WcnAdapter *a = c;
    if (key) {
        StopKeyDword(&first, key, L"CallerSession", (ULONG)a->session);
        StopKeyString(&first, key, L"Caller", result);
        StopKeyString(&first, key, L"CallerSource", StopSourceName(source));
        status = StopKeyClose(first, key, L"CallerTimeUtc");
    }
    TraceLoggingWrite(WcnTrace, "M7StopAsk", TraceLoggingString(StopSourceName(source), "Source"),
                      TraceLoggingLong(a->session, "Session"),
                      TraceLoggingString((!strcmp(result, "Answered") || !strcmp(result, "NotServed")) &&
                                         a->reply_session == a->session && a->reply ? a->reply : "", "Worker"),
                      TraceLoggingString(result, "Result"), TraceLoggingNTStatus(status, "RegistryStatus"));
}
static void StopCaller(WcnStopCaller *c, void *a)
{
    c->ctx = a;
    c->request = StopAskRequest;
    c->wait_done = StopAskWait;
    c->seal = StopAskSeal;
    c->stop = StopAskStop;
    c->note = StopAskNote;
}
/* M7-10: the worker ends with a request it never took (it ended before the park) */
static void StopNotServed(WcnAdapter *a)
{
    NTSTATUS first = STATUS_SUCCESS;
    HANDLE key = StopKeyOpen();
    NTSTATUS status = STATUS_UNSUCCESSFUL;
    if (key) {
        StopKeyDword(&first, key, L"Session", (ULONG)a->session);
        StopKeyString(&first, key, L"Source", StopSourceName(a->stop_source));
        StopKeyString(&first, key, L"Result", "NotServed");
        status = StopKeyClose(first, key, L"TimeUtc");
    }
    TraceLoggingWrite(WcnTrace, "M7StopChip", TraceLoggingString(StopSourceName(a->stop_source), "Source"),
                      TraceLoggingString("NotServed", "Result"), TraceLoggingNTStatus(status, "RegistryStatus"));
}

/* M7-1: status entries the card wrote that are not the answer to our command (M7-2: all after the ones
   M7ReoQueueStats consumed, reo_status_taken). Up to M7ReoRawMax of them raw (112 bytes) with what
   WcnReoStatusParse makes of them; their tp is not moved and the stage goes on. */
static void M7ReoStatusRaw(WcnM3bDma *dma, unsigned written, const char *point)
{
    const uint8_t *ring = dma->ring_cpu[M7RingReoStatus];
    unsigned base = dma->reo_status_taken;
    unsigned seen = dma->reo_status_seen > base ? dma->reo_status_seen : base;
    unsigned from = dma->reo_raw_logged > base ? dma->reo_raw_logged : base;
    unsigned upto;
    const unsigned entries = DpRings[M7RingReoStatus].entries;
    if (!entries || written >= entries || base >= entries) return;
    if (written < base) written += entries;
    upto = written < base + M7ReoRawMax ? written : base + M7ReoRawMax;
    if (written <= seen) return;
    dma->reo_unexpected += written - seen;
    dma->reo_status_seen = written;
    KeMemoryBarrier();
    for (unsigned i = from; i < upto; ++i) {
        const uint8_t *entry = ring + (size_t)(i % entries) * WcnReoStatusBytes;
        WcnReoStatus st;
        int parsed = WcnReoStatusParse(entry, WcnReoStatusBytes, &st);
        BOOLEAN pending = FALSE;
        for (unsigned j = 0; j < dma->reo_pending.count; ++j)
            if (dma->reo_pending.num[j] == st.cmd_num) pending = TRUE;
        TraceLoggingWrite(WcnTrace, "ReoStatusRaw", TraceLoggingString(point, "Point"), TraceLoggingUInt32(i % entries, "Entry"),
                          TraceLoggingInt32(parsed, "Parse"), TraceLoggingHexUInt16(st.tag, "Tag"),
                          TraceLoggingString(WcnReoStatusTagName(st.tag), "TagName"),
                          TraceLoggingUInt16(st.length, "Length"), TraceLoggingUInt16(st.cmd_num, "CmdNum"),
                          TraceLoggingString(WcnReoExecName(st.exec_status), "Exec"),
                          TraceLoggingUInt16(st.exec_time, "ExecTime"), TraceLoggingHexUInt32(st.timestamp, "Timestamp"),
                          TraceLoggingHexUInt32(st.info0, "Info0"), TraceLoggingBoolean(pending, "Pending"),
                          TraceLoggingBinary(entry, WcnReoStatusBytes, "Raw112"));
    }
    if (upto > dma->reo_raw_logged) dma->reo_raw_logged = upto;
    TraceLoggingWrite(WcnTrace, "ReoUnexpected", TraceLoggingString(point, "Point"),
                      TraceLoggingUInt32(written, "Written"), TraceLoggingUInt32(dma->reo_status_taken, "Taken"),
                      TraceLoggingUInt32(dma->reo_unexpected, "Unexpected"));
}

/* M7-1 (build/notes/reo-cmd.md): reads only. tp of REO_CMD and hp of REO_STATUS from the slots the card writes after
   each ring (ring_cpu + entries * words * 4), and 0x3020 (REO_CMD hp) and 0x30ac (REO_STATUS tp) of the REO block
   through CeAccess, which writes nothing but the window selector 0x310C. AllZero: all four 0. M7-2: AsExpected: the
   card took what we put (tp slot = 0x3020 = reo_cmd_hp) and wrote one status per command, which we consumed
   (hp slot = 0x30ac = reo_status_tp); before the command that is all zero. */
static void M7ReoProbe(WcnCeMmio *io, WcnM2 *s, const char *point)
{
    WcnM3bDma *dma = &s->m3b_dma;
    const WcnDpRingSpec *cmd = &DpRings[M7RingReoCmd], *st = &DpRings[M7RingReoStatus];
    uint32_t cmd_tp = 0, st_hp = 0, cmd_hp = 0, st_tp = 0;
    BOOLEAN layout = cmd->id == WCN_HAL_SRNG_RING_ID_REO_CMD && st->id == WCN_HAL_SRNG_RING_ID_REO_STATUS &&
                     cmd->head == M7RegReoCmdHp && st->head + 4 == M7RegReoStatusTp &&
                     cmd->words == WcnReoCmdWords && st->words == WcnReoStatusWords &&
                     dma->ring_cpu[M7RingReoCmd] && dma->ring_cpu[M7RingReoStatus];
    BOOLEAN read = FALSE, zero, expected;
    int written = 0;
    if (layout) {
        cmd_tp = M5cHead(dma, M7RingReoCmd);
        st_hp = M5cHead(dma, M7RingReoStatus);
        read = CeAccess(io, M7RegReoCmdHp, &cmd_hp, FALSE) && CeAccess(io, M7RegReoStatusTp, &st_tp, FALSE);
        written = WcnReoDstWritten(st_hp, (uint32_t)st->entries * st->words, st->words);
    }
    zero = layout && read && !cmd_tp && !st_hp && !cmd_hp && !st_tp;
    expected = layout && read && cmd_tp == dma->reo_cmd_hp && cmd_hp == dma->reo_cmd_hp &&
               st_hp == dma->reo_status_tp && st_tp == dma->reo_status_tp;
    dma->reo_last_zero = zero;
    dma->reo_last_expected = expected;   /* M7-4: M7ReoBatch goes on only from here */
    ++dma->reo_probes;
    if (!zero) ++dma->reo_nonzero;
    if (!expected) ++dma->reo_not_expected;
    if (written < 0) ++dma->reo_hp_bad;
    TraceLoggingWrite(WcnTrace, "ReoRingProbe", TraceLoggingString(point, "Point"),
                      TraceLoggingBoolean(layout, "Layout"), TraceLoggingBoolean(read, "Read"),
                      TraceLoggingHexUInt32(cmd_tp, "CmdTpSlot"), TraceLoggingHexUInt32(st_hp, "StatusHpSlot"),
                      TraceLoggingHexUInt32(cmd_hp, "CmdHp3020"), TraceLoggingHexUInt32(st_tp, "StatusTp30ac"),
                      TraceLoggingInt32(written, "StatusEntries"),
                      TraceLoggingUInt32(dma->reo_pending.count, "Pending"), TraceLoggingBoolean(zero, "AllZero"),
                      TraceLoggingHexUInt32(dma->reo_cmd_hp, "ExpectedCmd"),
                      TraceLoggingHexUInt32(dma->reo_status_tp, "ExpectedStatus"),
                      TraceLoggingBoolean(expected, "AsExpected"));
    if (written >= 0) M7ReoStatusRaw(dma, (unsigned)written, point);
}

/* M7-4 (build/notes/reo-cmd.md): REO commands back to back from the next free entry of REO_CMD (its number, written
   at M3b, is kept), all of them pending, barrier, one hp write to 0x3020. Then the hp slot of REO_STATUS every 10 ms,
   M7ReoPolls at most (1 s), until there is one status per command. Each status raw (112 bytes) and parsed; the ones
   that answer our pending numbers in any order are consumed, tp once to 0x30ac. Anything else (a number not ours, another kind
   or queue, more statuses than commands) stays raw (M7ReoStatusRaw) and is "ReoUnexpected". Nothing is sent again.
   Only when the probe just before found both rings where we left them. Returns "Success" when every status is a
   Success of its command, otherwise why not. GET_QUEUE_STATS statuses also go out as ReoQueueStats with our count. */
typedef struct { unsigned kind, tid, window, ssn_valid, ssn; } M7ReoJob;   /* window..ssn: WcnReoUpdateBa (M7-5) */

/* M7-5: a word of a REO queue descriptor as host memory holds it (info0 at 8: BA window, info1 at 12: SSN;
   wmi_m5a2.c). GET_QUEUE_STATS_STATUS has no window field (qwzreg.h:10165-10182); REO may keep the descriptor in
   its cache, so this is an observation only. */
static uint32_t M7QdescWord(const WcnM3bDma *dma, unsigned tid, unsigned offset)
{
    const volatile uint8_t *p;
    if (!dma->reo_cpu || tid >= WcnReoQueues || offset > WcnReoQueueBytes - 4) return 0;
    p = dma->reo_cpu + WcnM5a2QdescOffset(tid) + offset;
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}
enum { M7ReoJobsMax = WcnReoQueues + 1 };

static const char *M7ReoChunk(WcnCeMmio *io, WcnM2 *s, const WcnM5c *c, const M7ReoJob *job, unsigned n,
                              const char *point, unsigned *ok_count, unsigned *us)
{
    WcnM3bDma *dma = &s->m3b_dma;
    const WcnDpRingSpec *cmd = &DpRings[M7RingReoCmd], *st = &DpRings[M7RingReoStatus];
    const uint32_t cmd_ring = (uint32_t)cmd->entries * cmd->words, st_ring = (uint32_t)st->entries * st->words;
    uint8_t *ring = dma->ring_cpu[M7RingReoCmd];
    const uint8_t *status = dma->ring_cpu[M7RingReoStatus];
    uint32_t hp = 0, new_hp = 0, cmd_tp = 0;
    unsigned nums[M7ReoJobsMax], first = 0, polls = 0, i, have = 0, taken = 0, ok = 0;
    int written = 0;
    uint64_t start = 0;
    BOOLEAN sent = FALSE, tp_written = FALSE, unexpected = FALSE, failed = FALSE;
    const char *result = NULL;
    LARGE_INTEGER delay;
    *ok_count = 0;
    *us = 0;
    if (!n || n > M7ReoJobsMax || !ring || !status) result = "ReoBadBatch";
    else if (!dma->reo_last_expected || dma->reo_pending.count) result = "ReoNotExpected";
    else if (!dma->reo_cpu || !dma->reo_dma) result = "ReoBadAddr";
    if (!result) {
        cmd_tp = M5cHead(dma, M7RingReoCmd);
        if (WcnReoSrcFree(dma->reo_cmd_hp, cmd_tp, cmd_ring, cmd->words) < n) result = "ReoCmdFull";
        first = dma->reo_status_tp / st->words;
        if (dma->reo_status_tp % st->words || WcnReoChunk(first, st->entries, n) != n) result = "ReoStatusWrap";
    }
    for (i = 0; !result && i < n; ++i) {
        unsigned at = (dma->reo_cmd_hp / cmd->words + i) % cmd->entries;
        uint8_t *entry = ring + (size_t)at * WcnReoCmdBytes;
        uint64_t qdesc = (uint64_t)dma->reo_dma + WcnM5a2QdescOffset(job[i].tid);
        if (job[i].tid >= WcnReoQueues || (qdesc >> 32) || (qdesc & 127)) { result = "ReoBadAddr"; break; }
        nums[i] = job[i].kind == WcnReoUpdatePn ? WcnReoCmdUpdatePn(entry, qdesc, 1) :
                  job[i].kind == WcnReoGetQueueStats ? WcnReoCmdQueueStats(entry, qdesc, 0) :
                  job[i].kind == WcnReoUpdateBa ? WcnReoCmdUpdateBa(entry, qdesc, job[i].window, (int)job[i].ssn_valid,
                                                                    job[i].ssn) : 0;
        if (nums[i] != at + 1) result = "ReoBadEntry";
        else if (!WcnReoPendingAdd(&dma->reo_pending, nums[i], job[i].kind, job[i].tid)) result = "ReoPendingRefused";
        TraceLoggingWrite(WcnTrace, "ReoCmd", TraceLoggingString(result ? result : "Send", "Step"),
                          TraceLoggingString(point, "Point"),
                          TraceLoggingString(job[i].kind == WcnReoUpdatePn ? "UpdatePn" :
                                             job[i].kind == WcnReoUpdateBa ? "UpdateBa" : "GetQueueStats", "Command"),
                          TraceLoggingUInt32(nums[i], "CmdNum"), TraceLoggingUInt32(job[i].tid, "Tid"),
                          TraceLoggingUInt32(job[i].window, "Window"), TraceLoggingUInt32(job[i].ssn_valid, "SsnValid"),
                          TraceLoggingUInt32(job[i].ssn, "Ssn"),
                          TraceLoggingBoolean(FALSE, "Clear"), TraceLoggingHexUInt64(qdesc, "Qdesc"),
                          TraceLoggingUInt32(at, "Entry"), TraceLoggingUInt32(dma->reo_pending.count, "Pending"),
                          TraceLoggingBinary(entry, WcnReoCmdBytes, "Raw48"));
    }
    if (result) {
        WcnReoPendingReset(&dma->reo_pending);   /* hp not moved: the card reads none of them */
    } else {
        new_hp = (dma->reo_cmd_hp + n * cmd->words) % cmd_ring;
        KeMemoryBarrier();                       /* the entries and the pending numbers before hp */
        start = QpcMicroseconds();
        sent = CeWrite(io, M7RegReoCmdHp, new_hp);
        if (!sent) result = "MmioFailed";
        else dma->reo_cmd_hp = new_hp;
    }
    if (sent) {
        for (;;) {
            hp = M5cHead(dma, M7RingReoStatus);
            written = WcnReoAvailable(hp, dma->reo_status_tp, st_ring, st->words);
            if (written >= 0) written += (int)first;
            if (written < 0 || (unsigned)written >= first + n || polls >= M7ReoPolls) break;
            ++polls;
            delay.QuadPart = -10000LL * M7ReoPollMs;
            KeDelayExecutionThread(KernelMode, FALSE, &delay);
        }
        *us = (unsigned)(QpcMicroseconds() - start);
        if (written < 0) {
            result = "ReoBadHp";                 /* nothing is read through it (CLAUDE.md 5) */
            ++dma->reo_hp_bad;
        } else if ((unsigned)written > first) {
            have = (unsigned)written - first;
        }
    }
    KeMemoryBarrier();                           /* hp before the entries */
    for (i = 0; i < have && i < n; ++i) {
        const uint8_t *entry = status + (size_t)(first + i) * WcnReoStatusBytes;
        WcnReoStatus r;
        unsigned kind = 0, queue = 0;
        int parsed = WcnReoStatusParse(entry, WcnReoStatusBytes, &r);
        unsigned j = 0;
        BOOLEAN pending, ours;
        while (j < n && nums[j] != r.cmd_num) ++j;
        pending = parsed == WcnReoStatusOk && j < n &&
                  r.tag == (job[j].kind == WcnReoGetQueueStats ? WCN_HAL_REO_GET_QUEUE_STATS_STATUS :
                                                                  WCN_HAL_REO_UPDATE_RX_REO_QUEUE_STATUS) &&
                  WcnReoPendingTake(&dma->reo_pending, r.cmd_num, &kind, &queue) != 0;
        ours = pending && kind == job[j].kind && queue == job[j].tid;
        TraceLoggingWrite(WcnTrace, "ReoStatusRaw", TraceLoggingString(point, "Point"),
                          TraceLoggingUInt32(first + i, "Entry"), TraceLoggingInt32(parsed, "Parse"),
                          TraceLoggingHexUInt16(r.tag, "Tag"), TraceLoggingString(WcnReoStatusTagName(r.tag), "TagName"),
                          TraceLoggingUInt16(r.length, "Length"), TraceLoggingUInt16(r.cmd_num, "CmdNum"),
                          TraceLoggingString(WcnReoExecName(r.exec_status), "Exec"),
                          TraceLoggingUInt16(r.exec_time, "ExecTime"), TraceLoggingHexUInt32(r.timestamp, "Timestamp"),
                          TraceLoggingHexUInt32(r.info0, "Info0"), TraceLoggingBoolean(pending, "Pending"),
                          TraceLoggingUInt32(queue, "Tid"), TraceLoggingBinary(entry, WcnReoStatusBytes, "Raw112"));
        if (!ours) {                             /* this one and the rest stay where they are, raw below */
            unexpected = TRUE;
            break;
        }
        ++taken;
        if (r.exec_status) failed = TRUE;
        else ++ok;
        if (job[j].kind == WcnReoGetQueueStats) {
            uint64_t pn = (uint64_t)r.pn[0] | (uint64_t)r.pn[1] << 32;
            if (job[j].tid == 0) dma->reo_qs_pn[0] = pn;
            if (job[j].tid == WcnReoQueues - 1) dma->reo_qs_pn[1] = pn;
            if (job[j].tid == 0) {
                dma->reo_qs_ok = r.exec_status == 0;
                dma->reo_qs_mpdu = r.num_mpdu;
                dma->reo_qs_msdu = r.num_msdu;
            }
            TraceLoggingWrite(WcnTrace, "ReoQueueStats", TraceLoggingUInt32(job[j].tid, "Tid"),
                              TraceLoggingUInt16(r.cmd_num, "CmdNum"),
                              TraceLoggingString(WcnReoExecName(r.exec_status), "Exec"),
                              TraceLoggingUInt8(r.exec_status, "ExecStatus"), TraceLoggingUInt16(r.exec_time, "ExecTime"),
                              TraceLoggingHexUInt32(r.timestamp, "Timestamp"), TraceLoggingUInt32(*us / 1000, "Ms"),
                              TraceLoggingUInt32(*us, "Us"),
                              TraceLoggingUInt16(r.ssn, "Ssn"), TraceLoggingUInt16(r.cur_idx, "CurIdx"),
                              TraceLoggingHexUInt32(r.pn[0], "Pn0"), TraceLoggingHexUInt32(r.pn[1], "Pn1"),
                              TraceLoggingHexUInt32(r.pn[2], "Pn2"), TraceLoggingHexUInt32(r.pn[3], "Pn3"),
                              TraceLoggingUInt64(pn, "Pn01"),
                              /* the host check of the same peer at the same moment (M6 step 5) */
                              TraceLoggingUInt64(WcnPnLast(&c->pn, 0), "HostPnLastPtk"),
                              TraceLoggingHexUInt32(r.enqueue_ts, "LastEnqueueTs"),
                              TraceLoggingHexUInt32(r.dequeue_ts, "LastDequeueTs"),
                              TraceLoggingBinary(r.bitmap, sizeof(r.bitmap), "RxBitmap"),
                              TraceLoggingUInt32(r.mpdu_count, "MpduCount"), TraceLoggingUInt32(r.msdu_count, "MsduCount"),
                              TraceLoggingUInt32(r.timeout_count, "TimeoutCount"),
                              TraceLoggingUInt32(r.fdtb_count, "FdtbCount"),
                              TraceLoggingUInt32(r.duplicate_count, "DuplicateCount"),
                              TraceLoggingUInt32(r.fio_count, "FioCount"), TraceLoggingUInt32(r.bar_count, "BarCount"),
                              TraceLoggingUInt32(r.num_mpdu, "NumMpdu"), TraceLoggingUInt32(r.num_msdu, "NumMsdu"),
                              TraceLoggingUInt32(r.total_bytes, "TotalBytes"),
                              TraceLoggingUInt32(r.late_rx_mpdu, "LateRxMpdu"),
                              TraceLoggingUInt32(r.window_jump_2k, "WindowJump2k"),
                              TraceLoggingHexUInt32(r.info4, "Info4"), TraceLoggingUInt32(r.looping, "Looping"),
                              TraceLoggingHexUInt32(M7QdescWord(dma, job[j].tid, 8), "QdescInfo0"),
                              TraceLoggingHexUInt32(M7QdescWord(dma, job[j].tid, 12), "QdescInfo1"),
                              /* our count of TID 0 (M7Tid0, from mpdu_start since M7-4) */
                              TraceLoggingUInt32(c->tid0_mpdu, "OurTid0Mpdu"), TraceLoggingUInt32(c->tid0_msdu, "OurTid0Msdu"),
                              TraceLoggingUInt32(c->tid0_group, "OurTid0Group"),
                              TraceLoggingUInt32(c->tid0_null, "OurTid0QosNull"), TraceLoggingUInt32(c->nonqos, "OurNonQos"));
        }
    }
    if (taken) {
        uint32_t tp = ((first + taken) * st->words) % st_ring;
        tp_written = CeWrite(io, M7RegReoStatusTp, tp);
        if (tp_written) {
            dma->reo_status_tp = tp;
            dma->reo_status_taken = tp / st->words;
            dma->reo_raw_logged = dma->reo_status_seen = dma->reo_status_taken;
            if (!tp) ++dma->reo_turns;
        }
    }
    if (written >= 0 && have > taken)
        M7ReoStatusRaw(dma, hp / st->words, point);
    if (!result) {
        if (unexpected || have > n) result = "ReoUnexpected";
        else if (have < n) result = "ReoNoStatus";
        else if (failed) result = "ReoFailed";
        else if (!tp_written) result = "MmioFailed";
        else result = "Success";
    }
    *ok_count = ok;
    TraceLoggingWrite(WcnTrace, "ReoCmdResult", TraceLoggingString(point, "Point"), TraceLoggingString(result, "Result"),
                      TraceLoggingBoolean(sent, "Sent"), TraceLoggingUInt32(n, "Commands"),
                      TraceLoggingUInt32(have, "Statuses"), TraceLoggingUInt32(ok, "Success"),
                      TraceLoggingUInt32(*us / 1000, "Ms"), TraceLoggingUInt32(*us, "Us"), TraceLoggingUInt32(polls, "Polls"),
                      TraceLoggingHexUInt32(cmd_tp, "CmdTpBefore"), TraceLoggingHexUInt32(new_hp, "CmdHp"),
                      TraceLoggingHexUInt32(hp, "StatusHpSlot"), TraceLoggingInt32(written, "StatusEntries"),
                      TraceLoggingBoolean(tp_written, "TpWritten"), TraceLoggingHexUInt32(dma->reo_status_tp, "StatusTp"),
                      TraceLoggingUInt32(dma->reo_turns, "Turns"),
                      TraceLoggingUInt32(dma->reo_pending.count, "Pending"));
    return result;
}

static const char *M7ReoBatch(WcnCeMmio *io, WcnM2 *s, const WcnM5c *c, const M7ReoJob *job, unsigned n,
                              const char *point, unsigned *ok_count, unsigned *us)
{
    const WcnDpRingSpec *st = &DpRings[M7RingReoStatus];
    *ok_count = *us = 0;
    if (!n || n > M7ReoJobsMax || !st->words) return "ReoBadBatch";
    while (n) {
        unsigned ok, elapsed;
        unsigned part = WcnReoChunk(s->m3b_dma.reo_status_tp / st->words, st->entries, n);
        const char *result;
        if (!part) return "ReoBadBatch";
        result = M7ReoChunk(io, s, c, job, part, point, &ok, &elapsed);
        *ok_count += ok;
        *us += elapsed;
        if (strcmp(result, "Success")) return result;
        job += part;
        n -= part;
        if (n) M7ReoProbe(io, s, point);
    }
    return "Success";
}

/* M7-4 p.1: PN check of REO on TID 0..15 after the PTK is in the card, before AUTHORIZE, as qwz
   (qwz_dp_peer_rx_pn_replay_config, qwz.c:23299, pairwise only; TID 16 stays off). FALSE: the stage stops. */
static BOOLEAN M7ReoPnEnable(WcnCeMmio *io, WcnM2 *s, const WcnM5c *c)
{
    WcnM3bDma *dma = &s->m3b_dma;
    M7ReoJob job[WcnReoQueues - 1];
    for (unsigned i = 0; i < ARRAYSIZE(job); ++i) {
        job[i].kind = WcnReoUpdatePn;
        job[i].tid = i;
    }
    dma->reo_pn_done = TRUE;
    M7ReoProbe(io, s, "BeforePn");
    dma->reo_pn_result = M7ReoBatch(io, s, c, job, ARRAYSIZE(job), "Pn", &dma->reo_pn_ok, &dma->reo_pn_us);
    M7ReoProbe(io, s, "AfterPn");
    return !strcmp(dma->reo_pn_result, "Success") && dma->reo_pn_ok == ARRAYSIZE(job) &&
           dma->reo_pn_us <= (unsigned)M7ReoPolls * M7ReoPollMs * 1000u;
}

/* M7-4 p.2: after ping, link up: GET_QUEUE_STATS of TID 0 and TID 16 without CLEAR (M7-2 had TID 0 only). */
static void M7ReoQueueStats(WcnCeMmio *io, WcnM2 *s, const WcnM5c *c)
{
    WcnM3bDma *dma = &s->m3b_dma;
    static const M7ReoJob job[2] = {{WcnReoGetQueueStats, 0}, {WcnReoGetQueueStats, WcnReoQueues - 1}};
    dma->reo_cmd_result = M7ReoBatch(io, s, c, job, ARRAYSIZE(job), "Stats", &dma->reo_qs_count, &dma->reo_qs_us);
    dma->reo_cmd_ms = dma->reo_qs_us / 1000;
}

/* M7-3: what the disconnect needs of M3bRun's state, polled without the stage machine. */
typedef struct {
    WcnCeMmio *io;
    WcnHostController *host;
    WcnM2 *s;
    WcnHtc *htc;
    WcnWmi *wmi;
    WcnM4dState *scan;
    WcnM5c *c;
    unsigned *traced;
    uint64_t start, start_us;            /* BootMilliseconds for the waits, QpcMicroseconds for the Ms fields (M7-4) */
    const char *failed;
    const char *abort;                   /* SysErr, MhiNotReady, Cancelled, HostEvent, CeFailed: the rest is skipped */
} WcnM7Ctx;

static void M7Stop(WcnM7Ctx *x, const char *step, uint32_t status, const char *result,
                   const uint8_t *frame, ULONG frame_bytes)
{
    if (status && !x->failed) x->failed = result;
    TraceLoggingWrite(WcnTrace, "M7Stop", TraceLoggingString(step, "Step"), TraceLoggingHexUInt32(status, "Status"),
                      TraceLoggingString(result, "Result"),
                      TraceLoggingUInt32((ULONG)((QpcMicroseconds() - x->start_us) / 1000), "Ms"),
                      TraceLoggingUInt32((ULONG)(QpcMicroseconds() - x->start_us), "Us"),
                      TraceLoggingUInt16(x->htc->endpoints[x->htc->wmi].credits, "WmiCredits"),
                      TraceLoggingBinary(frame, frame_bytes, "Frame"));
}

static void M7Timeout(const WcnM7Ctx *x, const char *step, uint64_t since, ULONG limit_ms)
{
    TraceLoggingWrite(WcnTrace, "StopStepTimeout", TraceLoggingString(step, "Step"),
                      TraceLoggingUInt32((ULONG)(BootMilliseconds() - since), "WaitedMs"),
                      TraceLoggingUInt32(limit_ms, "LimitMs"),
                      TraceLoggingUInt32((ULONG)(BootMilliseconds() - x->start), "Ms"));
}

/* One pass: MHI state, host events (SYS_ERR), CE receives. FALSE sets x->abort. */
static BOOLEAN M7Pump(WcnM7Ctx *x)
{
    WcnAdapter *a = x->io->adapter;
    WcnM3bStage stage = M5aWait;
    WcnBootResult ready = M1ReadyObserved(a, x->s);
    WcnEvent event;
    WcnResult polled;
    int ce;
    if (ready != WcnComplete) {
        x->abort = ready == WcnCancelled ? "Cancelled" : "MhiNotReady";
        return FALSE;
    }
    polled = WcnPollHostEvent(x->host, &a->bar.registers, 0, &event);
    if (polled == WcnOk && WcnMhiControlEventIsSysErr(&event)) {
        ++x->s->load_sys_err;
        TraceLoggingWrite(WcnTrace, "M7SysErrEvent", TraceLoggingBinary(&event, sizeof(event), "Event"));
        x->abort = "SysErr";
        return FALSE;
    }
    if (polled != WcnOk && polled != WcnMissing) {
        x->abort = "HostEvent";
        return FALSE;
    }
    ce = M3bPollCe(x->io, x->s, x->htc, x->wmi, &stage, x->scan, x->traced);
    if (ce < 0 || ce == 2) {
        x->abort = "CeFailed";
        return FALSE;
    }
    if (!ce) M1Wait(a);
    return TRUE;
}

/* Pumps until *flag or the limit; TRUE if the flag came. A timeout gives StopStepTimeout. */
static BOOLEAN M7WaitFor(WcnM7Ctx *x, const BOOLEAN *flag, const char *step, uint64_t since, ULONG limit_ms)
{
    while (!*flag) {
        if (BootMilliseconds() - since >= limit_ms) {
            M7Timeout(x, step, since, limit_ms);
            return FALSE;
        }
        if (!M7Pump(x)) return FALSE;
    }
    return TRUE;
}

/* s->body (bytes) to the WMI endpoint; a missing credit is waited for until since + limit_ms. */
static BOOLEAN M7Send(WcnM7Ctx *x, unsigned bytes, const char *step, uint64_t since, ULONG limit_ms)
{
    for (;;) {
        WcnResult sent = bytes ? M3bSend(x->io, x->s, x->htc, x->htc->wmi, bytes, x->traced, FALSE) : WcnInvalid;
        if (sent == WcnOk) {
            TraceLoggingWrite(WcnTrace, "M7Cmd", TraceLoggingString(step, "Step"), TraceLoggingUInt32(bytes, "Bytes"),
                              TraceLoggingBinary(x->s->body, bytes, "Body"));   /* no key in these commands */
            return TRUE;
        }
        if (sent != WcnMissing || BootMilliseconds() - since >= limit_ms) {
            TraceLoggingWrite(WcnTrace, "M7SendFailed", TraceLoggingString(step, "Step"),
                              TraceLoggingUInt32(sent, "Result"), TraceLoggingUInt32(bytes, "Bytes"),
                              TraceLoggingUInt16(x->htc->endpoints[x->htc->wmi].credits, "WmiCredits"));
            return FALSE;
        }
        if (!M7Pump(x)) return FALSE;
    }
}

/* M7-3: orderly disconnect at the end of the window (wmi-mgmt.md, ath12k order without VDEV_DELETE): data sends
   stopped, DEAUTH, PEER_DELETE, VDEV_DOWN, VDEV_STOP. Every wait has its limit, a timeout goes on to the next step,
   nothing is repeated. DMA, REO queues, keys, QMI/MHI and Bus Master stay as they are. */
static void M7Disconnect(WcnM7Ctx *x, unsigned reason)
{
    WcnAdapter *a = x->io->adapter;
    WcnM2 *s = x->s;
    WcnM4dState *d = x->scan;
    const uint8_t *bssid = s->m5a_bss.bssid;
    uint8_t *frame = s->m3b_dma.mgmt_cpu;  /* slot 0 */
    unsigned pending = 0, in_flight = 0, pending0, in_flight0, bytes;
    uint32_t st;
    uint64_t t;
    const char *tx_stop = NULL;
    KIRQL irql;
    x->start = BootMilliseconds();
    x->start_us = QpcMicroseconds();
    d->m7_active = TRUE;
    d->m7_raw = M7RawMax;
    d->m7_compl_seen = d->m7_unmap_seen = d->m7_del_seen = d->m7_stopped_seen = FALSE;

    /* 1: no new NBL, frames already taken go out, their TCL completions <= 500 ms */
    TxClose(a);
    KeAcquireSpinLock(&a->tx_lock, &irql);
    pending0 = a->txq.pending_count;
    in_flight0 = a->txq.in_flight;
    KeReleaseSpinLock(&a->tx_lock, irql);
    t = BootMilliseconds();
    for (;;) {
        if (!tx_stop) tx_stop = M5cTxSubmit(x->io, s, x->c, &d->map);
        if (!tx_stop) tx_stop = M5cTxCompletions(x->io, s, x->c);
        KeAcquireSpinLock(&a->tx_lock, &irql);
        pending = a->txq.pending_count;
        in_flight = a->txq.in_flight;
        KeReleaseSpinLock(&a->tx_lock, irql);
        if (tx_stop || (!pending && !in_flight)) break;
        if (BootMilliseconds() - t >= M7TxDrainMs) {
            M7Timeout(x, "StopData", t, M7TxDrainMs);
            break;
        }
        if (!M7Pump(x)) break;
    }
    TraceLoggingWrite(WcnTrace, "M7StopData", TraceLoggingUInt32(pending0, "PendingBefore"),
                      TraceLoggingUInt32(in_flight0, "InFlightBefore"), TraceLoggingUInt32(pending, "Pending"),
                      TraceLoggingUInt32(in_flight, "InFlight"), TraceLoggingString(tx_stop ? tx_stop : "", "TxStop"));
    st = x->abort ? M7StAborted : tx_stop ? M7StTxError : (pending || in_flight) ? M7StTimeout : 0;
    M7Stop(x, "StopData", st, x->abort ? x->abort : tx_stop ? tx_stop : st ? "Timeout" : "Ok", NULL, 0);

    /* 2: DEAUTH reason 3 through MGMT_TX_SEND as the AUTH frame of M5b, MGMT_TX_COMPLETION <= 1 s */
    if (!x->abort) {
        unsigned n = (unsigned)WcnM7DeauthFrame(bssid, a->mac, reason, frame, WcnM5bFrameMax);
        KeMemoryBarrier();               /* the frame before the command that points at it */
        bytes = n ? (unsigned)WcnM5bMgmtSendBody(0, M7DeauthDesc, s->m3b_dma.mgmt_dma, frame, n, s->body,
                                                 sizeof(s->body)) : 0;
        t = BootMilliseconds();
        if (!M7Send(x, bytes, "Deauth", t, M7DeauthMs)) {
            st = x->abort ? M7StAborted : M7StSendFailed;
        } else if (!M7WaitFor(x, &d->m7_compl_seen, "Deauth", t, M7DeauthMs)) {
            st = x->abort ? M7StAborted : M7StTimeout;
        } else {
            st = d->m7_compl.status;
        }
        M7Stop(x, "Deauth", st, x->abort ? x->abort : st == M7StSendFailed ? "SendFailed" :
               st == M7StTimeout ? "Timeout" : st ? "TxStatus" : "Ok", frame, n);
    }

    /* 3: PEER_DELETE -> HTT PEER_UNMAP <= 3 s -> PEER_DELETE_RESP <= 3 s; the REO queues of M5a2 stay */
    if (!x->abort) {
        BOOLEAN sent;
        bytes = (unsigned)WcnM7PeerDeleteBody(0, bssid, s->body, sizeof(s->body));
        t = BootMilliseconds();
        sent = M7Send(x, bytes, "PeerDelete", t, M7UnmapMs);
        M7Stop(x, "PeerDelete", sent ? 0 : x->abort ? M7StAborted : M7StSendFailed,
               sent ? "Ok" : x->abort ? x->abort : "SendFailed", NULL, 0);
        if (sent) {
            st = M7WaitFor(x, &d->m7_unmap_seen, "PeerUnmap", t, M7UnmapMs) ? 0 : x->abort ? M7StAborted : M7StTimeout;
            M7Stop(x, "PeerUnmap", st, x->abort ? x->abort : st ? "Timeout" : "Ok", NULL, 0);
            if (!x->abort) {
                t = BootMilliseconds();
                st = M7WaitFor(x, &d->m7_del_seen, "PeerDeleteResp", t, M7DeleteRespMs) ? 0 :
                     x->abort ? M7StAborted : M7StTimeout;
                M7Stop(x, "PeerDeleteResp", st, x->abort ? x->abort : st ? "Timeout" : "Ok", NULL, 0);
            }
        }
    }

    /* 4: VDEV_DOWN (no answer), VDEV_STOP -> VDEV_STOPPED <= 1 s; no VDEV_DELETE */
    if (!x->abort) {
        BOOLEAN sent;
        bytes = (unsigned)WcnM7VdevDownBody(0, s->body, sizeof(s->body));
        t = BootMilliseconds();
        sent = M7Send(x, bytes, "VdevDown", t, M7StoppedMs);
        M7Stop(x, "VdevDown", sent ? 0 : x->abort ? M7StAborted : M7StSendFailed,
               sent ? "Ok" : x->abort ? x->abort : "SendFailed", NULL, 0);
    }
    if (!x->abort) {
        BOOLEAN sent;
        bytes = (unsigned)WcnM7VdevStopBody(0, s->body, sizeof(s->body));
        t = BootMilliseconds();
        sent = M7Send(x, bytes, "VdevStop", t, M7StoppedMs);
        M7Stop(x, "VdevStop", sent ? 0 : x->abort ? M7StAborted : M7StSendFailed,
               sent ? "Ok" : x->abort ? x->abort : "SendFailed", NULL, 0);
        if (sent) {
            st = M7WaitFor(x, &d->m7_stopped_seen, "VdevStopped", t, M7StoppedMs) ? 0 :
                 x->abort ? M7StAborted : M7StTimeout;
            M7Stop(x, "VdevStopped", st, x->abort ? x->abort : st ? "Timeout" : "Ok", NULL, 0);
        }
    }

    if (!x->abort) x->abort = x->failed;
    TraceLoggingWrite(WcnTrace, "M7StopSummary", TraceLoggingString(x->abort ? x->abort : "Done", "Result"),
                      TraceLoggingUInt32((ULONG)((QpcMicroseconds() - x->start_us) / 1000), "TotalMs"),
                      TraceLoggingUInt32((ULONG)(QpcMicroseconds() - x->start_us), "TotalUs"),
                      TraceLoggingUInt32(reason, "Reason"),
                      TraceLoggingBoolean(d->m7_compl_seen, "DeauthCompl"),
                      TraceLoggingUInt32(d->m7_compl.status, "DeauthStatus"),
                      TraceLoggingBoolean(d->m7_unmap_seen, "PeerUnmap"),
                      TraceLoggingUInt32(d->m7_unmap.peer_id, "UnmapPeerId"),
                      TraceLoggingBoolean(d->m7_del_seen, "PeerDeleteResp"),
                      TraceLoggingBoolean(d->m7_stopped_seen, "VdevStopped"),
                      TraceLoggingUInt32(d->m7_unmaps_other, "UnmapsOther"),
                      TraceLoggingUInt32(d->m7_del_other, "DeleteRespOther"),
                      TraceLoggingUInt32(d->m7_stopped_other, "StoppedOther"),
                      TraceLoggingUInt32(d->m7_bad, "Undecoded"),
                      TraceLoggingUInt32(d->deauths, "DeauthsFromAp"));
    d->m7_active = FALSE;
}

/* M7-5: the ADDBA Response of status (WcnBaRespFrame) by MGMT_TX in mgmt slot 1, desc_id 3, MGMT_TX_COMPLETION
   <= 1 s with status 0. NULL: sent and acknowledged, otherwise the stop. *n: the bytes of the frame (logged).
   0.7.0.64 (H1): the refusal of a delayed request goes the same way. */
static const char *M7AddbaResp(WcnM7Ctx *x, const WcnBaAction *req, uint16_t status, uint8_t *frame, unsigned *n,
                               uint32_t *compl_status, int32_t *ack_rssi)
{
    WcnM2 *s = x->s;
    WcnBaSeen *ba = &s->ba;
    WcnM3bDma *dma = &s->m3b_dma;
    unsigned bytes;
    uint64_t since;
    *n = frame ? (unsigned)WcnBaRespFrame(s->m5a_bss.bssid, x->io->adapter->mac, req, status, frame, WcnM5bFrameMax) : 0;
    KeMemoryBarrier();                   /* the frame before the command that points at it */
    bytes = *n ? (unsigned)WcnM5bMgmtSendBody(0, M7AddbaDesc, (uint64_t)dma->mgmt_dma + M7AddbaSlot * WcnM5bFrameMax,
                                              frame, *n, s->body, sizeof(s->body)) : 0;
    ba->compl_seen = FALSE;
    since = BootMilliseconds();
    if (!M7Send(x, bytes, "AddbaResp", since, M7AddbaComplMs)) return x->abort ? x->abort : "AddbaSendFailed";
    ++ba->resp_sent;
    if (!M7WaitFor(x, &ba->compl_seen, "AddbaResp", since, M7AddbaComplMs)) return x->abort ? x->abort : "AddbaNoCompl";
    *compl_status = ba->compl.status;
    *ack_rssi = (int32_t)ba->compl.ack_rssi;
    if (*compl_status) return "AddbaNoAck";
    ++ba->resp_acked;
    return NULL;
}

/* M7-5 (build/notes/reo-cmd.md, reviewer 13.12): the queue of M7BaFrame, between passes of M5aWait, in arrival
   order. ADDBA Request, TID not active, as qwz_rx_agg_start (qwz.c:24719) -> qwz_peer_rx_tid_setup on an active
   queue (23117-23143) -> ieee80211_addba_req_accept (input.c:3152): UPDATE_RX_QUEUE {window, SSN} (Success <= 1 s,
   qwz does not wait), PEER_REORDER_QUEUE_SETUP (ba_valid 1, window; no answer awaited, as qwz), ADDBA Response
   (WcnBaRespFrame) by MGMT_TX in mgmt slot 1, desc_id 3, MGMT_TX_COMPLETION <= 1 s with status 0. Repeat for an
   active TID (input.c:3069-3078): timer restart, no answer, AddbaRepeat (stop). DELBA of the originator for an
   active TID as qwz_rx_agg_stop (24741): UPDATE_RX_QUEUE window 1 without SSN, reorder setup window 1, session
   closed; then the stage stops (DelbaAfterResp). Another DELBA: counted only. Nothing is sent again.
   NULL: go on; otherwise the stop (also kept in ba->result). */
static const char *M7BaService(WcnM7Ctx *x)
{
    WcnM2 *s = x->s;
    WcnBaSeen *ba = &s->ba;
    WcnM3bDma *dma = &s->m3b_dma;
    const uint8_t *bssid = s->m5a_bss.bssid;
    const unsigned reo_limit_us = (unsigned)M7ReoPolls * M7ReoPollMs * 1000u;
    while (ba->queued && !ba->result && !x->abort) {
        WcnBaQueued q = ba->q[0];
        unsigned tid = q.a.tid & (M7BaTids - 1), ok = 0, reo_us = 0, n = 0, bytes;
        WcnBaTid *t = &ba->tid[tid];
        const char *what, *reo = "", *result = NULL;
        BOOLEAN reorder = FALSE;
        uint32_t compl_status = 0;
        int32_t ack_rssi = 0;
        uint64_t start_us = QpcMicroseconds(), since;
        uint8_t *frame = dma->mgmt_cpu ? dma->mgmt_cpu + M7AddbaSlot * WcnM5bFrameMax : NULL;
        M7ReoJob job = {0};
        if (ba->queued > 1) RtlMoveMemory(&ba->q[0], &ba->q[1], (ba->queued - 1) * sizeof(ba->q[0]));
        --ba->queued;
        job.kind = WcnReoUpdateBa;
        job.tid = tid;
        if (q.a.kind == WcnBaAddbaReq && t->active) {
            what = "AddbaRepeat";
            t->last_ms = BootMilliseconds();
            ++ba->repeats;
            result = "AddbaRepeat";
            TraceLoggingWrite(WcnTrace, "AddbaRepeat", TraceLoggingUInt32(tid, "Tid"),
                              TraceLoggingUInt8(q.a.token, "Token"), TraceLoggingUInt8(t->token, "ActiveToken"),
                              TraceLoggingUInt16(q.a.bufsz, "BufSize"), TraceLoggingUInt16(t->window, "ActiveWindow"),
                              TraceLoggingUInt16(q.a.ssn, "Ssn"), TraceLoggingUInt16(q.a.timeout, "Timeout"),
                              TraceLoggingUInt32((ULONG)(t->last_ms - t->start_ms), "SinceAcceptMs"),
                              TraceLoggingBinary(q.frame, q.bytes, "Frame"));
        } else if (q.a.kind == WcnBaAddbaReq && !q.a.policy) {
            /* 0.7.0.64 (H1): delayed Block Ack is refused as net80211 does (input.c:3102-3104, 3144-3148): status
               37, no REO command, no session; the stage goes on */
            what = "RefuseDelayed";
            ++ba->refused;
            result = M7AddbaResp(x, &q.a, WcnBaStatusRefused, frame, &n, &compl_status, &ack_rssi);
        } else if (q.a.kind == WcnBaAddbaReq) {
            what = "Accept";
            job.window = WcnBaWindow(q.a.bufsz);
            job.ssn_valid = 1;
            job.ssn = q.a.ssn & 0xFFF;
            M7ReoProbe(x->io, s, "BeforeBa");
            reo = M7ReoBatch(x->io, s, x->c, &job, 1, "Addba", &ok, &reo_us);
            if (strcmp(reo, "Success") || ok != 1 || reo_us > reo_limit_us) {
                ++ba->reo_failed;
                result = "ReoBaFailed";
            } else {
                bytes = (unsigned)WcnM5a2ReorderSetupBody(0, bssid, tid, (uint64_t)dma->reo_dma + WcnM5a2QdescOffset(tid),
                                                          1, job.window, s->body, sizeof(s->body));
                since = BootMilliseconds();
                reorder = M7Send(x, bytes, "BaReorderSetup", since, M7AddbaComplMs);
                if (!reorder) result = x->abort ? x->abort : "BaReorderSendFailed";
            }
            if (!result) result = M7AddbaResp(x, &q.a, WcnBaStatusSuccess, frame, &n, &compl_status, &ack_rssi);
            if (!result) {
                t->active = TRUE;
                t->token = q.a.token;
                t->policy = q.a.policy;
                t->window = (uint16_t)job.window;
                t->ssn = (uint16_t)job.ssn;
                t->timeout = q.a.timeout;
                t->start_ms = t->last_ms = BootMilliseconds();
                ba->active_mask |= (uint16_t)(1u << tid);
                ++ba->accepted;
            }
        } else if (t->active && q.a.initiator) {
            what = "Delba";
            ++ba->delba_rx;
            job.window = 1;
            M7ReoProbe(x->io, s, "BeforeDelba");
            reo = M7ReoBatch(x->io, s, x->c, &job, 1, "Delba", &ok, &reo_us);
            if (!strcmp(reo, "Success") && ok == 1) {
                bytes = (unsigned)WcnM5a2ReorderSetupBody(0, bssid, tid, (uint64_t)dma->reo_dma + WcnM5a2QdescOffset(tid),
                                                          1, 1, s->body, sizeof(s->body));
                since = BootMilliseconds();
                reorder = M7Send(x, bytes, "BaReorderSetup", since, M7AddbaComplMs);
            }
            t->active = FALSE;
            ba->active_mask &= (uint16_t)~(1u << tid);
            ++ba->closed;
            if (strcmp(reo, "Success") || ok != 1 || reo_us > reo_limit_us) {
                ++ba->reo_failed;
                result = "ReoBaFailed";
            } else {
                result = !reorder ? (x->abort ? x->abort : "BaReorderSendFailed") : "DelbaAfterResp";
            }
        } else {
            what = q.a.kind == WcnBaDelba ? "DelbaIgnored" : "Ignored";   /* no session for it (input.c:3334) */
            ++ba->delba_ignored;
        }
        TraceLoggingWrite(WcnTrace, "BaSession", TraceLoggingString(what, "Kind"),
                          TraceLoggingString(result ? result : "Ok", "Result"), TraceLoggingUInt32(tid, "Tid"),
                          TraceLoggingString(q.path == M7BaPathData ? "Data" : "MgmtRx", "Path"),
                          TraceLoggingUInt8(q.a.token, "Token"), TraceLoggingUInt16(q.a.bufsz, "BufSize"),
                          TraceLoggingUInt32(job.window, "Window"), TraceLoggingUInt16(q.a.ssn, "Ssn"),
                          TraceLoggingUInt16(q.a.timeout, "Timeout"), TraceLoggingUInt8(q.a.policy, "Immediate"),
                          TraceLoggingUInt8(q.a.amsdu, "Amsdu"), TraceLoggingUInt8(q.a.initiator, "Initiator"),
                          TraceLoggingUInt16(q.a.reason, "Reason"),
                          TraceLoggingUInt32((ULONG)(BootMilliseconds() - q.ms), "QueuedMs"),
                          TraceLoggingString(reo, "Reo"), TraceLoggingUInt32(reo_us, "ReoUs"),
                          TraceLoggingBoolean(reorder, "ReorderSent"), TraceLoggingUInt32(compl_status, "ComplStatus"),
                          TraceLoggingInt32(ack_rssi, "AckRssi"),
                          TraceLoggingUInt32((ULONG)(QpcMicroseconds() - start_us), "Us"),
                          TraceLoggingHexUInt32(M7QdescWord(dma, tid, 8), "QdescInfo0"),
                          TraceLoggingHexUInt32(M7QdescWord(dma, tid, 12), "QdescInfo1"),
                          TraceLoggingHexUInt16(ba->active_mask, "ActiveMask"),
                          TraceLoggingUInt32(ba->queued, "StillQueued"),
                          TraceLoggingBinary(q.frame, q.bytes, "Request"), TraceLoggingBinary(frame, n, "Response"));
        if (result) ba->result = result;
    }
    return ba->result;
}

/* Last point with live WMI/HTC and peer state. Never try a second disconnect
   after a failed step, and never drive R1-R4 past a failed disconnect. */
static void FinishLink(WcnCeMmio *io, WcnHostController *host, WcnM2 *s, WcnHtc *htc, WcnWmi *wmi,
                       WcnM4dState *scan, WcnM5c *data, unsigned *traced, BOOLEAN usable)
{
    WcnAdapter *a = io->adapter;
    WcnM7Ctx x = {0};
    s->m7_link = (BOOLEAN)(data->secured && data->m6.key == WcnM6KeyUp);
    if (WcnStopPlan(usable && !ProbeStopping(a) && !ProbeRemoved(a), a->mac_known, StopRequested(a),
                    s->m7_link, s->m7_disconnected) != WcnStopDisconnect) return;
    x.io = io;
    x.host = host;
    x.s = s;
    x.htc = htc;
    x.wmi = wmi;
    x.scan = scan;
    x.c = data;
    x.traced = traced;
    M7Disconnect(&x, WcnM7ReasonAuthLeave);
    s->m7_disconnected = (BOOLEAN)!x.abort;
}

static WcnBootResult M3bRun(WcnCeMmio *io, WcnHostController *host, WcnM2 *s)
{
    WcnAdapter *a = io->adapter;
    WcnBootResult exit_result = WcnComplete;
    WcnHtc htc = {0};
    WcnWmi wmi = {0};
    WcnM3bStage stage = HtcWaitReady;
    uint64_t deadline = BootMilliseconds() + 2000, m4a_stop = 0, m4c_stop = 0, m4b_wait = 0;
    unsigned traced = 0, m4a_next = 0, m4b_next = 0, m4b_events = 0, m4b_sys_err = 0;
    unsigned m4c_next = 0, m4c_steps = 0;
    WcnM4bInput m4b_in = {0};
    WcnM4cInput m4c_in = {0};
    uint8_t m4c_plan[WcnM4cSteps] = {0};
    WcnM4dState scan = {0};
    WcnM5c m5c = {0};
    unsigned m5a_next = 0, m5a2_next = 0, m5a2_qdesc = 0, m5b_next = 0, m5b_until_span = 0;
    BOOLEAN credit_wait_logged = FALSE;
    uint64_t m5a_until = 0, last_poll = 0;
    WcnQuiet ping_q = {0};          /* M7-7 p.3: the control window */
    scan.best_frame = s->m5a_frame;
    scan.assoc_frame = s->m5b_frame;
    scan.ba = &s->ba;
    scan.ssid = a->ssid;
    scan.ssid_len = a->ssid_len;

    while (stage != M3bDone) {
        WcnM3bStage before = stage;
        uint64_t pass = BootMilliseconds();
        WcnBootResult ready = M1ReadyObserved(a, s);
        WcnEvent event;
        WcnResult polled;
        unsigned ep = 0, bytes = 0;
        BOOLEAN received = FALSE;
        const char *command = NULL;
        if (last_poll && stage >= M4bSend && pass - last_poll > scan.gap_max_ms) {
            scan.gap_max_ms = (unsigned)(pass - last_poll);
            scan.gap_stage = stage;
        }
        last_poll = pass;
        if (ready != WcnComplete) {
            if (stage == M5aWait) {
                const char *why = ready == WcnCancelled ? "Cancelled" : "MhiNotReady";
                if (m5c.secured) M6StopTrace(why, &m5c, &scan, m4b_sys_err);
                M5cStopTrace(a, why, s, &m5c, &scan, m4b_sys_err);
            }
            return ready == WcnProgress ? WcnIoFailed : ready;
        }
        if (stage != M5aWait && StopRequested(a)) goto finish_link;
        if (stage >= M4aPrepare && !InterlockedCompareExchange(&a->mac_known, 0, 0)) {
            RtlCopyMemory(a->mac, wmi.mac, sizeof(a->mac));
            InterlockedExchange(&a->mac_known, 1);
            KeSetEvent(&a->started, IO_NO_INCREMENT, FALSE);
        }
        polled = WcnPollHostEvent(host, &a->bar.registers, 0, &event);
        if (polled == WcnOk && stage >= M4bSend) {
            BOOLEAN sys_err = WcnMhiControlEventIsSysErr(&event) != 0;
            ++m4b_events;
            if (sys_err) {
                ++m4b_sys_err;
                TraceLoggingWrite(WcnTrace, "M7SysErrEvent", TraceLoggingBinary(&event, sizeof(event), "Event"));
            }
            TraceLoggingWrite(WcnTrace, "M4bHostEvent", TraceLoggingUInt32(stage, "Stage"),
                              TraceLoggingUInt32(m4b_next, "Index"), TraceLoggingUInt32(m4c_next, "M4cIndex"),
                              TraceLoggingBoolean(sys_err, "SysErr"));
        }
        if (polled != WcnMissing && (polled != WcnOk || WcnMhiControlEventIsSysErr(&event))) {
            if (stage == M5aWait) {
                if (m5c.secured) M6StopTrace("HostEvent", &m5c, &scan, m4b_sys_err);
                M5cStopTrace(a, "HostEvent", s, &m5c, &scan, m4b_sys_err);
            }
            return WcnIoFailed;
        }

        switch (stage) {
        case HtcSendHtt:
        case HtcSendWmi:
            command = stage == HtcSendHtt ? "HTC connect HTT" : "HTC connect WMI";
            bytes = (unsigned)WcnHtcConnectBody(s->body, stage == HtcSendHtt ? WcnHtcHtt : WcnHtcWmi,
                                               htc.ready.credits);
            break;
        case HtcSetup:
            command = "HTC setup complete";
            bytes = 12;
            RtlZeroMemory(s->body, bytes);
            s->body[0] = 5;
            break;
        case WmiWaitService:
            if (WcnWmiCanInit(&wmi)) {
                unsigned phys = 0;
                for (uint32_t mask = wmi.phy_mask; mask; mask &= mask - 1) ++phys;
                TraceLoggingWrite(WcnTrace, "WmiServices",
                                  TraceLoggingBinary(wmi.services, sizeof(wmi.services), "BitmapLE32"),
                                  TraceLoggingUInt32(1, "HostRadios"),
                                  TraceLoggingString("WCN7850 single-pdev", "RadioSource"),
                                  TraceLoggingUInt32(phys, "PhyCount"),
                                  TraceLoggingHexUInt32(wmi.phy_mask, "PhyMask"),
                                  TraceLoggingUInt32(wmi.count, "MemoryRequests"),
                                  TraceLoggingBoolean(wmi.ext2 != 0, "ServiceReadyExt2"));
                if (!M3bPrepareDp(io, s)) return WcnIoFailed;
                M7ReoProbe(io, s, "DpInit");
                stage = WmiSendInit;
            }
            break;
        case WmiSendInit:
            command = "WMI INIT";
            ep = htc.wmi;
            bytes = (unsigned)WcnWmiInitBody(&wmi, s->body, sizeof(s->body));
            break;
        case WmiSendDbs:
            command = "WMI PDEV set DBS";
            ep = htc.wmi;
            bytes = (unsigned)WcnWmiDbsBody(s->body);
            break;
        case HttSendVersion:
            command = "HTT version request";
            ep = htc.htt;
            bytes = 4;
            RtlZeroMemory(s->body, bytes);
            break;
        case M4aPrepare:
            if (!M4aPrepareRings(s)) return WcnIoFailed;
            s->m3b_dma.m4a_published = TRUE;
            stage = M4aSend;
            break;
        case M4aSend:
            ep = htc.htt;
            bytes = (unsigned)M4aBody(s, m4a_next, s->body, &command);
            break;
        case M4aWait:
            if (BootMilliseconds() >= m4a_stop) {
                uint64_t seed = (uint64_t)KeQueryPerformanceCounter(NULL).QuadPart ^ KeQueryInterruptTime();
                M4bTxCompletion(s, htc.endpoints[htc.htt].tx_pipe, "M4a");
                TraceLoggingWrite(WcnTrace, "M4aStop", TraceLoggingUInt32(m4a_next, "HttSent"),
                                  TraceLoggingUInt32(M4aWaitMs, "WaitMs"));
                /* LRO hash seeds: random as arc4random_buf in qwz_wmi_pdev_lro_cfg; splitmix64 of the
                   performance counter (hash seed only, not a secret). */
                for (unsigned i = 0; i < WcnLroSeedWords; ++i) {
                    uint64_t z = (seed += 0x9E3779B97F4A7C15ull);
                    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
                    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
                    m4b_in.seeds[i] = (uint32_t)(z ^ (z >> 31));
                }
                if (!M4PrepareInputs(&wmi, &m4b_in, &m4c_in, m4c_plan, &m4c_steps)) return WcnIoFailed;
                stage = M4bSend;
            }
            break;
        case M4bSend:
            command = WcnM4bSequence[m4b_next].name;
            ep = WcnM4bSequence[m4b_next].path == WcnM4bWmi ? htc.wmi : htc.htt;
            bytes = (unsigned)WcnM4bBody(m4b_next, &m4b_in, s->body, sizeof(s->body));
            if (!bytes) return WcnIoFailed;
            if (ep == htc.wmi && !m4b_wait) m4b_wait = BootMilliseconds();
            break;
        case M4cSend:
            command = WcnM4cSequence[m4c_plan[m4c_next]].name;
            ep = htc.wmi;
            bytes = (unsigned)WcnM4cBody(m4c_plan[m4c_next], &m4c_in, s->body, sizeof(s->body));
            if (!bytes) return WcnIoFailed;
            if (!m4b_wait) m4b_wait = BootMilliseconds();
            break;
        case M4cWait:
            if (BootMilliseconds() >= m4c_stop) {
                M4bTxCompletion(s, htc.endpoints[htc.wmi].tx_pipe, "M4c");
                M4bTxCompletion(s, htc.endpoints[htc.htt].tx_pipe, "M4c");
                TraceLoggingWrite(WcnTrace, "M4cStop", TraceLoggingUInt32(m4b_next, "M4bSent"),
                                  TraceLoggingUInt32(m4c_next, "M4cSent"),
                                  TraceLoggingUInt32(m4c_steps, "M4cPlanned"),
                                  TraceLoggingUInt16(htc.endpoints[htc.wmi].credits, "WmiCredits"),
                                  TraceLoggingUInt16(htc.ready.credits, "WmiCreditsInitial"),
                                  TraceLoggingUInt32(m4b_events, "HostEvents"),
                                  TraceLoggingUInt32(m4b_sys_err, "SysErrEvents"),
                                  TraceLoggingUInt32(M4cWaitMs, "WaitMs"));
                stage = M4dSend;
            }
            break;
        case M4dSend: {
            uint32_t freqs[WcnWorldChannels];
            for (unsigned i = 0; i < WcnWorldChannels; ++i) freqs[i] = WcnWorldChannelMhz(i);
            command = "WMI START_SCAN passive world";
            ep = htc.wmi;
            bytes = (unsigned)WcnM4dStartScanBody(freqs, WcnWorldChannels, s->body, sizeof(s->body));
            if (!bytes) return WcnIoFailed;
            if (!m4b_wait) m4b_wait = BootMilliseconds();
            break;
        }
        case M4dWait: {
            uint64_t now = BootMilliseconds();
            BOOLEAN timed_out = now - scan.sent_ms >= M4dWaitMs;
            deadline = now + 5000;    /* the 25 s scan window replaces the 5 s stage limit */
            if (scan.done || timed_out) {
                M4bTxCompletion(s, htc.endpoints[htc.wmi].tx_pipe, "M4d");
                TraceLoggingWrite(WcnTrace, "M4dStop", TraceLoggingHexUInt32(scan.events, "ScanEvents"),
                                  TraceLoggingBoolean((scan.events & WcnScanEvStarted) != 0, "Started"),
                                  TraceLoggingBoolean((scan.events & WcnScanEvCompleted) != 0, "Completed"),
                                  TraceLoggingUInt32(scan.reason, "Reason"),
                                  TraceLoggingUInt32(scan.scan_events, "ScanEventCount"),
                                  TraceLoggingUInt32(scan.mgmt_rx, "MgmtRx"),
                                  TraceLoggingUInt32(scan.beacons, "Beacons"),
                                  TraceLoggingUInt32(scan.target[0], "TargetLink2"),
                                  TraceLoggingUInt32(scan.target[1], "TargetLink5"),
                                  TraceLoggingUInt32(scan.malformed, "Malformed"),
                                  TraceLoggingBoolean(timed_out && !scan.done, "TimedOut"),
                                  TraceLoggingUInt32((ULONG)(now - scan.sent_ms), "ElapsedMs"),
                                  TraceLoggingUInt16(htc.endpoints[htc.wmi].credits, "WmiCredits"),
                                  TraceLoggingUInt16(htc.ready.credits, "WmiCreditsInitial"),
                                  TraceLoggingUInt32(m4b_events, "HostEvents"),
                                  TraceLoggingUInt32(m4b_sys_err, "SysErrEvents"),
                                  TraceLoggingUInt32(scan.round, "Round"),
                                  TraceLoggingUInt32(scan.ssid_frames, "M5aSsidFrames"),
                                  TraceLoggingUInt32(scan.ce2_max, "Ce2MaxBacklog"),
                                  TraceLoggingUInt32(scan.ce2_stage, "Ce2MaxStage"),
                                  TraceLoggingUInt32(scan.gap_max_ms, "PollGapMaxMs"),
                                  TraceLoggingUInt32(scan.gap_stage, "PollGapStage"));
                if (!scan.done || !(scan.events & WcnScanEvCompleted)) {
                    /* the scan may still run: VDEV_START is not sent */
                    M5aStopTrace("ScanNotCompleted", &scan, &htc, 0, m4b_events, m4b_sys_err,
                             m5a2_next, s->m3b_dma.reo_dma);
                    goto finish_link;
                }
                if (!scan.best_found && scan.round == 0) {
                    /* one more scan with the same request, then stop (answer to proposal 3) */
                    scan.round = 1;
                    scan.done = FALSE;
                    scan.events = scan.reason = 0;
                    scan.scan_events = scan.mgmt_rx = scan.beacons = scan.malformed = 0;
                    scan.target[0] = scan.target[1] = 0;
                    TraceLoggingWrite(WcnTrace, "M5aRescan", TraceLoggingUInt32(scan.ssid_frames, "SsidFrames"),
                                      TraceLoggingUInt32(scan.ssid_rejected, "SsidRejected"));
                    stage = M4dSend;
                    break;
                }
                if (!scan.best_found) {
                    M5aStopTrace("NotFound", &scan, &htc, 0, m4b_events, m4b_sys_err,
                             m5a2_next, s->m3b_dma.reo_dma);
                    goto finish_link;
                }
                if (WcnM5aParseBss(s->m5a_frame, scan.best_len, scan.best_freq, &s->m5a_bss) != WcnBssOk)
                    return WcnIoFailed;   /* the copy was accepted before: cannot differ */
                WcnM5aDecide(&s->m5a_bss, &s->m5a_dec);
                M5aTraceChoice(s, &scan, WcnChainCount(m4c_in.tx_chain_mask), WcnChainCount(m4c_in.rx_chain_mask),
                               m4c_in.mbss_in_vdev_start != 0);
                {
                    /* M6: only WPA2-PSK with CCMP and without required PMF; anything else is not joined */
                    int rsn = WcnRsnCheck(s->m5a_bss.rsn_ie, s->m5a_bss.rsn_bytes);
                    TraceLoggingWrite(WcnTrace, "M6Rsn", TraceLoggingString(WcnRsnName(rsn), "Result"),
                                      TraceLoggingBoolean(rsn == WcnRsnOk, "Accepted"),
                                      TraceLoggingBoolean((s->m5a_bss.capinfo & 0x10) != 0, "Privacy"),
                                      TraceLoggingBinary(s->m5a_bss.rsn_ie, s->m5a_bss.rsn_bytes, "Element"));
                    if (rsn != WcnRsnOk) {
                        M5aStopTrace("RsnRefused", &scan, &htc, 0, m4b_events, m4b_sys_err, 0, 0);
                        goto finish_link;
                    }
                }
                if (s->m5a_dec.mhz != M5aExpectedMhz || s->m5a_dec.mode != WcnMode11NaHt40) {
                    /* reviewer 0.7.0.35: only the M5a1 BSS (5220 MHz, 11NA_HT40); otherwise nothing is sent */
                    M5aStopTrace("BssMismatch", &scan, &htc, 0, m4b_events, m4b_sys_err, 0, 0);
                    goto finish_link;
                }
                m5a_next = 0;
                stage = M5aSend;
            }
            break;
        }
        case M5aSend:
            /* qwz_recalculate_mgmt_rate sends nothing when the rate has no hw code (qwz.c:24339-24343). */
            while (m5a_next < WcnM5aSteps && m5a_next != 0 && m5a_next != WcnM5aStepVdevStart &&
                   s->m5a_dec.hw_rate_code < 0)
                ++m5a_next;
            if (m5a_next == WcnM5aSteps) {
                /* qwz_auth: qwz_mac_station_add follows the second recalculate_mgmt_rate (qwz.c:24416-24419) */
                m5a2_next = 0;
                stage = M5a2Send;
                break;
            }
            command = WcnM5aSequence[m5a_next].name;
            ep = htc.wmi;
            bytes = (unsigned)WcnM5aStepBody(m5a_next, &s->m5a_dec, &s->m5a_bss,
                                             WcnChainCount(m4c_in.tx_chain_mask),
                                             WcnChainCount(m4c_in.rx_chain_mask), m4c_in.mbss_in_vdev_start,
                                             s->body, sizeof(s->body));
            if (!bytes) return WcnIoFailed;
            if (!m4b_wait) m4b_wait = BootMilliseconds();
            break;
        case M5aWaitResp: {
            uint64_t now = BootMilliseconds();
            BOOLEAN timed_out = !scan.resp_seen && !scan.resp_short && now >= m5a_until;
            if (scan.resp_seen || scan.resp_short || timed_out)
                TraceLoggingWrite(WcnTrace, "M5aRespWait",
                                  TraceLoggingUInt32((ULONG)(now + M5aRespWaitMs - m5a_until), "WaitedMs"),
                                  TraceLoggingBoolean(scan.resp_short, "Short"),
                                  TraceLoggingBoolean(timed_out, "TimedOut"),
                                  TraceLoggingUInt16(htc.endpoints[htc.wmi].credits, "WmiCredits"));
            if (scan.resp_seen) {
                stage = M5aSend;
            } else if (scan.resp_short || timed_out) {
                /* qwz_mac_vdev_setup_sync timeout: qwz_auth fails, nothing more is sent */
                M4bTxCompletion(s, htc.endpoints[htc.wmi].tx_pipe, "M5a");
                M5aStopTrace(scan.resp_short ? "RespShort" : "RespTimeout", &scan, &htc, m5a_next, m4b_events,
                             m4b_sys_err, m5a2_next, s->m3b_dma.reo_dma);
                goto finish_link;
            }
            break;
        }
        case M5a2Send:
            if (m5a2_next == WcnM5a2Steps) {
                WcnM5bPeerBefore(&s->m5a_bss, &s->m5a_dec, &s->m5b_peer);
                scan.m5b_active = TRUE;
                m5b_next = 0;
                stage = M5bSend;
                break;
            }
            if (m5a2_next >= 2 && m5a2_qdesc < m5a2_next - 1) {
                /* qwz_peer_rx_tid_setup: descriptor written just before its REORDER_QUEUE_SETUP */
                unsigned tid = m5a2_next - 2;
                if (!s->m3b_dma.reo_cpu && !M5a2PrepareReo(s)) {
                    M5aStopTrace("ReoAllocFailed", &scan, &htc, m5a_next, m4b_events, m4b_sys_err,
                                 m5a2_next, s->m3b_dma.reo_dma);
                    return WcnIoFailed;
                }
                WcnM5a2QdescSetup(s->m3b_dma.reo_cpu + WcnM5a2QdescOffset(tid), tid, 1, 0);
                KeMemoryBarrier();
                TraceLoggingWrite(WcnTrace, "M5a2Qdesc", TraceLoggingUInt32(tid, "Tid"),
                                  TraceLoggingHexUInt32(s->m3b_dma.reo_dma + WcnM5a2QdescOffset(tid), "Dma"),
                                  TraceLoggingUInt32(WcnM5a2TidToAc(tid), "Ac"),
                                  TraceLoggingBinary(s->m3b_dma.reo_cpu + WcnM5a2QdescOffset(tid),
                                                     tid == WcnReoNonQosTid ? WcnReoQueueBytes : WcnReoQosBytes,
                                                     "Hex"));
                m5a2_qdesc = m5a2_next - 1;
            }
            command = WcnM5a2StepName(m5a2_next);
            ep = htc.wmi;
            bytes = (unsigned)WcnM5a2StepBody(m5a2_next, s->m5a_bss.bssid, s->m3b_dma.reo_dma,
                                              s->body, sizeof(s->body));
            if (!bytes) return WcnIoFailed;
            if (!m4b_wait) m4b_wait = BootMilliseconds();
            break;
        case M5a2WaitMap: {
            uint64_t now = BootMilliseconds();
            BOOLEAN timed_out = !scan.map_seen && now >= m5a_until;
            if (scan.map_seen || timed_out)
                TraceLoggingWrite(WcnTrace, "M5a2MapWait",
                                  TraceLoggingUInt32((ULONG)(now + M5a2MapWaitMs - m5a_until), "WaitedMs"),
                                  TraceLoggingBoolean(timed_out, "TimedOut"),
                                  TraceLoggingUInt32(scan.maps_ignored, "MapsIgnored"),
                                  TraceLoggingUInt16(htc.endpoints[htc.wmi].credits, "WmiCredits"));
            if (scan.map_seen) {
                stage = M5a2Send;
            } else if (timed_out) {
                /* qwz_peer_create: "peer create command timeout", station_add fails, nothing more is sent */
                M4bTxCompletion(s, htc.endpoints[htc.wmi].tx_pipe, "M5a2");
                M5aStopTrace("PeerMapTimeout", &scan, &htc, m5a_next, m4b_events, m4b_sys_err,
                             m5a2_next, s->m3b_dma.reo_dma);
                goto finish_link;
            }
            break;
        }
        case M5bSend:
            if (m5b_next == WcnM5bStepSmps && !s->m5b_peer.ht) ++m5b_next;   /* qwz_run: HT peers only */
            m5c.secured = s->m5a_bss.rsn_bytes != 0;
            /* M6: AUTHORIZE only after the keys are in the card (qwz.c:816-893), not in this step */
            if (m5b_next == WcnM5bStepAuthorize && m5c.secured) ++m5b_next;
            if (m5b_next == WcnM5bSteps) {
                const char *failed = M5cTxOpen(io, s, &scan.map, !m5c.secured);
                if (!failed && m5c.secured &&
                    !WcnWpaStart(&s->wpa, s->pmk, s->m5a_bss.bssid, wmi.mac, s->m5a_bss.rsn_ie, s->m5a_bss.rsn_bytes))
                    failed = "WpaStartFailed";
                RtlSecureZeroMemory(s->pmk, sizeof(s->pmk));   /* s->wpa has it */
                M5cDiag(io, s, "begin");
                if (failed) {
                    M5aStopTrace(failed, &scan, &htc, m5a_next, m4b_events, m4b_sys_err,
                                 m5a2_next, s->m3b_dma.reo_dma);
                    goto finish_link;
                }
                m5c.up_ms = m5c.m6.up_ms = scan.up_ms = BootMilliseconds();
                m5c.m6.link_window_sec = a->link_window_sec;
                stage = M5aWait;
                if (m5c.secured) TraceLoggingWrite(WcnTrace, "M6WaitM1", TraceLoggingUInt32(WcnM6WaitM1Ms, "LimitMs"));
                else SetLink(a, TRUE);
                break;
            }
            if (!s->m3b_dma.mgmt_cpu && !M5bPrepareTx(s)) {
                M5aStopTrace("MgmtAllocFailed", &scan, &htc, m5a_next, m4b_events, m4b_sys_err,
                             m5a2_next, s->m3b_dma.reo_dma);
                return WcnIoFailed;
            }
            command = WcnM5bStepName(m5b_next);
            ep = htc.wmi;
            bytes = M5bBody(s, m5b_next, wmi.mac, WcnChainCount(m4c_in.rx_chain_mask));
            if (!bytes) return WcnIoFailed;
            s->m3b_dma.mgmt_published = TRUE;   /* before the send: the firmware gets the frame address */
            if (!m4b_wait) m4b_wait = BootMilliseconds();
            break;
        case M5bWait: {
            /* The step just sent is m5b_next - 1. AUTH and ASSOC_REQ: response of the AP and TX completion;
               PEER_ASSOC: PEER_ASSOC_CONF. Nothing is repeated, a refusal or a timeout stops the stage. */
            uint64_t now = BootMilliseconds();
            unsigned step = m5b_next - 1;
            unsigned slot = step == WcnM5bStepAssocReq ? 1 : 0;
            BOOLEAN done, timed_out;
            const char *stop = NULL;
            deadline = now + 5000;
            if (WcnM5bWaitFor(step) == WcnM5bWaitConf) {
                done = scan.conf_seen;
            } else {
                done = scan.compl_seen[slot] && (slot ? scan.assoc_seen : scan.auth_seen);
                if (scan.compl_seen[slot] && scan.compl[slot].status) stop = "MgmtTxFailed";
                if (!slot && scan.auth_seen &&
                    (scan.auth.algo != 0 || scan.auth.seq != 2 || scan.auth.status != 0)) stop = "AuthRejected";
                if (slot && scan.assoc_seen && scan.assoc.status != 0) stop = "AssocRejected";
                if (done && !stop && slot &&
                    !WcnM5bPeerAfter(&s->m5a_bss, s->m5b_frame, scan.assoc_len,
                                     WcnChainCount(m4c_in.rx_chain_mask), &s->m5b_peer)) stop = "AssocRespBad";
            }
            if (!stop && scan.deauths) stop = "Deauth";
            timed_out = !done && !stop && now >= m5a_until;
            if (timed_out) stop = step == WcnM5bStepAuth ? "AuthTimeout" : step == WcnM5bStepAssocReq ?
                                  "AssocTimeout" : "AssocConfTimeout";
            if (done || stop)
                TraceLoggingWrite(WcnTrace, "M5bWait", TraceLoggingString(WcnM5bStepName(step), "Step"),
                                  TraceLoggingUInt32((ULONG)(now + m5b_until_span - m5a_until), "WaitedMs"),
                                  TraceLoggingString(stop ? stop : "Done", "Result"),
                                  TraceLoggingUInt16(htc.endpoints[htc.wmi].credits, "WmiCredits"));
            if (stop) {
                M4bTxCompletion(s, htc.endpoints[htc.wmi].tx_pipe, "M5b");
                M5aStopTrace(stop, &scan, &htc, m5a_next, m4b_events, m4b_sys_err,
                             m5a2_next, s->m3b_dma.reo_dma);
                goto finish_link;
            }
            if (done) {
                if (step == WcnM5bStepAssocReq)
                    TraceLoggingWrite(WcnTrace, "M5bPeer", TraceLoggingUInt16(s->m5b_peer.aid, "Aid"),
                                      TraceLoggingHexUInt16(s->m5b_peer.capinfo, "CapInfo"),
                                      TraceLoggingBoolean(s->m5b_peer.ht != 0, "Ht"),
                                      TraceLoggingHexUInt16(s->m5b_peer.htcaps, "HtCaps"),
                                      TraceLoggingUInt32(s->m5b_peer.phymode, "PhyMode"),
                                      TraceLoggingBinary(s->m5b_peer.rxmcs, 10, "RxMcs"),
                                      TraceLoggingBinary(s->m5b_peer.rates, s->m5b_peer.nrates, "Rates"));
                if (step == WcnM5bStepPeerAssocRun) M7ReoProbe(io, s, "PeerAssoc");   /* M7-1 */
                stage = M5bSend;
            }
            break;
        }
        case M5aWait: {
            /* No end of its own: until Windows stops the adapter (M1Ready) or the link is lost. */
            /* M7-10: from here on a request of Shutdown / Halt is served (window, then M7Park) */
            BOOLEAN io_ok, rx_ok = M5cDrain(io, s, &m5c, wmi.mac, &io_ok);
            BOOLEAN err_group = io_ok && M7ErrRings(s, &m5c);   /* M7-4 */
            uint64_t now;
            const char *stop = !io_ok ? "MmioFailed" : !rx_ok ? "RxBadEntry" : scan.deauths && !m5c.secured ? "DeauthAfterUp" :
                               M5cErrorEntries(s, M5cRingExcept) >= M5cExceptMax ||
                               M5cErrorEntries(s, M5cRingWbmErr) >= M5cWbmErrMax ? "ErrorRings" :
                               err_group ? "ErrGroupFrame" : NULL;

            if (!stop && (m5c.pn.count[0][WcnPnFormat] || m5c.pn.count[1][WcnPnFormat])) stop = "PnDropFormat";
            if (!stop) stop = M5cTxCompletions(io, s, &m5c);
            if (!stop) TxDrain(a);
            if (!stop) stop = M5cTxSubmit(io, s, &m5c, &scan.map);
            now = BootMilliseconds();
            if (!stop) stop = M5cTxStuck(a, now);
            if (m5c.secured) {
                if (scan.key_bad) m5c.m6.failed = "KeyEventBad";
                for (; scan.key_new; --scan.key_new) {
                    if (m5c.rekey_key_sent) {
                        M6RekeyKey(&m5c, s, &scan, now);
                    } else {
                        WcnM6KeyDone(&m5c.m6, scan.key_done.status, now);
                        M6PnKey(&m5c, s, &scan);
                        /* M7-4: the PTK is in the card: REO checks PN on TID 0..15 before AUTHORIZE (once) */
                        if (!stop && !m5c.m6.failed && m5c.m6.key == WcnM6KeyGtk && !s->m3b_dma.reo_pn_done &&
                            !M7ReoPnEnable(io, s, &m5c)) stop = "ReoPnFailed";
                    }
                }
                M6KeyFrameWipe(s, FALSE);       /* 0.7.0.64: once the card has read the descriptor */
                if (!stop && m5c.tx_bad_run >= M6TxBadRunMax) stop = "TxRefused";
                if (!stop) stop = WcnM6Stop(&m5c.m6, scan.deauths != 0, now);
                if (!stop && m5c.m6.key == WcnM6KeyUp) stop = WcnRekeyStop(&m5c.rekey, now);
                if (!m5c.m6_late && WcnM6Late(&m5c.m6, now)) {
                    m5c.m6_late = TRUE;  /* the stop comes with the deauth or 2 s later */
                    TraceLoggingWrite(WcnTrace, "M6NoM3", TraceLoggingUInt32((ULONG)(now - m5c.m6.m2_ms), "SinceM2Ms"),
                                      TraceLoggingUInt32(m5c.m6.m2_ok, "M2TxOk"));
                }
            }
            /* M7-5: ADDBA / DELBA of the AP are served only after AUTHORIZE (WcnM6KeyUp) */
            s->ba.authorized = m5c.secured && m5c.m6.key == WcnM6KeyUp;
            if (!stop && io_ok && s->ba.queued) {
                WcnM7Ctx bx = {0};
                bx.io = io;
                bx.host = host;
                bx.s = s;
                bx.htc = &htc;
                bx.wmi = &wmi;
                bx.scan = &scan;
                bx.c = &m5c;
                bx.traced = &traced;
                bx.start = BootMilliseconds();
                bx.start_us = QpcMicroseconds();
                stop = M7BaService(&bx);
                now = BootMilliseconds();
            }
            /* M7-7 p.3: control window, the R1 quiet sums while ping runs (link up, before M7Disconnect): one sample per
               pass when it is due, no register read, the main loop keeps serving RX and the control ring */
            if (!stop && io_ok && m5c.secured && m5c.m6.key == WcnM6KeyUp && !ping_q.finished) {
                if (!ping_q.started && now >= m5c.m6.keys_ms + M7PingWindowAtMs) QuietBegin(&ping_q, "Ping", 0, FALSE);
                if (ping_q.started && BootMilliseconds() >= QuietDue(&ping_q)) {
                    WcnR1Ctx qx = {0};
                    qx.io = io;
                    qx.host = host;
                    qx.s = s;
                    if (!QuietSample(&ping_q, &qx)) QuietEnd(&ping_q);
                }
            }
            /* M7-10: Shutdown / Halt asked for WcnStopChip during the window */
            if (!stop && StopRequested(a)) stop = "StopRequest";
            deadline = now + 5000;
            if (stop) {
                BOOLEAN requested = (BOOLEAN)StopRequested(a);
                if (!ping_q.finished) {      /* M7-7: the control window cut short or never begun (Samples) */
                    if (!ping_q.started) QuietBegin(&ping_q, "Ping", 0, FALSE);
                    QuietEnd(&ping_q);
                }
                if (!strcmp(stop, "MmioFailed")) io_ok = FALSE;
                if (!io_ok && ProbeStopping(a)) stop = "Cancelled";
                /* M7-1: end of the window, link still up (ping is over when it fits the window, LinkWindowSec);
                   M7-10: not on a request, only M7Disconnect and R1-R4 then */
                if (!requested) M7ReoProbe(io, s, "AfterPing");
                if (io_ok && !requested) {
                    M7ReoQueueStats(io, s, &m5c);   /* M7-4: GET_QUEUE_STATS of TID 0 and 16, link still up */
                    M7ReoProbe(io, s, "AfterCmd");
                }
                FinishLink(io, host, s, &htc, &wmi, &scan, &m5c, &traced, io_ok);
                TxClose(a);
                SetLink(a, FALSE);
                /* M7-10 p.2: no R1-R4 at the end of the window, the chip stays in AMSS; the worker keeps their context
                   (M7Park in RunM3b) for WcnStopChip at Shutdown / Halt */
                s->m7_parkable = io_ok && (!s->m7_link || s->m7_disconnected);
                TraceLoggingWrite(WcnTrace, "M7StopArmed", TraceLoggingString(stop, "Stop"),
                                  TraceLoggingBoolean(requested, "Requested"), TraceLoggingBoolean(s->m7_link, "Link"),
                                  TraceLoggingBoolean(s->m7_disconnected, "Disconnected"),
                                  TraceLoggingBoolean(s->m7_parkable, "Parkable"));
                if (!requested && !s->r1_halted) {   /* the end reads of the window, as before R1 existed */
                    M5cDiag(io, s, "end");
                    M7R0(io);
                    M7ReoProbe(io, s, "Halt");   /* M7-1: the stage halts: link down, after R0 */
                }
                M4bTxCompletion(s, htc.endpoints[htc.wmi].tx_pipe, "M5c");
                if (m5c.secured) M6StopTrace(stop, &m5c, &scan, m4b_sys_err);
                M5cStopTrace(a, stop, s, &m5c, &scan, m4b_sys_err);
                M5aStopTrace(stop, &scan, &htc, m5a_next, m4b_events, m4b_sys_err,
                             m5a2_next, s->m3b_dma.reo_dma);
                return io_ok ? WcnComplete : WcnIoFailed;
            }
            {
                uint64_t start = m5c.secured ? m5c.m6.keys_ms : m5c.up_ms;
                if (start && now >= start && WcnLoadDue(&s->load, now - start))
                    M7LoadTrace(a, s, &m5c, &scan, m4b_sys_err, FALSE);
            }
            if (m5c.secured && WcnM6KeyToSend(&m5c.m6)) {
                ep = htc.wmi;
                bytes = M6KeyBody(s, m5c.m6.key, &command);
                if (!bytes) {
                    m5c.m6.failed = "KeyBodyFailed";
                    command = NULL;
                }
                if (!m4b_wait) m4b_wait = now;
            } else if (m5c.secured && m5c.m6.key == WcnM6KeyUp && !m5c.rekey_key_sent) {
                /* M6 step 5b: the new GTK goes to the card first, then group message 2 */
                if (m5c.rekey.state == WcnRekeyKey) {
                    ep = htc.wmi;
                    bytes = M6KeyBody(s, WcnM6KeyGtk, &command);
                    command = "WMI VDEV_INSTALL_KEY GTK rekey";
                    if (!bytes) {
                        m5c.rekey.failed = "RekeyKeyBody";
                        command = NULL;
                    } else {
                        m5c.rekey_key_sending = TRUE;
                    }
                    if (!m4b_wait) m4b_wait = now;
                } else if (m5c.rekey.state == WcnRekeyReply) {
                    if (!M6SendNwifi(a, &m5c, m5c.rekey.frame, m5c.rekey.bytes, M6Group2)) m5c.rekey.failed = "RekeyNotQueued";
                    else WcnRekeySent(&m5c.rekey, now);
                }
            }
            break;
        }
        default:
            break;
        }
        if (command) {
            BOOLEAN wmi_step = stage == M4bSend || stage == M4cSend || stage == M4dSend || stage == M5aSend ||
                               stage == M5a2Send || stage == M5bSend || stage == M5aWait;
            unsigned index = !wmi_step ? 0 :
                             stage == M5aWait ? WcnM4bSteps + WcnM4cSteps + 1 + WcnM5aSteps + WcnM5a2Steps +
                                                WcnM5bSteps + (unsigned)m5c.m6.key :
                             stage == M5bSend ? WcnM4bSteps + WcnM4cSteps + 1 + WcnM5aSteps + WcnM5a2Steps + m5b_next :
                             stage == M5a2Send ? WcnM4bSteps + WcnM4cSteps + 1 + WcnM5aSteps + m5a2_next :
                             stage == M5aSend ? WcnM4bSteps + WcnM4cSteps + 1 + m5a_next :
                             stage == M4dSend ? WcnM4bSteps + WcnM4cSteps :
                             stage == M4cSend ? WcnM4bSteps + m4c_plan[m4c_next] : m4b_next;
            WcnResult sent = M3bSend(io, s, &htc, ep, bytes, &traced, stage == WmiSendInit);
            if (sent == WcnOk) credit_wait_logged = FALSE;
            if (sent == WcnOk) {
                TraceLoggingWrite(WcnTrace, "M3bCommand", TraceLoggingString(command, "Command"),
                                  TraceLoggingUInt32(stage, "Stage"), TraceLoggingUInt32(ep, "Endpoint"));
                if (stage == M4aSend) {
                    TraceLoggingWrite(WcnTrace, "HttH2tRaw", TraceLoggingUInt32(m4a_next, "Index"),
                                      TraceLoggingString(m4a_next < WcnM4aRingCount ?
                                                         WcnM4aRings[m4a_next].name : "rx_mac_buf", "Ring"),
                                      TraceLoggingUInt32(bytes, "Bytes"),
                                      TraceLoggingBinary(s->body, bytes, "Hex"));
                    if (++m4a_next == M4aMessages) {
                        m4a_stop = BootMilliseconds() + M4aWaitMs;
                        stage = M4aWait;
                    }
                } else if (wmi_step) {
                    if (ep == htc.wmi) {
                        TraceLoggingWrite(WcnTrace, "WmiCreditWait", TraceLoggingUInt32(index, "Index"),
                                          TraceLoggingString(command, "Command"),
                                          TraceLoggingUInt32((ULONG)(BootMilliseconds() - m4b_wait), "WaitedMs"),
                                          TraceLoggingUInt16(htc.endpoints[ep].credits, "CreditsAfter"),
                                          TraceLoggingBoolean(FALSE, "TimedOut"));
                        m4b_wait = 0;
                    }
                    M4bTraceRaw(ep == htc.wmi ? "WmiTx" : "HttH2t", index, command, s->body, bytes);
                    deadline = BootMilliseconds() + 5000;
                    if (stage == M4bSend && ++m4b_next == WcnM4bSteps) {
                        /* qwz: add_interface follows mac_op_start; credits are awaited per command as in M4b. */
                        TraceLoggingWrite(WcnTrace, "M4bDone", TraceLoggingUInt32(m4b_next, "Sent"),
                                          TraceLoggingUInt16(htc.endpoints[htc.wmi].credits, "WmiCredits"));
                        stage = M4cSend;
                    } else if (stage == M4cSend && ++m4c_next == m4c_steps) {
                        m4c_stop = BootMilliseconds() + M4cWaitMs;
                        stage = M4cWait;
                    } else if (stage == M4dSend) {
                        scan.sent_ms = BootMilliseconds();
                        stage = M4dWait;
                    } else if (stage == M5aSend) {
                        if (m5a_next == WcnM5aStepVdevStart) {
                            scan.resp_seen = FALSE;
                            m5a_until = BootMilliseconds() + M5aRespWaitMs;
                            stage = M5aWaitResp;
                        }
                        ++m5a_next;
                    } else if (stage == M5a2Send) {
                        if (m5a2_next == 0) {
                            /* qwz_peer_create: wait for PEER_MAP of this MAC on vdev 0, 3 s */
                            scan.peer_mac = s->m5a_bss.bssid;
                            scan.map_seen = FALSE;
                            m5a_until = BootMilliseconds() + M5a2MapWaitMs;
                            stage = M5a2WaitMap;
                        } else if (m5a2_next >= 2) {
                            s->m3b_dma.reo_published = TRUE;   /* the firmware holds the qdesc address */
                        }
                        ++m5a2_next;
                    } else if (stage == M5aWait) {
                        int key = m5c.m6.key;
                        RtlSecureZeroMemory(s->body, bytes);
                        scan.keyed = TRUE;
                        /* 0.7.0.64 (H1): the answer of this INSTALL_KEY is the only one taken (M6KeyBody: vdev 0) */
                        if (m5c.rekey_key_sending || key == WcnM6KeyGtk)
                            WcnKeyWaitArm(&scan.key_wait, 0, s->m5a_bss.bssid, s->wpa.gtk_index, WcnWmiKeyGroup);
                        else if (key == WcnM6KeyPtk)
                            WcnKeyWaitArm(&scan.key_wait, 0, s->m5a_bss.bssid, 0, WcnWmiKeyPairwise);
                        if (m5c.rekey_key_sending) {
                            m5c.rekey_key_sending = FALSE;
                            m5c.rekey_key_sent = TRUE;
                            m5c.rekey_key_ms = BootMilliseconds();
                            WcnRekeySent(&m5c.rekey, m5c.rekey_key_ms);
                        } else {
                            WcnM6KeySent(&m5c.m6, BootMilliseconds());
                            WcnWpaInstalled(&s->wpa, key == WcnM6KeyPtk, key == WcnM6KeyGtk);
                            if (key == WcnM6KeyAuthorize) {
                                TxOpenWindows(a);
                                SetLink(a, TRUE);
                            }
                        }
                    } else if (stage == M5bSend) {
                        unsigned kind = WcnM5bWaitFor(m5b_next);
                        if (kind == WcnM5bWaitFrame)
                            M4bTraceRaw("M5bFrame", m5b_next, command, s->m3b_dma.mgmt_cpu +
                                        (m5b_next == WcnM5bStepAssocReq ? WcnM5bFrameMax : 0), WcnM5bFrameMax);
                        scan.conf_seen = FALSE;
                        scan.m5b_sent = ++m5b_next;
                        if (kind != WcnM5bWaitNone) {
                            m5b_until_span = kind == WcnM5bWaitFrame ? M5bFrameWaitMs : M5bConfWaitMs;
                            m5a_until = BootMilliseconds() + m5b_until_span;
                            stage = M5bWait;
                        }
                    }
                } else {
                    stage = (WcnM3bStage)(stage + 1);
                }
            } else if (sent != WcnMissing) {
                TraceLoggingWrite(WcnTrace, "M3bSendFailed", TraceLoggingString(command, "Command"),
                                  TraceLoggingUInt32(sent, "Result"));
                return WcnIoFailed;
            } else if (wmi_step && ep == htc.wmi && !credit_wait_logged) {
                /* 0.7.0.35: the start of every credit wait is logged, its end below or after the send */
                credit_wait_logged = TRUE;
                TraceLoggingWrite(WcnTrace, "WmiCreditWaitBegin", TraceLoggingUInt32(index, "Index"),
                                  TraceLoggingString(command, "Command"), TraceLoggingUInt32(stage, "Stage"),
                                  TraceLoggingUInt16(htc.endpoints[ep].credits, "Credits"),
                                  TraceLoggingUInt32((ULONG)(BootMilliseconds() - m4b_wait), "SinceFirstTryMs"));
            }
            if (sent == WcnMissing && wmi_step && ep == htc.wmi &&
                BootMilliseconds() - m4b_wait >= M4bCreditWaitMs) {
                /* No WMI credit within 3 s (qwz.c:16811): the stage stops, nothing is sent without a credit. */
                TraceLoggingWrite(WcnTrace, "WmiCreditWait", TraceLoggingUInt32(index, "Index"),
                                  TraceLoggingString(command, "Command"),
                                  TraceLoggingUInt32((ULONG)(BootMilliseconds() - m4b_wait), "WaitedMs"),
                                  TraceLoggingUInt16(htc.endpoints[ep].credits, "CreditsAfter"),
                                  TraceLoggingBoolean(TRUE, "TimedOut"));
                M4bTimeoutState(io, s, htc.endpoints[htc.wmi].tx_pipe, m4b_events, m4b_sys_err);
                if (stage == M5aWait) {
                    m5c.m6.failed = "KeyNoCredit";   /* the stop follows in the next pass */
                    m4b_wait = 0;
                    continue;
                }
                if (stage == M5aSend || stage == M5a2Send || stage == M5bSend)
                    M5aStopTrace("CreditTimeout", &scan, &htc, m5a_next, m4b_events, m4b_sys_err,
                                 m5a2_next, s->m3b_dma.reo_dma);
                exit_result = WcnTimedOut;
                goto finish_link;
            }
        }

        {
            int ce = M3bPollCe(io, s, &htc, &wmi, &stage, &scan, &traced);
            if (ce < 0) return WcnIoFailed;
            if (ce == 2) goto finish_link;
            if (ce == 1) received = TRUE;
        }
        if (stage != before) deadline = BootMilliseconds() + 5000;
        if (BootMilliseconds() >= deadline) {
            TraceLoggingWrite(WcnTrace, "M3bTimeout", TraceLoggingUInt32(stage, "Stage"),
                              TraceLoggingUInt16(htc.endpoints[htc.wmi].credits, "WmiCredits"));
            exit_result = WcnTimedOut;
            goto finish_link;
        }
        if (!received && stage == before) M1Wait(a);
    }
finish_link:
    FinishLink(io, host, s, &htc, &wmi, &scan, &m5c, &traced, TRUE);
    return exit_result;
}


static WcnBootResult M3bStart(WcnAdapter *a, WcnHostController *host, WcnM2 *s)
{
    WcnCeMmio io = {0};
    WcnBootResult result;
    io.adapter = a;
    if (!CeWake(&io)) return ProbeStopping(a) ? WcnCancelled : WcnIoFailed;
    KeMemoryBarrier();
    for (unsigned i = 0; i < WcnCeRingCount; ++i) {
        if (!CeInitRing(&io, &s->ce_layout.rings[i], (uint32_t)s->ce_mapping.device_address,
                        &s->ce_published)) return WcnIoFailed;
    }
    for (unsigned i = 0; i < WcnCeRingCount; ++i) {
        const WcnCeRing *r = &s->ce_layout.rings[i];
        if (r->kind == WcnCeRx && !CeWrite(&io, WcnCeShadowBase + i * 4, r->posted * r->words))
            return WcnIoFailed;
    }
    result = M3bRun(&io, host, s);
    TxClose(a);                          /* whatever ended it */
    SetLink(a, FALSE);
    M6Forget(s);                         /* 0.7.0.64 (H1): no key material waits through the park */
    {
        int action = WcnStopPlan(!ProbeStopping(a) && !ProbeRemoved(a) &&
                                 (s->m7_parkable || result == WcnComplete || result == WcnTimedOut),
                                 a->mac_known, StopRequested(a), s->m7_link, s->m7_disconnected);
        TraceLoggingWrite(WcnTrace, "M7StopPlan", TraceLoggingLong(a->session, "Session"),
                          TraceLoggingInt32(action, "Action"), TraceLoggingUInt32(result, "Exit"));
        if (action == WcnStopPark || action == WcnStopExecute) M7Park(a, &io, host, s);
    }
    if (result == WcnComplete && !s->r1_halted && !StopRequested(a) && M1Ready(a) == WcnComplete) {
        M1Doorbell(&a->bar.registers, io.wake_db, 0);
    }
    return result;
}

static WcnBootResult M2SendNext(WcnAdapter *a, WcnHostController *host, WcnIpcr *ipcr,
                                WcnM2 *s, WcnWlfwEndpoint server)
{
    uint16_t message;
    size_t body = 0, bytes;
    if (s->pending) return WcnProgress;
    switch (s->stage) {
    case M2Phy:
        message = WcnPhyCapability;
        break;
    case M2Register:
        message = WlfwRegister;
        body = WcnWlfwRegisterBody(s->body);
        break;
    case M2Host:
        message = WlfwHostCap;
        body = WcnWlfwHostBody(s->body);
        break;
    case M2Memory:
        if (!s->segment_count) return WcnProgress;
        if (!NT_SUCCESS(M2AllocateMemory(s))) return WcnIoFailed;
        message = WlfwRespondMemory;
        body = WcnWlfwMemoryBody(s->body, s->segments, s->segment_count);
        break;
    case M2Target:
        if (!s->memory_ready) return WcnProgress;
        message = WlfwTargetCap;
        break;
    case M2RegDb:
    case M2Board: {
        unsigned asset = s->stage == M2RegDb ? WcnWlfwRegAsset : WcnWlfwBoardAsset;
        uint32_t sent;
        message = WlfwBdf;
        body = WcnWlfwBdfBody(s->body, s->asset[asset] + s->file_offset,
                             s->length[asset] - s->file_offset, s->file_segment, s->board,
                             asset == WcnWlfwRegAsset ? WlfwRegDb : WlfwBoardFile, &sent);
        s->file_offset += sent;
        ++s->file_segment;
        break;
    }
    case M2M3: {
        uint8_t *cpu;
        uint64_t address = 0;
        ULONG length = s->length[WcnWlfwM3Asset];
        NTSTATUS status = M2CommonBuffer(s->dma, &s->m3, length, 65536, &cpu, &address);
        M1Stage("M3 DMA", (ULONG)status);
        if (!NT_SUCCESS(status)) return WcnIoFailed;
        RtlCopyMemory(cpu, s->asset[WcnWlfwM3Asset], length);
        TraceLoggingWrite(WcnTrace, "WlfwM3Buffer",
                          TraceLoggingHexUInt64(address, "DmaAddress"),
                          TraceLoggingUInt32(length, "Bytes"));
        message = WlfwM3;
        body = WcnWlfwM3Body(s->body, address, length);
        break;
    }
    case M2Ready: {
        NTSTATUS status;
        if (!s->ready) return WcnProgress;
        WcnCeMakeLayout(&s->ce_layout);
        status = M2CommonBuffer(s->dma, &s->ce, (ULONG)s->ce_layout.bytes, WcnCeAlignment,
                                &s->ce_mapping.cpu, &s->ce_mapping.device_address);
        s->ce_mapping.capacity = s->ce_layout.bytes;
        TraceLoggingWrite(WcnTrace, "CeAllocation", TraceLoggingNTStatus(status, "Status"),
                          TraceLoggingUInt32(s->ce.length, "Bytes"));
        if (!NT_SUCCESS(status) || !WcnCePrepare(&s->ce_layout, s->ce_mapping)) return WcnIoFailed;
        s->stage = M3aIni;
        /* Send WLAN_INI with the same QRTR server and transaction counter. */
        message = WlfwWlanIni;
        body = WcnWlfwWlanBody(s->body, message, &s->ce_layout);
        break;
    }
    case M3aCfg:
    case M3aMode:
        message = s->stage == M3aCfg ? WlfwWlanCfg : WlfwWlanMode;
        body = WcnWlfwWlanBody(s->body, message, &s->ce_layout);
        break;
    case M3aHtc:
        s->ipcr = ipcr;                  /* M7-6: WLAN_MODE OFF at the end of the stage */
        s->qmi_server = server;
        s->qmi_server_valid = TRUE;
        return M3bStart(a, host, s);
    default:
        return WcnProgress;
    }
    ++s->txn;
    bytes = WcnEncodeQmiRequest(s->frame, sizeof(s->frame), server, s->txn, message, s->body, body);
    if (!bytes || !M1Send(a, host, ipcr, "WLFW request", s->frame, (unsigned)bytes))
        return WcnIoFailed;
    s->pending = message;
    s->deadline = BootMilliseconds() + M2TimeoutMs;
    TraceLoggingWrite(WcnTrace, "WlfwRequest",
                      TraceLoggingUInt32(s->stage, "Stage"),
                      TraceLoggingUInt16(message, "Message"),
                      TraceLoggingUInt16(s->txn, "Txn"),
                      TraceLoggingUInt32(s->file_segment, "BdfNextSegment"));
    return WcnProgress;
}

static WcnBootResult M2Receive(WcnM2 *s, const WcnQrtrPacket *packet, WcnWlfwEndpoint server,
                               const WcnPciId *id)
{
    WcnWlfwMessage m;
    uint16_t result, error;
    int decoded = WcnWlfwDecode(packet, server, &m);
    if (decoded < 0) return WcnIoFailed;
    if (!decoded) return WcnProgress;
    if (m.type == 4) {
        BOOLEAN expected = FALSE;
        if (m.id == WlfwRequestMemory && s->stage >= M2Register) {
            expected = TRUE;
            if (s->segment_count || !WcnWlfwMemoryRequest(&m, s->segments, &s->segment_count))
                return WcnIoFailed;
        } else if (m.id == WlfwMemoryReady && s->stage >= M2Memory && s->allocated) {
            expected = TRUE;
            s->memory_ready = 1;
        } else if ((m.id == WlfwFwInitDone && s->stage >= M2Target) ||
                   (m.id == WlfwFwReady && s->stage >= M2M3)) {
            expected = TRUE;
            s->ready = 1;
        }
        TraceLoggingWrite(WcnTrace, "WlfwIndication", TraceLoggingHexUInt16(m.id, "Message"),
                          TraceLoggingUInt16(m.txn, "Txn"), TraceLoggingUInt32(s->stage, "Stage"),
                          TraceLoggingUInt32((ULONG)m.length, "BodyBytes"),
                          TraceLoggingBoolean(expected, "Expected"));
        return WcnProgress;
    }
    if (m.type != 2 || !s->pending || m.id != s->pending || m.txn != s->txn)
        return WcnProgress;
    if (!WcnWlfwResult(&m, &result, &error)) return WcnIoFailed;
    TraceLoggingWrite(WcnTrace, "WlfwResponse",
                      TraceLoggingUInt32(s->stage, "Stage"),
                      TraceLoggingUInt16(m.id, "Message"),
                      TraceLoggingUInt16(m.txn, "Txn"),
                      TraceLoggingUInt16(result, "Result"),
                      TraceLoggingUInt16(error, "Error"));
    if (result || error) return WcnTransferError;
    if (s->stage == M2Target) {
        uint32_t version;
        char build[129];
        int board_info = WcnWlfwBoardId(&m, &s->board);
        BOOLEAN match = id->vendor == 0x17cb && id->device == 0x1107 &&
                        id->subvendor == 0x105b && id->subdevice == 0xe0f7 && id->pci_revision == 1;
        int cmem_info = WcnWlfwCmem(&m, &s->cmem, &s->cmem_bytes);
        if (cmem_info < 0) {
            M1Stage("TARGET_CAP malformed dev_mem_info", m.id);
            return WcnIoFailed;
        }
        TraceLoggingWrite(WcnTrace, "WlfwCmem", TraceLoggingHexUInt32(s->cmem, "Address"),
                          TraceLoggingUInt32(s->cmem_bytes, "Bytes"));
        if (board_info < 0) {
            M1Stage("TARGET_CAP malformed board_info", m.id);
            return WcnIoFailed;
        }
        WcnWlfwFirmwareId(&m, &version, build);
        TraceLoggingWrite(WcnTrace, "WlfwTarget",
                          TraceLoggingHexUInt32(s->board, "BoardId"),
                          TraceLoggingHexUInt32(version, "Version"),
                          TraceLoggingString(build, "BuildId"));
        TraceLoggingWrite(WcnTrace, "WlfwBdfSelection",
                          TraceLoggingHexUInt16(id->vendor, "Vendor"),
                          TraceLoggingHexUInt16(id->device, "Device"),
                          TraceLoggingHexUInt16(id->subvendor, "SubVendor"),
                          TraceLoggingHexUInt16(id->subdevice, "SubDevice"),
                          TraceLoggingUInt8(id->pci_revision, "PciRevision"),
                          TraceLoggingHexUInt32(s->board, "QmiFileId"),
                          TraceLoggingBoolean(board_info == 1, "BoardInfoPresent"),
                          TraceLoggingBoolean(match, "Matched"),
                          TraceLoggingString(match ? "BD_NCM865.reg" : "", "OemInfSection"),
                          TraceLoggingWideString(match ? WCN_NCM865_BDF : L"", "File"));
        if (!match) return WcnIoFailed;
    }
    s->pending = 0;
    s->deadline = BootMilliseconds() + M2TimeoutMs;
    if (s->stage == M2RegDb || s->stage == M2Board) {
        unsigned asset = s->stage == M2RegDb ? WcnWlfwRegAsset : WcnWlfwBoardAsset;
        if (s->file_offset != s->length[asset]) return WcnProgress;
        s->file_offset = 0;
        s->file_segment = 0;
    }
    s->stage = (WcnM2Stage)(s->stage + 1);
    if (s->stage == M2Ready) s->deadline = BootMilliseconds() + M2ReadyTimeoutMs;
    return WcnProgress;
}

static void TraceM2ReadyTimeout(WcnAdapter *a, const WcnHostController *host, const WcnIpcr *ipcr)
{
    WcnHost cursor = host->host;
    if (!ProbeRemoved(a)) TraceBootState(&a->bar, "WLFW ready timeout");
    for (unsigned ring = 0; ring < 2; ++ring) {
        WcnResult result = WcnOk;
        unsigned count;
        for (count = 0; count < WcnMhiMaxEventSlots; ++count) {
            WcnEvent event;
            unsigned slot, length;
            result = WcnReadPendingHostEvent(&cursor, ring, &event);
            if (result != WcnOk) break;
            TraceLoggingWrite(WcnTrace, "WlfwPendingEvent",
                              TraceLoggingUInt32(ring, "Ring"),
                              TraceLoggingUInt32(count, "Index"),
                              TraceLoggingHexUInt64(event.pointer, "Pointer"),
                              TraceLoggingHexUInt32(event.data, "Data"),
                              TraceLoggingHexUInt32(event.control, "Control"));
            if (ring == 1 && (event.control >> 24) == WcnIpcrRx &&
                WcnIpcrTransferDone(&event, WcnIpcrRx, (uint64_t)ipcr->ring[1].logical.QuadPart,
                                    ipcr->rx_done, IpcrRxSlots, IpcrRxBytes, &slot, &length) == WcnOk)
                M1Packet("RX at timeout", slot, (const uint8_t *)ipcr->rx.cpu + slot * IpcrRxBytes,
                         length);
        }
        TraceLoggingWrite(WcnTrace, "WlfwPendingRing",
                          TraceLoggingUInt32(ring, "Ring"), TraceLoggingUInt32(count, "Events"),
                          TraceLoggingUInt32(result, "Result"));
    }
}

static WcnBootResult M2Exchange(WcnAdapter *a, WcnHostController *host, WcnIpcr *ipcr, WcnM2 *s)
{
    WcnBootMmio *m = &a->bar.registers;
    WcnWlfwEndpoint server = {0};
    uint64_t start = BootMilliseconds(), hello_at = 0;
    uint32_t peer = UINT32_MAX;
    BOOLEAN hello_retry = FALSE, hello_first = FALSE, requested = FALSE;

    s->deadline = start + IpcrTimeoutMs;
    while (BootMilliseconds() < s->deadline) {
        WcnEvent event;
        WcnQrtrPacket packet;
        uint8_t tx[WcnM1FrameBytes];
        unsigned slot, length;
        unsigned channel;
        WcnBootResult ready = M1Ready(a);
        WcnResult polled;
        const uint8_t *rx;
        if (ready != WcnComplete) return ready == WcnProgress ? WcnIoFailed : ready;
        polled = WcnPollHostEvent(host, m, 0, &event);
        if (polled != WcnMissing && (polled != WcnOk || WcnMhiControlEventIsSysErr(&event)))
            return WcnIoFailed;
        if (requested) {
            WcnBootResult step = M2SendNext(a, host, ipcr, s, server);
            if (step != WcnProgress) return step;
        }
        if (!requested && peer != UINT32_MAX && !hello_retry &&
            BootMilliseconds() - hello_at >= IpcrHelloRetryMs) {
            length = (unsigned)WcnEncodeHello(tx, peer);
            if (!M1Send(a, host, ipcr, "HELLO retry", tx, length)) return WcnIoFailed;
            hello_retry = TRUE;
        }
        polled = WcnPollHostEvent(host, m, 1, &event);
        if (polled == WcnMissing) {
            length = (unsigned)WcnEncodeSilentHello(tx, BootMilliseconds() - start,
                                                   ipcr->rx_done, hello_first);
            if (length) {
                if (!M1Send(a, host, ipcr, "HELLO out (2s without RX)", tx, length))
                    return WcnIoFailed;
                hello_first = TRUE;
            }
            M1Wait(a);
            continue;
        }
        if (polled != WcnOk) return WcnIoFailed;
        channel = event.control >> 24;
        if (channel == WcnIpcrTx) {
            if (WcnIpcrTransferDone(&event, channel, (uint64_t)ipcr->ring[0].logical.QuadPart,
                                    ipcr->tx_done, ipcr->tx_posted, IpcrTxBytes, &slot, &length) != WcnOk)
                goto bad_completion;
            ipcr->tx_done = slot + 1;
            continue;
        }
        if (channel != WcnIpcrRx ||
            WcnIpcrTransferDone(&event, channel, (uint64_t)ipcr->ring[1].logical.QuadPart,
                                ipcr->rx_done, IpcrRxSlots, IpcrRxBytes, &slot, &length) != WcnOk)
            goto bad_completion;
        ++ipcr->rx_done;
        rx = (const uint8_t *)ipcr->rx.cpu + slot * IpcrRxBytes;
        M1Packet("RX", slot, rx, length);
        if (!WcnDecodeQrtr(rx, length, &packet)) {
            M1Stage("Malformed QRTR", length);
            return WcnIoFailed;
        }
        if (packet.type == WcnQrtrHello && packet.port == WCN_QRTR_CONTROL &&
            packet.dst_port == WCN_QRTR_CONTROL && (packet.dst_node == WcnQrtrLocalNode ||
                packet.dst_node == UINT32_MAX || packet.dst_node == UINT16_MAX) &&
            packet.node != WcnQrtrLocalNode && packet.node != UINT32_MAX) {
            M1Stage("HELLO in", packet.node);
            if (peer == UINT32_MAX) {
                peer = packet.node;
                hello_at = BootMilliseconds();
                length = (unsigned)WcnEncodeHello(tx, peer);
                if (!M1Send(a, host, ipcr, "HELLO out", tx, length)) return WcnIoFailed;
            }
        } else if (!requested && WcnDecodeWlfw(&packet, &server) &&
                   (peer == UINT32_MAX || packet.node == peer)) {
            TraceLoggingWrite(WcnTrace, "WlfwNewServer", TraceLoggingUInt32(server.node, "Node"),
                              TraceLoggingUInt32(server.port, "Port"),
                              TraceLoggingUInt32(server.instance & 0xffu, "Version"),
                              TraceLoggingUInt32(server.instance >> 8, "Instance"));
            requested = TRUE;
            s->stage = M2Phy;
            s->deadline = BootMilliseconds() + M2TimeoutMs;
        } else if (packet.type == WcnQrtrBye && requested && packet.node == server.node) {
            M1Stage("WLFW peer left", packet.node);
            return WcnIoFailed;
        }
        if (packet.type == WcnQrtrData && packet.confirm && packet.dst_node == WcnQrtrLocalNode &&
            packet.dst_port == WcnQrtrClientPort) {
            length = (unsigned)WcnEncodeResume(tx, &packet);
            if (!M1Send(a, host, ipcr, "RESUME_TX", tx, length)) return WcnIoFailed;
        }
        if (requested) {
            WcnBootResult step = M2Receive(s, &packet, server, &a->id);
            if (step != WcnProgress) return step;
        }
        continue;
bad_completion:
        TraceLoggingWrite(WcnTrace, "IpcrBadCompletion",
                          TraceLoggingHexUInt64(event.pointer, "Pointer"),
                          TraceLoggingHexUInt32(event.data, "Data"),
                          TraceLoggingHexUInt32(event.control, "Control"));
        return WcnTransferError;
    }
    M1Stage(requested ? "WLFW stage timeout" : "WLFW discovery timeout", s->stage);
    if (s->stage == M2Ready) TraceM2ReadyTimeout(a, host, ipcr);
    return WcnTimedOut;
}

static WcnBootResult RunIpcr(WcnAdapter *a, WcnHostController *host, WcnIpcr *ipcr, WcnM2 *s)
{
    WcnBootMmio *m = &a->bar.registers;
    uint64_t rx = (uint64_t)ipcr->ring[1].logical.QuadPart;
    uint64_t start = BootMilliseconds();
    WcnBootResult result;
    ULONG db, wake;
    if (ProbeStopping(a)) return WcnCancelled;
    db = WcnMmioRead(m, 0x18);
    if ((db & 7u) || db < 0xb4u || (uint64_t)db + 8u * 128u > a->bar.length)
        return WcnIoFailed;
    const ULONG doorbells[] = { db + 8 * WcnIpcrTx, db + 8 * WcnIpcrRx, db + 8 * 127u };
    for (unsigned i = 0; i < ARRAYSIZE(doorbells); ++i) {
        ULONG offset = doorbells[i];
        if ((offset < m->base[0] + 0xc8 && offset + 8 > m->base[0]) ||
            (offset < m->base[1] + 0x7c && offset + 8 > m->base[1]) ||
            (offset < host->event_db + 16 && offset + 8 > host->event_db))
            return WcnIoFailed;
    }
    ipcr->channel_db = db;
    wake = db + 8 * 127u;
    M1Doorbell(m, wake, 1);
    do {
        result = M1Ready(a);
        if (result != WcnProgress) break;
        M1Wait(a);
    } while (BootMilliseconds() - start < IpcrTimeoutMs);
    if (result == WcnProgress) result = WcnTimedOut;
    if (result == WcnComplete)
        result = M1StartChannel(a, host, WcnIpcrTx, (uint64_t)ipcr->ring[0].logical.QuadPart);
    if (result == WcnComplete)
        result = M1StartChannel(a, host, WcnIpcrRx, rx);
    if (result == WcnComplete && M1Ready(a) == WcnComplete) {
        WcnIpcrSetWriteSlot(&host->host, WcnIpcrRx, rx, IpcrRxSlots);
        M1Doorbell(m, db + 8 * WcnIpcrRx, rx + IpcrRxSlots * WcnMhiTreBytes);
        M1Stage("RX posted", IpcrRxSlots);
        result = M2Exchange(a, host, ipcr, s);
    } else if (result == WcnComplete) {
        result = WcnIoFailed;
    }
    if (!s->r1_halted && M1Ready(a) == WcnComplete) M1Doorbell(m, wake, 0);   /* M7-6: not after an R1 stop */
    return result;
}

static WcnBootResult TransferBhie(WcnAdapter *a, WcnHostController *host,
                                  const WcnFirmwareDma *firmware)
{
    WcnBootMmio *m = &a->bar.registers;
    LARGE_INTEGER delay;
    uint64_t start, next_snapshot;
    ULONG seen[2] = {0,0};
    uint32_t ee, id, tx_status, mhi_status = UINT32_MAX;
    int acknowledged = 0;
    WcnBootResult result = WcnIoFailed;
    if (ProbeStopping(a)) return WcnCancelled;
    TraceBootState(&a->bar, "BeforeBhieDoorbell");
    mhi_status = WcnMmioRead(m, 0x48);
    if (mhi_status == MAXULONG || (mhi_status & WcnMhiSysErr) ||
        (mhi_status & 0xff00u) != 0x200u ||
        !m->io.read(m, WcnBhi, WcnBhiExecEnv, &ee) || ee != WcnEeSbl)
        return WcnIoFailed;
    id = (uint32_t)KeQueryPerformanceCounter(NULL).QuadPart;
    for (unsigned i = 0; i < WcnBhieSegmentCount; ++i) {
        const WcnCommonBuffer *segment = &firmware->segments[i];
        TraceLoggingWrite(WcnTrace, "BhieSegment",
                          TraceLoggingUInt32(i, "Index"),
                          TraceLoggingHexUInt64((uint64_t)segment->logical.QuadPart, "DmaAddress"),
                          TraceLoggingUInt32(segment->length, "Bytes"));
    }
    if (ProbeStopping(a)) return WcnCancelled;
    KeMemoryBarrier();
    if (!WcnBhieStart(&m->io, (uint64_t)firmware->vector.logical.QuadPart,
                      firmware->vector.length, &id))
        return WcnIoFailed;
    TraceLoggingWrite(WcnTrace, "BhieDoorbell",
                      TraceLoggingHexUInt64((uint64_t)firmware->vector.logical.QuadPart, "VectorDma"),
                      TraceLoggingUInt32(firmware->vector.length, "VectorBytes"),
                      TraceLoggingUInt32(WCN_FW_BYTES, "ImageBytes"),
                      TraceLoggingHexUInt32(id, "Sequence"));
    delay.QuadPart = -100000; /* Status and ring polls do not depend on MSI. */
    start = BootMilliseconds();
    next_snapshot = start;
    do {
        uint64_t now;
        if (ProbeStopping(a)) {
            result = WcnCancelled;
            break;
        }
        now = BootMilliseconds();
        tx_status = ee = UINT32_MAX;
        if (!acknowledged) m->io.read(m, WcnBhie, WcnBhieTxStatus, &tx_status);
        m->io.read(m, WcnBhi, WcnBhiExecEnv, &ee);
        mhi_status = WcnMmioRead(m, 0x48);
        result = WcnBhieObserve(id, tx_status, ee, mhi_status,
                                now - start >= MhiD3TransferMs, &acknowledged);
        if (result == WcnTransferError) TraceBootTransferError(m, ee);
        if (now >= next_snapshot) {
            TraceBootState(&a->bar, "WaitingBhie");
            next_snapshot = now + 250;
        }
        if ((result == WcnProgress || result == WcnComplete) &&
            (mhi_status & 0xff00u) == 0x200u) {
            for (unsigned ring = 0; ring < ARRAYSIZE(seen); ++ring) {
                WcnEvent event;
                /* Include events queued in the same interval as the AMSS ACK. */
                for (unsigned slot = 0; slot < (result == WcnComplete ? 32u : 1u); ++slot) {
                    WcnResult ring_result = WcnPollHostEvent(host, m, ring, &event);
                    if (ring_result == WcnMissing) break;
                    if (ring_result != WcnOk ||
                        (ring == 0 && WcnMhiControlEventIsSysErr(&event))) {
                        result = WcnIoFailed;
                        break;
                    }
                    TraceLoggingWrite(WcnTrace, "MhiRingEvent",
                                      TraceLoggingHexUInt32(ee, "ExecutionEnvironment"),
                                      TraceLoggingUInt32(ring, "Ring"),
                                      TraceLoggingUInt32(seen[ring]++, "Index"),
                                      TraceLoggingHexUInt64(event.pointer, "Pointer"),
                                      TraceLoggingHexUInt32(event.data, "Data"),
                                      TraceLoggingHexUInt32(event.control, "Control"));
                }
                if (result == WcnIoFailed) break;
            }
        }
        if (result == WcnProgress)
            KeDelayExecutionThread(KernelMode, FALSE, &delay);
    } while (result == WcnProgress);
    if (!ProbeRemoved(a)) TraceBootState(&a->bar, "BhieExit");
    TraceLoggingWrite(WcnTrace, "BhieTransferResult",
                      TraceLoggingUInt32(result, "Result"),
                      TraceLoggingBoolean(acknowledged != 0, "TransferAcknowledged"),
                      TraceLoggingUInt32((ULONG)(BootMilliseconds() - start), "ElapsedMs"),
                      TraceLoggingUInt32(seen[0], "ControlEvents"),
                      TraceLoggingUInt32(seen[1], "DataEvents"));
    return result;
}

static void FreeHostArena(PDMA_ADAPTER dma, WcnCommonBuffer *arena)
{
    if (!arena->cpu) return;
    dma->DmaOperations->FreeCommonBuffer(dma, arena->length, arena->logical, arena->cpu, TRUE);
    RtlZeroMemory(arena, sizeof(*arena));
}

/* Join or retain the entire context on timeout. Nothing the firmware was given is freed:
   the card keeps writing to it until power is removed. Bus Master is never touched. */
static void StopAndWait(WcnAdapter *a)
{
    if (a->joined) return;
    InterlockedExchange(&a->stopping, 1);
    KeSetEvent(&a->boot_irq, IO_NO_INCREMENT, FALSE);
    if (a->thread) {
        LARGE_INTEGER timeout;
        NTSTATUS waited;
        timeout.QuadPart = -10000LL * WcnStopWaitMs;
        waited = KeWaitForSingleObject(a->thread, Executive, KernelMode, FALSE, &timeout);
        if (waited != STATUS_SUCCESS) {
            /* IoCreateSystemThread pins the driver. Never free a live worker's context or BAR. */
            WcnMmioRemove(&a->bar.registers);
            a->quarantined = TRUE;
            ExWaitForRundownProtectionRelease(&a->link_run);
            TraceLoggingWrite(WcnTrace, "HaltWorkerTimeout", TraceLoggingNTStatus(waited, "Wait"),
                              TraceLoggingLong(a->session, "Session"), TraceLoggingUInt32(WcnStopWaitMs, "LimitMs"));
        }
        ObDereferenceObject(a->thread);
        a->thread = NULL;
    }
    if (a->power_request) {
        PoClearPowerRequest(a->power_request, PowerRequestSystemRequired);
        PoDeletePowerRequest(a->power_request);
        a->power_request = NULL;
    }
    ReleaseBootResources(a);
    a->joined = !a->quarantined;
}

static WcnBootResult InitializeMhi(WcnAdapter *a, PDMA_ADAPTER dma, WcnCommonBuffer *arena,
                                  WcnHostController *host, uint32_t expected_ee)
{
    WcnBootMmio *m = &a->bar.registers;
    WcnMappedBuffer mapping;
    uint64_t phase_start;
    LARGE_INTEGER delay;
    WcnBootResult result;
    uint32_t ee;
    arena->length = WCN_HOST_BYTES;
    arena->cpu = dma->DmaOperations->AllocateCommonBuffer(dma, arena->length, &arena->logical, TRUE);
    if (!arena->cpu) return WcnBadInput;
    mapping.cpu = arena->cpu;
    mapping.capacity = arena->length;
    mapping.device_address = (uint64_t)arena->logical.QuadPart;
    if (mapping.device_address > UINT32_MAX - (WCN_HOST_BYTES - 1) ||
        WcnHostInit(&host->host, mapping, 1, 2) != WcnOk) return WcnBadInput;

    phase_start = BootMilliseconds();
    delay.QuadPart = -100000;
    do {
        if (ProbeStopping(a)) return WcnCancelled;
        if (!m->io.read(m, WcnBhi, WcnBhiExecEnv, &ee) || ee != expected_ee)
            return WcnUnexpectedEnvironment;
        result = WcnMhiStartupTick(host, m, a->bar.length, &phase_start,
                                   BootMilliseconds(), MhiStartupMs);
        if (result == WcnProgress)
            KeDelayExecutionThread(KernelMode, FALSE, &delay);
    } while (result == WcnProgress);
    if (result == WcnComplete) TraceBootState(&a->bar, "MhiM0");
    return result;
}

/* System thread. Published DMA is never freed; the interrupts are released by Halt. */
static KSTART_ROUTINE RunMhiOpen;
static VOID RunMhiOpen(PVOID context)
{
    WcnAdapter *a = context;
    WcnBootMmio *m = &a->bar.registers;
    DEVICE_DESCRIPTION description = {0};
    WcnHostController host = {0};
    WcnFirmwareDma firmware = {0};
    WcnCommonBuffer arena = {0};
    WcnIpcr ipcr = {0};
    WcnM2 *m2 = NULL;
    PDMA_ADAPTER dma = NULL;
    ULONG maps;
    uint32_t ee = UINT32_MAX;
    WcnBootResult bhi = WcnBadInput, startup = WcnBadInput, transfer = WcnBadInput;
    WcnBootResult qmi = WcnBadInput;
    BOOLEAN dma_published = FALSE;
    NTSTATUS status = STATUS_DEVICE_NOT_READY;
    KeWaitForSingleObject(&a->launch, Executive, KernelMode, FALSE, NULL);
    if (ProbeStopping(a) || StopRequested(a)) goto done;
    KeSetPriorityThread(KeGetCurrentThread(), 12);   /* as the NDIS work item it replaces */
    if (ProbeStopping(a) || !m->io.read(m, WcnBhi, WcnBhiExecEnv, &ee) ||
        ee != 0) goto done;
    description.Version = DEVICE_DESCRIPTION_VERSION2;
    description.Master = TRUE;
    description.ScatterGather = TRUE;
    description.Dma32BitAddresses = TRUE;
    description.InterfaceType = PCIBus;
    description.MaximumLength = WCN_BOOT_SEGMENT_SIZE;
    status = STATUS_INSUFFICIENT_RESOURCES;
    dma = IoGetDmaAdapter(a->pdo, &description, &maps);
    if (!dma) goto done;

    status = WcnStageFirmwareDma(WdfDriverWdmGetDriverObject(driver.framework), dma, &firmware);
    TraceLoggingWrite(WcnTrace, "BhieStaging", TraceLoggingNTStatus(status, "Status"));
    if (!NT_SUCCESS(status)) goto done;
    status = AllocateIpcr(dma, &ipcr);
    M1Stage("IPCR allocation", (ULONG)status);
    if (!NT_SUCCESS(status)) goto done;
    m2 = ExAllocatePool2(POOL_FLAG_NON_PAGED, sizeof(*m2), '2ncW');
    if (!m2) {
        status = STATUS_INSUFFICIENT_RESOURCES;
        goto done;
    }
    m2->dma = dma;
    for (unsigned i = 0; i < WcnWlfwAssetCount; ++i) {
        status = WcnReadWlfwAsset(WdfDriverWdmGetDriverObject(driver.framework), i,
                                  &m2->asset[i], &m2->length[i]);
        TraceLoggingWrite(WcnTrace, "WlfwAsset", TraceLoggingUInt32(i, "Asset"),
                          TraceLoggingNTStatus(status, "Status"));
        if (!NT_SUCCESS(status)) goto done;
    }
    if (ProbeStopping(a) || StopRequested(a)) goto done;
    status = ClaimM2Transfer(WdfDriverWdmGetDriverObject(driver.framework));
    if (!NT_SUCCESS(status)) goto done;
    /* without the PMK or working CNG nothing is given to the card */
    status = WcnCryptoTest() ? TakePmk(driver.framework, m2->pmk) : STATUS_ENCRYPTION_FAILED;
    TraceLoggingWrite(WcnTrace, "M6Pmk", TraceLoggingBoolean(NT_SUCCESS(status), "Taken"),
                      TraceLoggingNTStatus(status, "Status"));
    if (!NT_SUCCESS(status)) goto done;
    status = STATUS_DEVICE_DATA_ERROR;
    bhi = TransferBhi(a, &firmware.segments[0], &dma_published);
    if (bhi != WcnComplete) goto done;
    host.ipcr_dma32 = 1;
    startup = InitializeMhi(a, dma, &arena, &host, WcnEeSbl);
    if (startup != WcnComplete) goto done;
    transfer = TransferBhie(a, &host, &firmware);
    if (transfer == WcnComplete) {
        qmi = RunIpcr(a, &host, &ipcr, m2);
        if (qmi == WcnComplete) status = STATUS_SUCCESS;
    }

done:
    a->bar_retained = dma_published;
    if (m2 && !m2->ce_published) FreeHostArena(dma, &m2->ce);
    if (m2 && !m2->m3b_dma.memory_published) {
        for (unsigned i = 0; i < WcnWmiMemMax; ++i) FreeHostArena(dma, &m2->m3b_dma.memory[i]);
    }
    if (m2 && !m2->m3b_dma.dp_published) {
        for (unsigned i = 0; i < DpRingCount; ++i) FreeHostArena(dma, &m2->m3b_dma.ring[i]);
        for (unsigned i = 0; i < DpBanks; ++i) FreeHostArena(dma, &m2->m3b_dma.links[i]);
        FreeHostArena(dma, &m2->m3b_dma.spt);
    }
    if (m2 && !m2->m3b_dma.m4a_published) {
        for (unsigned i = 0; i < WcnM4aRingCount; ++i) FreeHostArena(dma, &m2->m3b_dma.m4a[i]);
        for (unsigned i = 0; i < ARRAYSIZE(m2->m3b_dma.rxbuf); ++i) FreeHostArena(dma, &m2->m3b_dma.rxbuf[i]);
    }
    if (m2 && !m2->m3b_dma.reo_published) FreeHostArena(dma, &m2->m3b_dma.reo);
    if (m2 && !m2->m3b_dma.mgmt_published) FreeHostArena(dma, &m2->m3b_dma.mgmt);
    if (m2 && !m2->m3b_dma.tx_published) FreeHostArena(dma, &m2->m3b_dma.tx);
    if (dma_published)
        TraceLoggingWrite(WcnTrace, "M2DmaRetained",
                          TraceLoggingUInt32(WCN_FW_BYTES + WcnBhieVectorBytes, "FirmwareBytes"),
                          TraceLoggingUInt32(arena.cpu ? arena.length : 0, "MhiBytes"),
                          TraceLoggingUInt32(2 * WcnIpcrRingBytes + IpcrTxSlots * IpcrTxBytes +
                                             IpcrRxSlots * IpcrRxBytes, "IpcrBytes"),
                          TraceLoggingUInt32(m2->allocated, "WlfwAllocations"),
                          TraceLoggingUInt32(m2->m3.cpu ? m2->m3.length : 0, "M3AllocationBytes"),
                          TraceLoggingUInt32(m2->ce_published ? m2->ce.length : 0, "CeBytes"),
                          TraceLoggingBoolean(m2->m3b_dma.dp_published, "DpRetained"),
                          TraceLoggingBoolean(m2->m3b_dma.memory_published, "WmiMemoryRetained"),
                          TraceLoggingBoolean(m2->m3b_dma.m4a_published, "M4aRingsRetained"),
                          TraceLoggingBoolean(m2->m3b_dma.reo_published, "ReoQueuesRetained"),
                          TraceLoggingBoolean(m2->m3b_dma.mgmt_published, "MgmtFramesRetained"),
                          TraceLoggingBoolean(m2->m3b_dma.tx_published, "TxFrameRetained"),
                          TraceLoggingBoolean(TRUE, "PowerOffRequired"));
    InterlockedExchange(&a->quiescing, 1);   /* nobody serves the rings from here on */
    if (dma && !dma_published) {
        WcnReleaseFirmwareDma(dma, &firmware);
        FreeHostArena(dma, &arena);
        FreeHostArena(dma, &ipcr.ring[0]);
        FreeHostArena(dma, &ipcr.ring[1]);
        FreeHostArena(dma, &ipcr.tx);
        FreeHostArena(dma, &ipcr.rx);
        dma->DmaOperations->PutDmaAdapter(dma);
    }
    TraceLoggingWrite(WcnTrace, "M2OpenResult",
                      TraceLoggingNTStatus(status, "Status"),
                      TraceLoggingUInt32(ee, "InitialEe"),
                      TraceLoggingUInt32(bhi, "BhiTransfer"),
                      TraceLoggingUInt32(startup, "Startup"),
                      TraceLoggingUInt32(transfer, "BhieTransfer"),
                      TraceLoggingUInt32(qmi, "QmiResult"),
                      TraceLoggingUInt32(m2 ? m2->stage : M2FindServer, "WlfwStage"),
                      TraceLoggingBoolean(dma_published, "DmaRetained"));
    if (m2) {
        for (unsigned i = 0; i < WcnWlfwAssetCount; ++i) WcnFreeFirmwareFile(m2->asset[i]);
        RtlSecureZeroMemory(m2->pmk, sizeof(m2->pmk));
        RtlSecureZeroMemory(m2->body, sizeof(m2->body));   /* a key that was not sent */
        WcnWpaClear(&m2->wpa);
        RtlSecureZeroMemory(m2->wpa_reply, sizeof(m2->wpa_reply));
        ExFreePoolWithTag(m2, '2ncW');
    }
    /* M7-10: a request the worker never served (it ended before the park) is recorded; the caller stops waiting */
    {
        KIRQL irql;
        KeAcquireSpinLock(&a->stop_lock, &irql);
        a->stop_ready = 0;
        KeReleaseSpinLock(&a->stop_lock, irql);
        if (!a->stop_served) {
            a->reply = "NotServed";
            a->reply_session = a->session;
            if (StopRequested(a)) StopNotServed(a);
            KeSetEvent(&a->stop_done, IO_NO_INCREMENT, FALSE);
        }
    }
    KeSetEvent(&a->started, IO_NO_INCREMENT, FALSE);
    return; /* IoCreateSystemThread owns termination. */
}

static void TraceInterruptResources(const CM_RESOURCE_LIST *raw, UCHAR pci_command)
{
    const CM_PARTIAL_RESOURCE_LIST *resources = &raw->List[0].PartialResourceList;
    ULONG messages = 0, lines = 0;
    for (ULONG i = 0; i < resources->Count; ++i) {
        const CM_PARTIAL_RESOURCE_DESCRIPTOR *resource = &resources->PartialDescriptors[i];
        if (resource->Type != CmResourceTypeInterrupt) continue;
        if (resource->Flags & CM_RESOURCE_INTERRUPT_MESSAGE)
            messages += resource->u.MessageInterrupt.Raw.MessageCount;
        else
            ++lines;
    }
    TraceLoggingWrite(WcnTrace, "InterruptResources",
                      TraceLoggingUInt32(messages, "MessageCount"),
                      TraceLoggingUInt32(lines, "LineCount"),
                      TraceLoggingHexUInt8(pci_command, "PciCommand"));
}

/* Everything up to the interrupts, as in 0.7.0.40; a refusal here has published no DMA. */
static NDIS_STATUS OpenHardware(WcnAdapter *a)
{
    UCHAR pci[PCI_COMMON_HDR_LENGTH];
    WcnSpan header;
    PCM_RESOURCE_LIST raw = NULL, translated = NULL;
    NTSTATUS status;
    uint32_t environment;
    ULONG mhi_status;
    header.bytes = pci;
    header.size = sizeof(pci);
    if (NdisMGetBusData(a->miniport, PCI_WHICHSPACE_CONFIG, 0, pci, sizeof(pci)) != sizeof(pci))
        return NDIS_STATUS_ADAPTER_NOT_FOUND;
    NdisMGetDeviceProperty(a->miniport, NULL, NULL, NULL, &raw, &translated);
    status = WcnMapBootBar(&a->bar, header, raw, translated);
    if (!NT_SUCCESS(status)) {
        TraceLoggingWrite(WcnTrace, "BarProbeFailed",
                          TraceLoggingNTStatus(status, "Status"));
        DbgPrintEx(DPFLTR_IHVNETWORK_ID, DPFLTR_ERROR_LEVEL,
                   "wcn7850: BAR0 probe failed, status 0x%08lx\n", (ULONG)status);
        return status == STATUS_INSUFFICIENT_RESOURCES ? NDIS_STATUS_RESOURCES : NDIS_STATUS_FAILURE;
    }
    /* A successful BAR probe has verified that raw has a single full descriptor. */
    TraceInterruptResources(raw, pci[4]);
    if (!a->bar.registers.io.read(&a->bar.registers, WcnBhi, 0x28, &environment))
        return NDIS_STATUS_ADAPTER_NOT_FOUND;
    mhi_status = WcnMmioRead(&a->bar.registers, 0x48);
    /* M7-9: the R4 reference, read only (the gate load logs it too); 0xFFFFFFFF in any: no reference */
    a->open_ref.mhictrl = WcnMmioRead(&a->bar.registers, WcnR1MhiCtrl);
    a->open_ref.mhistatus = mhi_status;
    a->open_ref.ee = environment;
    a->open_ref.valid = a->open_ref.mhictrl != MAXULONG && mhi_status != MAXULONG && environment != UINT32_MAX;
    TraceLoggingWrite(WcnTrace, "BootRegisters",
                      TraceLoggingHexUInt32(a->bar.length, "BarLength"),
                      TraceLoggingHexUInt32(a->bar.registers.base[0], "BhiOffset"),
                      TraceLoggingHexUInt32(a->bar.registers.base[1], "BhieOffset"),
                      TraceLoggingHexUInt32(environment, "ExecutionEnvironment"),
                      TraceLoggingHexUInt32(mhi_status, "MhiStatus"),
                      TraceLoggingHexUInt32(a->open_ref.mhictrl, "MhiCtrl"));
    DbgPrintEx(DPFLTR_IHVNETWORK_ID, DPFLTR_INFO_LEVEL,
               "wcn7850: BAR0 length 0x%lx, BHI 0x%lx, BHIe 0x%lx, EE %lu, MHISTATUS 0x%lx\n",
               a->bar.length, a->bar.registers.base[0], a->bar.registers.base[1],
               (ULONG)environment, mhi_status);
    TraceBootState(&a->bar, "Open");
    if (mhi_status == MAXULONG || environment != 0 ||
        (mhi_status & WcnMhiSysErr)) {
        TraceLoggingWrite(WcnTrace, "MhiOpenUnavailable",
                          TraceLoggingHexUInt32(environment, "ExecutionEnvironment"),
                          TraceLoggingHexUInt32(mhi_status, "MhiStatus"));
        return mhi_status == MAXULONG ? NDIS_STATUS_ADAPTER_NOT_FOUND : NDIS_STATUS_ADAPTER_NOT_READY;
    }
    return ConnectBootInterrupts(a);
}

/* The system does not go to sleep by itself while the card may write to memory. */
static NTSTATUS RequestSystemPower(WcnAdapter *a)
{
    COUNTED_REASON_CONTEXT reason;
    PVOID request = NULL;
    NTSTATUS status;
    RtlZeroMemory(&reason, sizeof(reason));
    reason.Version = DIAGNOSTIC_REASON_VERSION;
    reason.Flags = DIAGNOSTIC_REASON_SIMPLE_STRING;
    RtlInitUnicodeString(&reason.SimpleString, L"WCN7850 diagnostic driver: the card has DMA running");
    status = PoCreatePowerRequest(&request, a->fdo, &reason);
    if (!NT_SUCCESS(status)) return status;
    status = PoSetPowerRequest(request, PowerRequestSystemRequired);
    if (!NT_SUCCESS(status)) {
        PoDeletePowerRequest(request);
        return status;
    }
    a->power_request = request;
    return STATUS_SUCCESS;
}

static const NDIS_OID SupportedOids[] = {
    OID_GEN_SUPPORTED_LIST, OID_GEN_HARDWARE_STATUS, OID_GEN_MEDIA_SUPPORTED, OID_GEN_MEDIA_IN_USE,
    OID_GEN_MAXIMUM_LOOKAHEAD, OID_GEN_CURRENT_LOOKAHEAD, OID_GEN_MAXIMUM_FRAME_SIZE, OID_GEN_MAXIMUM_TOTAL_SIZE,
    OID_GEN_LINK_SPEED, OID_GEN_TRANSMIT_BUFFER_SPACE, OID_GEN_RECEIVE_BUFFER_SPACE, OID_GEN_TRANSMIT_BLOCK_SIZE,
    OID_GEN_RECEIVE_BLOCK_SIZE, OID_GEN_VENDOR_ID, OID_GEN_VENDOR_DESCRIPTION, OID_GEN_VENDOR_DRIVER_VERSION,
    OID_GEN_DRIVER_VERSION, OID_GEN_CURRENT_PACKET_FILTER, OID_GEN_MAC_OPTIONS, OID_GEN_MEDIA_CONNECT_STATUS,
    OID_GEN_MAXIMUM_SEND_PACKETS, OID_GEN_PHYSICAL_MEDIUM, OID_GEN_INTERRUPT_MODERATION, OID_GEN_STATISTICS,
    OID_GEN_XMIT_OK, OID_GEN_RCV_OK, OID_GEN_XMIT_ERROR, OID_GEN_RCV_ERROR, OID_GEN_RCV_NO_BUFFER,
    OID_802_3_PERMANENT_ADDRESS, OID_802_3_CURRENT_ADDRESS, OID_802_3_MULTICAST_LIST, OID_802_3_MAXIMUM_LIST_SIZE
};

static NDIS_STATUS SetRegistrationAttributes(WcnAdapter *a)
{
    NDIS_MINIPORT_ADAPTER_ATTRIBUTES all;
    NDIS_MINIPORT_ADAPTER_REGISTRATION_ATTRIBUTES *r = &all.RegistrationAttributes;
    RtlZeroMemory(&all, sizeof(all));
    r->Header.Type = NDIS_OBJECT_TYPE_MINIPORT_ADAPTER_REGISTRATION_ATTRIBUTES;
    r->Header.Revision = NDIS_MINIPORT_ADAPTER_REGISTRATION_ATTRIBUTES_REVISION_2;
    r->Header.Size = NDIS_SIZEOF_MINIPORT_ADAPTER_REGISTRATION_ATTRIBUTES_REVISION_2;
    r->MiniportAdapterContext = a;
    r->AttributeFlags = NDIS_MINIPORT_ATTRIBUTES_HARDWARE_DEVICE | NDIS_MINIPORT_ATTRIBUTES_BUS_MASTER;
    r->CheckForHangTimeInSeconds = 0;
    r->InterfaceType = NdisInterfacePci;
    return NdisMSetMiniportAttributes(a->miniport, &all);
}

/* WcnSsid of the adapter's registry key (REG_SZ, set by the INF). Refused before any DMA. */
static NDIS_STATUS ReadSsid(WcnAdapter *a)
{
    NDIS_CONFIGURATION_OBJECT object = {0};
    NDIS_STRING name = NDIS_STRING_CONST("WcnSsid");
    PNDIS_CONFIGURATION_PARAMETER value = NULL;
    NDIS_HANDLE configuration = NULL;
    NDIS_STATUS status;
    object.Header.Type = NDIS_OBJECT_TYPE_CONFIGURATION_OBJECT;
    object.Header.Revision = NDIS_CONFIGURATION_OBJECT_REVISION_1;
    object.Header.Size = NDIS_SIZEOF_CONFIGURATION_OBJECT_REVISION_1;
    object.NdisHandle = a->miniport;
    status = NdisOpenConfigurationEx(&object, &configuration);
    if (status == NDIS_STATUS_SUCCESS) {
        NdisReadConfiguration(&status, &value, configuration, &name, NdisParameterString);
        if (status == NDIS_STATUS_SUCCESS) {
            if (value->ParameterType == NdisParameterString)
                a->ssid_len = WcnSsidFromUtf16(value->ParameterData.StringData.Buffer,
                                               value->ParameterData.StringData.Length / sizeof(WCHAR), a->ssid);
            if (!a->ssid_len) status = NDIS_STATUS_INVALID_PARAMETER;
        }
        NdisCloseConfiguration(configuration);
    }
    TraceLoggingWrite(WcnTrace, "NdisSsid", TraceLoggingHexUInt32((ULONG)status, "Status"),
                      TraceLoggingUInt32(a->ssid_len, "Bytes"),
                      TraceLoggingBinary(a->ssid, sizeof(a->ssid), "Ssid"));
    return status == NDIS_STATUS_SUCCESS ? status : NDIS_STATUS_FAILURE;
}

static NDIS_STATUS AllocateRx(WcnAdapter *a)
{
    NET_BUFFER_LIST_POOL_PARAMETERS p = {0};
    p.Header.Type = NDIS_OBJECT_TYPE_DEFAULT;
    p.Header.Revision = NET_BUFFER_LIST_POOL_PARAMETERS_REVISION_1;
    p.Header.Size = NDIS_SIZEOF_NET_BUFFER_LIST_POOL_PARAMETERS_REVISION_1;
    p.ProtocolId = NDIS_PROTOCOL_ID_DEFAULT;
    p.fAllocateNetBuffer = TRUE;
    p.PoolTag = 'RnCW';
    a->rx_pool = NdisAllocateNetBufferListPool(a->miniport, &p);
    a->rx_mdl = NdisAllocateMdl(a->miniport, a->rx_frame, sizeof(a->rx_frame));
    return a->rx_pool && a->rx_mdl ? NDIS_STATUS_SUCCESS : NDIS_STATUS_RESOURCES;
}

/* 802.3, link down. No power management, offload, RSS or wake capabilities are declared. */
static NDIS_STATUS SetGeneralAttributes(WcnAdapter *a)
{
    NDIS_MINIPORT_ADAPTER_ATTRIBUTES all;
    NDIS_MINIPORT_ADAPTER_GENERAL_ATTRIBUTES *g = &all.GeneralAttributes;
    RtlZeroMemory(&all, sizeof(all));
    g->Header.Type = NDIS_OBJECT_TYPE_MINIPORT_ADAPTER_GENERAL_ATTRIBUTES;
    g->Header.Revision = NDIS_MINIPORT_ADAPTER_GENERAL_ATTRIBUTES_REVISION_2;
    g->Header.Size = NDIS_SIZEOF_MINIPORT_ADAPTER_GENERAL_ATTRIBUTES_REVISION_2;
    g->MediaType = NdisMedium802_3;
    g->PhysicalMediumType = NdisPhysicalMedium802_3;
    g->MtuSize = WcnNdisMtu;
    g->MaxXmitLinkSpeed = g->MaxRcvLinkSpeed = WcnNdisLinkSpeed;
    g->XmitLinkSpeed = g->RcvLinkSpeed = NDIS_LINK_SPEED_UNKNOWN;
    g->MediaConnectState = MediaConnectStateDisconnected;
    g->MediaDuplexState = MediaDuplexStateUnknown;
    g->LookaheadSize = WcnNdisMtu;
    g->MacOptions = NDIS_MAC_OPTION_COPY_LOOKAHEAD_DATA | NDIS_MAC_OPTION_TRANSFERS_NOT_PEND |
                    NDIS_MAC_OPTION_NO_LOOPBACK;
    g->SupportedPacketFilters = WcnNdisFilters;
    g->MaxMulticastListSize = WcnNdisMulticast;
    g->MacAddressLength = sizeof(a->mac);
    RtlCopyMemory(g->PermanentMacAddress, a->mac, sizeof(a->mac));
    RtlCopyMemory(g->CurrentMacAddress, a->mac, sizeof(a->mac));
    g->AccessType = NET_IF_ACCESS_BROADCAST;
    g->DirectionType = NET_IF_DIRECTION_SENDRECEIVE;
    g->ConnectionType = NET_IF_CONNECTION_DEDICATED;
    g->IfType = IF_TYPE_ETHERNET_CSMACD;
    g->IfConnectorPresent = TRUE;
    g->SupportedStatistics = NDIS_STATISTICS_XMIT_OK_SUPPORTED | NDIS_STATISTICS_RCV_OK_SUPPORTED |
                             NDIS_STATISTICS_XMIT_ERROR_SUPPORTED | NDIS_STATISTICS_RCV_ERROR_SUPPORTED |
                             NDIS_STATISTICS_RCV_NO_BUFFER_SUPPORTED | NDIS_STATISTICS_GEN_STATISTICS_SUPPORTED |
                             NDIS_STATISTICS_DIRECTED_FRAMES_RCV_SUPPORTED | NDIS_STATISTICS_DIRECTED_BYTES_RCV_SUPPORTED |
                             NDIS_STATISTICS_MULTICAST_FRAMES_RCV_SUPPORTED | NDIS_STATISTICS_MULTICAST_BYTES_RCV_SUPPORTED |
                             NDIS_STATISTICS_BROADCAST_FRAMES_RCV_SUPPORTED | NDIS_STATISTICS_BROADCAST_BYTES_RCV_SUPPORTED |
                             NDIS_STATISTICS_BYTES_RCV_SUPPORTED | NDIS_STATISTICS_RCV_DISCARDS_SUPPORTED |
                             NDIS_STATISTICS_DIRECTED_FRAMES_XMIT_SUPPORTED | NDIS_STATISTICS_DIRECTED_BYTES_XMIT_SUPPORTED |
                             NDIS_STATISTICS_MULTICAST_FRAMES_XMIT_SUPPORTED | NDIS_STATISTICS_MULTICAST_BYTES_XMIT_SUPPORTED |
                             NDIS_STATISTICS_BROADCAST_FRAMES_XMIT_SUPPORTED | NDIS_STATISTICS_BROADCAST_BYTES_XMIT_SUPPORTED |
                             NDIS_STATISTICS_BYTES_XMIT_SUPPORTED | NDIS_STATISTICS_XMIT_DISCARDS_SUPPORTED;
    g->SupportedPauseFunctions = NdisPauseFunctionsUnsupported;
    g->SupportedOidList = (PNDIS_OID)SupportedOids;
    g->SupportedOidListLength = sizeof(SupportedOids);
    return NdisMSetMiniportAttributes(a->miniport, &all);
}

static MINIPORT_INITIALIZE Initialize;
static NDIS_STATUS Initialize(NDIS_HANDLE handle, NDIS_HANDLE context, PNDIS_MINIPORT_INIT_PARAMETERS init)
{
    WcnDriver *d = context;
    WcnAdapter *a = NULL;
    NDIS_STATUS status;
    NTSTATUS nt = STATUS_SUCCESS;
    HANDLE thread;
    OBJECT_ATTRIBUTES attributes;
    LARGE_INTEGER limit;
    uint64_t begin = BootMilliseconds();
    UNREFERENCED_PARAMETER(init);
    if (!d || KeGetCurrentIrql() != PASSIVE_LEVEL) return NDIS_STATUS_FAILURE;
    status = Allocate(handle, d, &a);
    if (status != NDIS_STATUS_SUCCESS) return status;
    TraceLoggingWrite(WcnTrace, "AdapterAllocated", TraceLoggingString("NDIS 802.3", "Edge"));
    {
        DECLARE_CONST_UNICODE_STRING(stop, L"StopOnShutdown");
        DECLARE_CONST_UNICODE_STRING(window, L"LinkWindowSec");
        ReadParam(a, &window, TRUE);
        ReadParam(a, &stop, FALSE);
    }
    status = SetRegistrationAttributes(a);
    if (status == NDIS_STATUS_SUCCESS) status = ReadSsid(a);
    if (status == NDIS_STATUS_SUCCESS) status = AllocateRx(a);
    if (status == NDIS_STATUS_SUCCESS) status = OpenHardware(a);
    if (status == NDIS_STATUS_SUCCESS) {
        nt = RequestSystemPower(a);
        if (!NT_SUCCESS(nt)) status = NDIS_STATUS_RESOURCES;
    }
    if (status == NDIS_STATUS_SUCCESS) {
        InitializeObjectAttributes(&attributes, NULL, OBJ_KERNEL_HANDLE, NULL, NULL);
        nt = IoCreateSystemThread(d->object, &thread, THREAD_ALL_ACCESS, &attributes, NULL, NULL, RunMhiOpen, a);
        if (NT_SUCCESS(nt)) {
            /* The worker cannot enter the hardware path until the reference succeeds. */
            nt = ObReferenceObjectByHandle(thread, THREAD_ALL_ACCESS, *PsThreadType, KernelMode, &a->thread, NULL);
            if (!NT_SUCCESS(nt)) {
                a->thread = NULL;
                InterlockedExchange(&a->stopping, 1);
                KeSetEvent(&a->launch, IO_NO_INCREMENT, FALSE);
                ZwWaitForSingleObject(thread, FALSE, NULL);
                status = NDIS_STATUS_RESOURCES;
            } else {
                InterlockedExchange(&a->stop_ready, 1);
                KeSetEvent(&a->launch, IO_NO_INCREMENT, FALSE);
            }
            ZwClose(thread);
        } else {
            status = NDIS_STATUS_RESOURCES;
        }
    }
    if (status == NDIS_STATUS_SUCCESS) {
        /* MAC address from WMI_READY, or the end of the worker */
        limit.QuadPart = -(LONGLONG)InitializeMs * 10000;
        KeWaitForSingleObject(&a->started, Executive, KernelMode, FALSE, &limit);
        status = InterlockedCompareExchange(&a->mac_known, 0, 0) ? SetGeneralAttributes(a)
                                                                  : NDIS_STATUS_ADAPTER_NOT_READY;
    }
    TraceLoggingWrite(WcnTrace, "NdisInitialize", TraceLoggingHexUInt32((ULONG)status, "Status"),
                      TraceLoggingNTStatus(nt, "NtStatus"),
                      TraceLoggingBinary(a->mac, sizeof(a->mac), "Mac"),
                      TraceLoggingBoolean(a->power_request != NULL, "PowerRequest"),
                      TraceLoggingUInt32((ULONG)(BootMilliseconds() - begin), "ElapsedMs"));
    if (status != NDIS_STATUS_SUCCESS) ReleaseAdapter(a);
    return status;
}

static MINIPORT_HALT Halt;
static VOID Halt(NDIS_HANDLE ctx, NDIS_HALT_ACTION action)
{
    WcnAdapter *a = ctx;
    TraceLoggingWrite(WcnTrace, "NdisHalt", TraceLoggingUInt32(action, "Action"));
    if (action == NdisHaltDeviceSurpriseRemoved) {
        WcnMmioRemove(&a->bar.registers);
        InterlockedExchange(&a->removed, 1);
    } else {                         /* M7-10: WcnStopChip first, unless Shutdown already ran it */
        WcnStopCaller c;
        StopCaller(&c, a);
        WcnStopAsk(&c, WcnStopHalt, 0, KeGetCurrentIrql() == PASSIVE_LEVEL);
    }
    TxSuspend(a, TRUE);
    StopAndWait(a);
    TraceLoggingWrite(WcnTrace, "HaltDmaRetained", TraceLoggingBoolean(a->bar_retained, "DmaRetained"),
                      TraceLoggingBoolean(a->bar_retained, "PowerOffRequired"));
    M7R2Gate(a, "Halt");
    ReleaseAdapter(a);
}

static MINIPORT_PAUSE Pause;
static NDIS_STATUS Pause(NDIS_HANDLE ctx, PNDIS_MINIPORT_PAUSE_PARAMETERS parameters)
{
    WcnAdapter *a = ctx;
    UNREFERENCED_PARAMETER(parameters);
    TxSuspend(a, FALSE);
    if (a->running) {
        ExWaitForRundownProtectionRelease(&a->rx_run);   /* no indication is running or will start */
        a->running = FALSE;
    }
    TraceLoggingWrite(WcnTrace, "NdisPause");
    return NDIS_STATUS_SUCCESS;          /* no queued or detached send remains */
}

static MINIPORT_RESTART Restart;
static NDIS_STATUS Restart(NDIS_HANDLE ctx, PNDIS_MINIPORT_RESTART_PARAMETERS parameters)
{
    WcnAdapter *a = ctx;
    UNREFERENCED_PARAMETER(parameters);
    if (!a->running) {
        ExReInitializeRundownProtection(&a->tx_run);
        ExReInitializeRundownProtection(&a->rx_run);
        a->running = TRUE;
    }
    {
        KIRQL irql;
        KeAcquireSpinLock(&a->tx_lock, &irql);
        a->tx_paused = FALSE;
        KeReleaseSpinLock(&a->tx_lock, irql);
    }
    TraceLoggingWrite(WcnTrace, "NdisRestart");
    return NDIS_STATUS_SUCCESS;
}

/* M7-10: NdisShutdownPowerOff (PASSIVE): the worker runs WcnStopChip, waited for at most 30 s, then stopping
   (WcnStopAsk). NdisShutdownBugCheck (any IRQL; NDIS 6.30+ calls it only with REGISTER_BUGCHECK_CALLBACK, not set
   here): nothing at all. Nothing is freed. 0.7.0.63: StopOnShutdown 0 -> only stopping and msi off, as 0.7.0.53
   (WcnShutdownAsk). */
static MINIPORT_SHUTDOWN Shutdown;
static VOID Shutdown(NDIS_HANDLE ctx, NDIS_SHUTDOWN_ACTION action)
{
    WcnStopCaller c;
    StopCaller(&c, ctx);
    WcnShutdownAsk(&c, ((WcnAdapter *)ctx)->stop_on_shutdown, action == NdisShutdownBugCheck,
                   KeGetCurrentIrql() == PASSIVE_LEVEL);
}

/* Copies one frame into a free slot as native wifi; the worker does the rest. */
static NDIS_STATUS QueueFrame(WcnAdapter *a, PNET_BUFFER buffer)
{
    ULONG n = NET_BUFFER_DATA_LENGTH(buffer);
    NDIS_STATUS status = NDIS_STATUS_SUCCESS;
    unsigned slot;

    if (!InterlockedCompareExchange(&a->link_up, 0, 0)) {
        InterlockedIncrement64(&a->tx_errors);
        return NDIS_STATUS_MEDIA_DISCONNECTED;
    }
    if (n < WcnEthHeader || n > WcnEthMax) {
        InterlockedIncrement64(&a->tx_errors);
        return NDIS_STATUS_INVALID_LENGTH;
    }

    if (!a->tx_open) {
        InterlockedIncrement64(&a->tx_discards);
        status = NDIS_STATUS_FAILURE;
    } else if ((slot = WcnTxTake(&a->txq)) == 0) {
        InterlockedIncrement64(&a->tx_no_slot);
        InterlockedIncrement64(&a->tx_discards);
        status = NDIS_STATUS_RESOURCES;
    } else {
        const uint8_t *eth = NdisGetDataBuffer(buffer, n, a->tx_frame, 1, 0);
        uint8_t *frame = a->tx_cpu + (size_t)(slot - 1) * WcnTxSlotBytes;
        size_t bytes = eth ? WcnEthToNwifi(eth, n, a->bssid, a->mac, frame, WcnTxSlotBytes) : 0;
        if (bytes && a->tx_protect && !WcnTxProtect(frame)) {
            WcnTxGiveBack(&a->txq, slot);        /* EAPOL belongs to the driver */
            InterlockedIncrement64(&a->tx_discards);
            status = NDIS_STATUS_FAILURE;
        } else if (bytes) {
            /* the class of the destination for the statistics */
            WcnTxPut(&a->txq, slot, (unsigned)bytes, n, (unsigned)WcnEthFilter(eth, eth, WcnNdisFilters, NULL, 0));
        } else {
            WcnTxGiveBack(&a->txq, slot);
            InterlockedIncrement64(&a->tx_errors);
            status = NDIS_STATUS_INVALID_PACKET;
        }
    }

    return status;
}

/* Called under tx_lock. All buffers of this NBL fit without the service reserve. */
static NDIS_STATUS TxCopy(WcnAdapter *a, PNET_BUFFER_LIST n, unsigned count)
{
    NDIS_STATUS status = NDIS_STATUS_SUCCESS;
    if (count > 1) a->tx_checkpoint = a->txq;
    for (PNET_BUFFER b = NET_BUFFER_LIST_FIRST_NB(n); b; b = NET_BUFFER_NEXT_NB(b)) {
        status = QueueFrame(a, b);
        if (status != NDIS_STATUS_SUCCESS) {
            if (count > 1) a->txq = a->tx_checkpoint;
            break;
        }
    }
    return status;
}

/* The worker rechecks after WBM completions and when cancellation exposes a
   smaller head. Do not retain a pointer to a completed NBL on the next pass. */
static void TxDrain(WcnAdapter *a)
{
    WcnTxBacklog *q = &a->backlog;
    PNET_BUFFER_LIST done = NULL, *tail = &done;
    KIRQL irql;
    KeAcquireSpinLock(&a->tx_lock, &irql);
    if (!q->depth || q->fifo[q->head].buffers + WcnTxReserve > a->txq.free_count ||
        !ExAcquireRundownProtection(&a->tx_run)) {
        KeReleaseSpinLock(&a->tx_lock, irql);
        return;
    }
    for (unsigned budget = q->depth; budget && q->depth && !a->tx_paused && a->tx_open; --budget) {
        WcnTxWait *entry = &q->fifo[q->head];
        PNET_BUFFER_LIST n = entry->list;
        uint64_t waited;
        if (entry->buffers + WcnTxReserve > a->txq.free_count) break;
        waited = BootMilliseconds() - entry->since;
        if (waited > q->wait_max_ms) q->wait_max_ms = waited;
        NET_BUFFER_LIST_STATUS(n) = TxCopy(a, n, entry->buffers);
        entry->list = NULL;
        q->head = (q->head + 1) % WcnTxWaitMax;
        --q->depth;
        *tail = n;
        tail = &NET_BUFFER_LIST_NEXT_NBL(n);
        KeReleaseSpinLock(&a->tx_lock, irql);
        KeAcquireSpinLock(&a->tx_lock, &irql);
    }
    KeReleaseSpinLock(&a->tx_lock, irql);
    TxComplete(a, done);
    ExReleaseRundownProtection(&a->tx_run);
}

static MINIPORT_SEND_NET_BUFFER_LISTS Send;
static VOID Send(NDIS_HANDLE ctx, PNET_BUFFER_LIST list, NDIS_PORT_NUMBER port, ULONG flags)
{
    WcnAdapter *a = ctx;
    WcnTxBacklog *q = &a->backlog;
    PNET_BUFFER_LIST done = NULL, *tail = &done;
    BOOLEAN wake = FALSE, active = ExAcquireRundownProtection(&a->tx_run);
    UNREFERENCED_PARAMETER(port);
    UNREFERENCED_PARAMETER(flags);
    while (list) {
        PNET_BUFFER_LIST n = list;
        KIRQL irql;
        unsigned count = 0;
        NDIS_STATUS status;
        list = NET_BUFFER_LIST_NEXT_NBL(n);
        NET_BUFFER_LIST_NEXT_NBL(n) = NULL;
        for (PNET_BUFFER b = NET_BUFFER_LIST_FIRST_NB(n); b && count <= WcnTxDataSlots; b = NET_BUFFER_NEXT_NB(b))
            ++count;
        KeAcquireSpinLock(&a->tx_lock, &irql);
        if (!active || a->tx_paused) status = NDIS_STATUS_PAUSED;
        else if (!a->tx_open || !InterlockedCompareExchange(&a->link_up, 0, 0))
            status = NDIS_STATUS_MEDIA_DISCONNECTED;
        else if (!count) status = NDIS_STATUS_INVALID_PACKET;
        else if (count > WcnTxDataSlots || q->depth == WcnTxWaitMax) {
            if (count > WcnTxDataSlots) ++q->oversize;
            else ++q->full;
            InterlockedIncrement64(&a->tx_discards);
            status = NDIS_STATUS_RESOURCES;
        } else if (q->depth || count + WcnTxReserve > a->txq.free_count) {
            WcnTxWait *entry = &q->fifo[(q->head + q->depth) % WcnTxWaitMax];
            entry->list = n;
            entry->since = BootMilliseconds();
            entry->buffers = count;
            ++q->queued;
            if (++q->depth > q->maximum) q->maximum = q->depth;
            status = NDIS_STATUS_PENDING;
        } else status = TxCopy(a, n, count);
        KeReleaseSpinLock(&a->tx_lock, irql);
        if (status == NDIS_STATUS_PENDING || status == NDIS_STATUS_SUCCESS) wake = TRUE;
        if (status != NDIS_STATUS_PENDING) {
            NET_BUFFER_LIST_STATUS(n) = status;
            *tail = n;
            tail = &NET_BUFFER_LIST_NEXT_NBL(n);
        }
    }
    if (wake) KeSetEvent(&a->boot_irq, IO_NO_INCREMENT, FALSE);
    TxComplete(a, done);
    if (active) ExReleaseRundownProtection(&a->tx_run);
}

static MINIPORT_RETURN_NET_BUFFER_LISTS Return;
static VOID Return(NDIS_HANDLE ctx, PNET_BUFFER_LIST list, ULONG flags)
{
    UNREFERENCED_PARAMETER(ctx); UNREFERENCED_PARAMETER(list); UNREFERENCED_PARAMETER(flags);
}

static MINIPORT_CANCEL_SEND CancelSend;
static VOID CancelSend(NDIS_HANDLE ctx, PVOID id)
{
    WcnAdapter *a = ctx;
    PNET_BUFFER_LIST done;
    KIRQL irql;
    if (!ExAcquireRundownProtection(&a->tx_run)) return;
    KeAcquireSpinLock(&a->tx_lock, &irql);
    done = TxRemove(a, FALSE, id, NDIS_STATUS_SEND_ABORTED);
    KeReleaseSpinLock(&a->tx_lock, irql);
    if (done) KeSetEvent(&a->boot_irq, IO_NO_INCREMENT, FALSE);
    TxComplete(a, done);
    ExReleaseRundownProtection(&a->tx_run);
}

static NDIS_STATUS OidQuery(WcnAdapter *a, PNDIS_OID_REQUEST request)
{
    static const char description[] = "Qualcomm NCM865 (WCN7850 diagnostic miniport)";
    NDIS_INTERRUPT_MODERATION_PARAMETERS moderation = {0};
    NDIS_STATISTICS_INFO statistics = {0};
    ULONG value = 0, bytes = sizeof(value), room = request->DATA.QUERY_INFORMATION.InformationBufferLength;
    ULONG64 counter = 0;
    const void *data = &value;
    BOOLEAN is_counter = FALSE;
    switch (request->DATA.QUERY_INFORMATION.Oid) {
    case OID_GEN_CURRENT_PACKET_FILTER: value = CurrentFilter(a); break;
    case OID_GEN_CURRENT_LOOKAHEAD: value = a->lookahead; break;
    case OID_GEN_MAXIMUM_LOOKAHEAD: case OID_GEN_MAXIMUM_FRAME_SIZE: value = WcnNdisMtu; break;
    case OID_GEN_MAXIMUM_TOTAL_SIZE: case OID_GEN_TRANSMIT_BLOCK_SIZE: case OID_GEN_RECEIVE_BLOCK_SIZE:
        value = WcnNdisFrameMax; break;
    case OID_GEN_TRANSMIT_BUFFER_SPACE: value = WcnTxDataSlots * WcnNdisFrameMax; break;
    case OID_GEN_RECEIVE_BUFFER_SPACE: value = WcnRefillBuffers * WcnNdisFrameMax; break;
    case OID_GEN_VENDOR_ID: value = a->mac[0] | a->mac[1] << 8 | a->mac[2] << 16; break;
    case OID_GEN_VENDOR_DRIVER_VERSION: value = 7; break;
    case OID_GEN_VENDOR_DESCRIPTION: data = description; bytes = sizeof(description); break;
    case OID_802_3_PERMANENT_ADDRESS: case OID_802_3_CURRENT_ADDRESS: data = a->mac; bytes = sizeof(a->mac); break;
    case OID_802_3_MAXIMUM_LIST_SIZE: value = WcnNdisMulticast; break;
    case OID_802_3_MULTICAST_LIST: data = a->multicast; bytes = a->multicast_count * 6; break;
    case OID_GEN_XMIT_OK:
        is_counter = TRUE;
        counter = (ULONG64)(a->tx_packets[WcnEthUnicast] + a->tx_packets[WcnEthMulticast] +
                            a->tx_packets[WcnEthBroadcast]);
        break;
    case OID_GEN_RCV_OK:
        is_counter = TRUE;
        counter = (ULONG64)(a->rx_packets[WcnEthUnicast] + a->rx_packets[WcnEthMulticast] +
                            a->rx_packets[WcnEthBroadcast]);
        break;
    case OID_GEN_RCV_ERROR: is_counter = TRUE; counter = (ULONG64)a->rx_errors; break;
    case OID_GEN_RCV_NO_BUFFER: is_counter = TRUE; counter = (ULONG64)a->rx_no_buffer; break;
    case OID_GEN_XMIT_ERROR: is_counter = TRUE; counter = (ULONG64)a->tx_errors; break;
    case OID_GEN_INTERRUPT_MODERATION:
        moderation.Header.Type = NDIS_OBJECT_TYPE_DEFAULT;
        moderation.Header.Revision = NDIS_INTERRUPT_MODERATION_PARAMETERS_REVISION_1;
        moderation.Header.Size = NDIS_SIZEOF_INTERRUPT_MODERATION_PARAMETERS_REVISION_1;
        moderation.InterruptModeration = NdisInterruptModerationNotSupported;
        data = &moderation;
        bytes = NDIS_SIZEOF_INTERRUPT_MODERATION_PARAMETERS_REVISION_1;
        break;
    case OID_GEN_STATISTICS:
        statistics.Header.Type = NDIS_OBJECT_TYPE_DEFAULT;
        statistics.Header.Revision = NDIS_STATISTICS_INFO_REVISION_1;
        statistics.Header.Size = NDIS_SIZEOF_STATISTICS_INFO_REVISION_1;
        statistics.SupportedStatistics =
            NDIS_STATISTICS_FLAGS_VALID_XMIT_ERROR | NDIS_STATISTICS_FLAGS_VALID_XMIT_DISCARDS |
            NDIS_STATISTICS_FLAGS_VALID_RCV_ERROR | NDIS_STATISTICS_FLAGS_VALID_RCV_DISCARDS |
            NDIS_STATISTICS_FLAGS_VALID_BYTES_RCV | NDIS_STATISTICS_FLAGS_VALID_BYTES_XMIT |
            NDIS_STATISTICS_FLAGS_VALID_DIRECTED_FRAMES_XMIT | NDIS_STATISTICS_FLAGS_VALID_DIRECTED_BYTES_XMIT |
            NDIS_STATISTICS_FLAGS_VALID_MULTICAST_FRAMES_XMIT | NDIS_STATISTICS_FLAGS_VALID_MULTICAST_BYTES_XMIT |
            NDIS_STATISTICS_FLAGS_VALID_BROADCAST_FRAMES_XMIT | NDIS_STATISTICS_FLAGS_VALID_BROADCAST_BYTES_XMIT |
            NDIS_STATISTICS_FLAGS_VALID_DIRECTED_FRAMES_RCV | NDIS_STATISTICS_FLAGS_VALID_DIRECTED_BYTES_RCV |
            NDIS_STATISTICS_FLAGS_VALID_MULTICAST_FRAMES_RCV | NDIS_STATISTICS_FLAGS_VALID_MULTICAST_BYTES_RCV |
            NDIS_STATISTICS_FLAGS_VALID_BROADCAST_FRAMES_RCV | NDIS_STATISTICS_FLAGS_VALID_BROADCAST_BYTES_RCV;
        statistics.ifOutErrors = (ULONG64)a->tx_errors;
        statistics.ifOutDiscards = (ULONG64)a->tx_discards;
        statistics.ifHCOutUcastPkts = (ULONG64)a->tx_packets[WcnEthUnicast];
        statistics.ifHCOutMulticastPkts = (ULONG64)a->tx_packets[WcnEthMulticast];
        statistics.ifHCOutBroadcastPkts = (ULONG64)a->tx_packets[WcnEthBroadcast];
        statistics.ifHCOutUcastOctets = (ULONG64)a->tx_bytes[WcnEthUnicast];
        statistics.ifHCOutMulticastOctets = (ULONG64)a->tx_bytes[WcnEthMulticast];
        statistics.ifHCOutBroadcastOctets = (ULONG64)a->tx_bytes[WcnEthBroadcast];
        statistics.ifHCOutOctets = statistics.ifHCOutUcastOctets + statistics.ifHCOutMulticastOctets +
                                   statistics.ifHCOutBroadcastOctets;
        statistics.ifInErrors = (ULONG64)a->rx_errors;
        statistics.ifInDiscards = (ULONG64)(a->rx_no_buffer + a->rx_discards);
        statistics.ifHCInUcastPkts = (ULONG64)a->rx_packets[WcnEthUnicast];
        statistics.ifHCInMulticastPkts = (ULONG64)a->rx_packets[WcnEthMulticast];
        statistics.ifHCInBroadcastPkts = (ULONG64)a->rx_packets[WcnEthBroadcast];
        statistics.ifHCInUcastOctets = (ULONG64)a->rx_bytes[WcnEthUnicast];
        statistics.ifHCInMulticastOctets = (ULONG64)a->rx_bytes[WcnEthMulticast];
        statistics.ifHCInBroadcastOctets = (ULONG64)a->rx_bytes[WcnEthBroadcast];
        statistics.ifHCInOctets = statistics.ifHCInUcastOctets + statistics.ifHCInMulticastOctets +
                                  statistics.ifHCInBroadcastOctets;
        data = &statistics;
        bytes = NDIS_SIZEOF_STATISTICS_INFO_REVISION_1;
        break;
    default:
        return NDIS_STATUS_NOT_SUPPORTED;
    }
    if (is_counter) {                    /* 32 or 64 bits by the size of the buffer */
        value = (ULONG)counter;
        if (room >= sizeof(counter)) { data = &counter; bytes = sizeof(counter); }
    }
    if (room < bytes) {
        request->DATA.QUERY_INFORMATION.BytesNeeded = bytes;
        return NDIS_STATUS_BUFFER_TOO_SHORT;
    }
    if (bytes && !request->DATA.QUERY_INFORMATION.InformationBuffer) return NDIS_STATUS_INVALID_DATA;
    if (bytes) RtlCopyMemory(request->DATA.QUERY_INFORMATION.InformationBuffer, data, bytes);
    request->DATA.QUERY_INFORMATION.BytesWritten = bytes;
    return NDIS_STATUS_SUCCESS;
}

static NDIS_STATUS OidSet(WcnAdapter *a, PNDIS_OID_REQUEST request)
{
    const void *data = request->DATA.SET_INFORMATION.InformationBuffer;
    ULONG bytes = request->DATA.SET_INFORMATION.InformationBufferLength, value = 0;
    request->DATA.SET_INFORMATION.BytesRead = request->DATA.SET_INFORMATION.BytesNeeded = 0;
    if (bytes >= sizeof(value) && data) RtlCopyMemory(&value, data, sizeof(value));
    if (bytes && !data) return NDIS_STATUS_INVALID_DATA;
    switch (request->DATA.SET_INFORMATION.Oid) {
    case OID_GEN_CURRENT_PACKET_FILTER:
    case OID_GEN_CURRENT_LOOKAHEAD:
        if (bytes < sizeof(value)) {
            request->DATA.SET_INFORMATION.BytesNeeded = sizeof(value);
            return NDIS_STATUS_INVALID_LENGTH;
        }
        if (request->DATA.SET_INFORMATION.Oid == OID_GEN_CURRENT_LOOKAHEAD) {
            if (value > WcnNdisMtu) return NDIS_STATUS_INVALID_DATA;
            a->lookahead = value;
        } else {
            if (value & ~(ULONG)WcnNdisFilters) return NDIS_STATUS_NOT_SUPPORTED;
            KIRQL irql;
            KeAcquireSpinLock(&a->oid_lock, &irql);
            a->filter = value;
            KeReleaseSpinLock(&a->oid_lock, irql);
        }
        request->DATA.SET_INFORMATION.BytesRead = sizeof(value);
        return NDIS_STATUS_SUCCESS;
    case OID_802_3_MULTICAST_LIST:
        if (bytes % 6) return NDIS_STATUS_INVALID_LENGTH;
        if (bytes > sizeof(a->multicast)) {
            request->DATA.SET_INFORMATION.BytesNeeded = sizeof(a->multicast);
            return NDIS_STATUS_MULTICAST_FULL;
        }
        for (ULONG i = 0; i < bytes; i += 6)
            if (!(((const UCHAR *)data)[i] & 1)) return NDIS_STATUS_INVALID_DATA;
        {
            KIRQL irql;
            KeAcquireSpinLock(&a->oid_lock, &irql);
            if (bytes) RtlCopyMemory(a->multicast, data, bytes);
            a->multicast_count = bytes / 6;
            KeReleaseSpinLock(&a->oid_lock, irql);
        }
        request->DATA.SET_INFORMATION.BytesRead = bytes;
        return NDIS_STATUS_SUCCESS;
    case OID_PNP_SET_POWER:
        if (bytes < sizeof(value)) {
            request->DATA.SET_INFORMATION.BytesNeeded = sizeof(value);
            return NDIS_STATUS_INVALID_LENGTH;
        }
        /* Reject unsupported power requests without changing state. */
        return NDIS_STATUS_NOT_SUPPORTED;
    default:
        return NDIS_STATUS_NOT_SUPPORTED;
    }
}

/* Every request is completed here, none is pended. */
static MINIPORT_OID_REQUEST Oid;
static NDIS_STATUS Oid(NDIS_HANDLE ctx, PNDIS_OID_REQUEST request)
{
    WcnAdapter *a = ctx;
    NDIS_STATUS status = NDIS_STATUS_NOT_SUPPORTED;
    switch (request->RequestType) {
    case NdisRequestQueryInformation:
    case NdisRequestQueryStatistics: status = OidQuery(a, request); break;
    case NdisRequestSetInformation: status = OidSet(a, request); break;
    default: break;
    }
    if (request->DATA.QUERY_INFORMATION.Oid != OID_GEN_STATISTICS)
        TraceLoggingWrite(WcnTrace, "NdisOid",
                      TraceLoggingHexUInt32(request->DATA.QUERY_INFORMATION.Oid, "Oid"),
                      TraceLoggingUInt32(request->RequestType, "RequestType"),
                      TraceLoggingHexUInt32((ULONG)status, "Status"));
    return status;
}
static MINIPORT_CANCEL_OID_REQUEST CancelOid;
static VOID CancelOid(NDIS_HANDLE ctx, PVOID id)
{
    UNREFERENCED_PARAMETER(ctx); UNREFERENCED_PARAMETER(id);
}
static MINIPORT_UNLOAD Unload;
static VOID Unload(PDRIVER_OBJECT object)
{
    UNREFERENCED_PARAMETER(object);
    NdisMDeregisterMiniportDriver(driver.registration);
    driver.registration=NULL;
    WdfDriverMiniportUnload(driver.framework);
    TraceLoggingUnregister(WcnTrace);
}

DRIVER_INITIALIZE DriverEntry;
NTSTATUS DriverEntry(PDRIVER_OBJECT object, PUNICODE_STRING registry)
{
    WDF_DRIVER_CONFIG config;
    NDIS_MINIPORT_DRIVER_CHARACTERISTICS n={0};
    NTSTATUS status;
    driver.object = object;
    WDF_DRIVER_CONFIG_INIT(&config,WDF_NO_EVENT_CALLBACK);
    config.DriverInitFlags |= WdfDriverInitNoDispatchOverride;
    status=WdfDriverCreate(object,registry,WDF_NO_OBJECT_ATTRIBUTES,&config,&driver.framework);
    if (!NT_SUCCESS(status)) return status;
    TraceLoggingRegister(WcnTrace);

    n.Header.Type=NDIS_OBJECT_TYPE_MINIPORT_DRIVER_CHARACTERISTICS;
    n.Header.Revision=NDIS_MINIPORT_DRIVER_CHARACTERISTICS_REVISION_2;
    n.Header.Size=NDIS_SIZEOF_MINIPORT_DRIVER_CHARACTERISTICS_REVISION_2;
    n.MajorNdisVersion=6; n.MinorNdisVersion=50;
    n.MajorDriverVersion=0; n.MinorDriverVersion=7;
    n.InitializeHandlerEx=Initialize; n.HaltHandlerEx=Halt;
    n.UnloadHandler=Unload;
    n.PauseHandler=Pause; n.RestartHandler=Restart;
    n.OidRequestHandler=Oid; n.CancelOidRequestHandler=CancelOid;
    n.SendNetBufferListsHandler=Send; n.ReturnNetBufferListsHandler=Return;
    n.CancelSendHandler=CancelSend;
    n.CheckForHangHandlerEx=NULL; n.ResetHandlerEx=NULL;   /* both optional; the card has no reset */
    n.DevicePnPEventNotifyHandler=DevicePnpEvent;
    n.ShutdownHandlerEx=Shutdown;
    status=(NTSTATUS)NdisMRegisterMiniportDriver(object,registry,&driver,&n,&driver.registration);
    if (status!=NDIS_STATUS_SUCCESS) {
        TraceLoggingWrite(WcnTrace, "RegistrationFailed",
                          TraceLoggingNTStatus(status, "Status"));
        TraceLoggingUnregister(WcnTrace);
        WdfDriverMiniportUnload(driver.framework);
    }
    return status;
}

#include <ntddk.h>
#include "wcn.h"

/* Caller holds a live, referenced GUID_BUS_INTERFACE_STANDARD for its own
   started PCI function. Caller owns the reference and the PnP lifetime. */
NTSTATUS WcnReadPciIdentity(const BUS_INTERFACE_STANDARD *bus, WcnPciId *id)
{
    UCHAR header[PCI_COMMON_HDR_LENGTH];
    WcnSpan config;
    ULONG count;
    if (!id)
        return STATUS_INVALID_PARAMETER;
    RtlZeroMemory(id, sizeof(*id));
    if (!bus || !bus->GetBusData)
        return STATUS_INVALID_PARAMETER;
    count = bus->GetBusData(bus->Context, PCI_WHICHSPACE_CONFIG,
                            header, 0, sizeof(header));
    if (count != sizeof(header))
        return STATUS_DEVICE_DATA_ERROR;
    config.bytes = header;
    config.size = count;
    return WcnIdentifyPci(config, id) == WcnOk ?
        STATUS_SUCCESS : STATUS_NO_SUCH_DEVICE;
}

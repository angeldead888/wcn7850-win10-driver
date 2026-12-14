#include "bar_windows.h"

static NTSTATUS ReadBarAddress(WcnSpan pci, uint64_t *address)
{
    WcnPciId id;
    ULONG low, high = 0;
    if (WcnIdentifyPci(pci, &id) != WcnOk || id.subvendor != 0x105b ||
        id.subdevice != 0xe0f7 || id.pci_revision != 1)
        return STATUS_NO_SUCH_DEVICE;
    /* Type 0 PCI header; command bit 1 enables memory decoding. */
    if (!(pci.bytes[4] & 2u)) return STATUS_DEVICE_NOT_READY;
    RtlCopyMemory(&low, pci.bytes + 0x10, sizeof(low));
    if ((low & 7u) == 4u)
        RtlCopyMemory(&high, pci.bytes + 0x14, sizeof(high));
    else if ((low & 7u) != 0)
        return STATUS_DEVICE_DATA_ERROR;
    *address = ((uint64_t)high << 32) | (low & ~15u);
    return *address ? STATUS_SUCCESS : STATUS_DEVICE_DATA_ERROR;
}

NTSTATUS WcnMapBootBar(WcnMappedBar *bar, WcnSpan pci,
                       const CM_RESOURCE_LIST *raw, const CM_RESOURCE_LIST *translated)
{
    const CM_PARTIAL_RESOURCE_LIST *r, *t;
    const CM_PARTIAL_RESOURCE_DESCRIPTOR *match = NULL;
    uint64_t address;
    ULONG i, length;
    void *mapping;
    NTSTATUS status;
    if (!bar || bar->registers.bar || bar->length) return STATUS_INVALID_DEVICE_STATE;
    status = ReadBarAddress(pci, &address);
    if (!NT_SUCCESS(status)) return status;
    /* A single PCI function has one full descriptor. Fail closed if the bus
       supplies a resource topology for which ordinal pairing is ambiguous. */
    if (!raw || !translated || raw->Count != 1 || translated->Count != 1)
        return STATUS_DEVICE_CONFIGURATION_ERROR;
    r = &raw->List[0].PartialResourceList;
    t = &translated->List[0].PartialResourceList;
    if (r->Count != t->Count) return STATUS_DEVICE_CONFIGURATION_ERROR;
    for (i = 0; i < r->Count; ++i) {
        const CM_PARTIAL_RESOURCE_DESCRIPTOR *rd = &r->PartialDescriptors[i];
        const CM_PARTIAL_RESOURCE_DESCRIPTOR *td = &t->PartialDescriptors[i];
        if (rd->Type != CmResourceTypeMemory || (uint64_t)rd->u.Memory.Start.QuadPart != address)
            continue;
        if (match || td->Type != CmResourceTypeMemory ||
            rd->u.Memory.Length != td->u.Memory.Length ||
            (td->Flags & (CM_RESOURCE_MEMORY_READ_ONLY | CM_RESOURCE_MEMORY_WRITE_ONLY)))
            return STATUS_DEVICE_CONFIGURATION_ERROR;
        match = td;
    }
    if (!match) return STATUS_DEVICE_CONFIGURATION_ERROR;
    length = match->u.Memory.Length;
    if (length < 0xb4 || (match->u.Memory.Start.QuadPart & 3) ||
        match->u.Memory.Start.QuadPart <= 0 ||
        (uint64_t)match->u.Memory.Start.QuadPart > UINT64_MAX - (length - 1u))
        return STATUS_DEVICE_CONFIGURATION_ERROR;
    mapping = MmMapIoSpaceEx(match->u.Memory.Start, length, PAGE_READWRITE | PAGE_NOCACHE);
    if (!mapping) return STATUS_INSUFFICIENT_RESOURCES;
    status = WcnBindBootMmio(&bar->registers, mapping, length);
    if (!NT_SUCCESS(status)) {
        MmUnmapIoSpace(mapping, length);
        return status;
    }
    bar->length = length;
    return STATUS_SUCCESS;
}

void WcnUnmapBootBar(WcnMappedBar *bar)
{
    if (bar && bar->registers.bar) {
        MmUnmapIoSpace((void *)bar->registers.bar, bar->length);
        RtlZeroMemory(bar, sizeof(*bar));
    }
}

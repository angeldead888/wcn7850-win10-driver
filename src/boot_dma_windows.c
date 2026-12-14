#include "boot_dma_windows.h"
#include <string.h>

#define WCN_POOL_TAG 'DnCW'

struct WcnBootDma {
    WDFCOMMONBUFFER vector;
    size_t count;
    uint32_t first_size;
    int separate_elf;
    WDFCOMMONBUFFER segments[ANYSIZE_ARRAY];
};

void WcnReleaseBootDma(WcnBootDma **owner)
{
    WcnBootDma *boot;
    size_t i;
    if (!owner || !*owner)
        return;
    boot = *owner;
    *owner = NULL;
    if (boot->vector)
        WdfObjectDelete(boot->vector);
    for (i = 0; i < boot->count; ++i)
        WdfObjectDelete(boot->segments[i]);
    ExFreePoolWithTag(boot, WCN_POOL_TAG);
}

NTSTATUS WcnCreateBootDma(WDFDMAENABLER enabler, WcnSpan firmware, WcnBootDma **owner)
{
    WcnBootDma *boot;
    WcnMappedBuffer *views;
    size_t count, i, remaining;
    NTSTATUS status = STATUS_INSUFFICIENT_RESOURCES;
    if (!owner || !enabler || !firmware.bytes || !firmware.size)
        return STATUS_INVALID_PARAMETER;
    if (*owner)
        return STATUS_INVALID_DEVICE_STATE;
#if WCN_BHI_PREFIX_SIZE != WCN_BOOT_SEGMENT_SIZE
    if (firmware.size >= WCN_BHI_PREFIX_SIZE + 4 &&
        memcmp(firmware.bytes + WCN_BHI_PREFIX_SIZE, "\x7f" "ELF", 4) == 0)
        return STATUS_NOT_SUPPORTED; /* Split ELF is not aligned to our BHIe segments. */
#endif
    count = 1 + (firmware.size - 1) / WCN_BOOT_SEGMENT_SIZE;
    /* count is bounded by ceil(SIZE_MAX / 512 KiB), so array and
       16-byte descriptor products fit in size_t on the x64 target. */
    boot = ExAllocatePool2(POOL_FLAG_NON_PAGED,
        offsetof(WcnBootDma, segments) + count * sizeof(WDFCOMMONBUFFER), WCN_POOL_TAG);
    if (!boot)
        return status;
    boot->first_size = (uint32_t)(firmware.size < WCN_BHI_PREFIX_SIZE ?
        firmware.size : WCN_BHI_PREFIX_SIZE);
    boot->separate_elf = firmware.size >= WCN_BHI_PREFIX_SIZE + 4 &&
        memcmp(firmware.bytes + WCN_BHI_PREFIX_SIZE, "\x7f" "ELF", 4) == 0;
    views = ExAllocatePool2(POOL_FLAG_NON_PAGED, count * sizeof(*views), WCN_POOL_TAG);
    if (!views)
        goto cleanup;

    remaining = firmware.size;
    for (i = 0; i < count; ++i) {
        size_t length = remaining < WCN_BOOT_SEGMENT_SIZE ? remaining : WCN_BOOT_SEGMENT_SIZE;
        WDFCOMMONBUFFER segment;
        status = WdfCommonBufferCreate(enabler, length, WDF_NO_OBJECT_ATTRIBUTES, &segment);
        if (!NT_SUCCESS(status))
            goto cleanup;
        boot->segments[boot->count++] = segment;
        views[i].cpu = WdfCommonBufferGetAlignedVirtualAddress(segment);
        views[i].device_address = (uint64_t)WdfCommonBufferGetAlignedLogicalAddress(segment).QuadPart;
        views[i].capacity = length;
        remaining -= length;
    }

    {
        WDFCOMMONBUFFER vector;
        status = WdfCommonBufferCreate(enabler, count * 16, WDF_NO_OBJECT_ATTRIBUTES, &vector);
        if (!NT_SUCCESS(status))
            goto cleanup;
        boot->vector = vector;
    }
    if (WcnPrepareBhie(firmware, views, count,
                       WdfCommonBufferGetAlignedVirtualAddress(boot->vector), count * 16) != WcnOk) {
        status = STATUS_INVALID_PARAMETER;
        goto cleanup;
    }
    KeMemoryBarrier();
    *owner = boot;
    boot = NULL;
cleanup:
    if (views)
        ExFreePoolWithTag(views, WCN_POOL_TAG);
    WcnReleaseBootDma(&boot);
    return status;
}

void WcnGetBootVector(const WcnBootDma *owner, uint64_t *address, size_t *bytes)
{
    *address = (uint64_t)WdfCommonBufferGetAlignedLogicalAddress(owner->vector).QuadPart;
    *bytes = owner->count * 16;
    if (owner->separate_elf) {
        *address += 16;
        *bytes -= 16;
    }
}

WcnBootResult WcnBootFromDma(const WcnBootDma *owner, WcnBoot *session,
    uint32_t first_id, uint32_t vector_id, uint64_t now_ms, uint32_t timeout_ms)
{
    WcnBootImage image = {0};
    size_t bytes = 0;
    if (owner) {
        image.first_size = owner->first_size;
        image.first_address = (uint64_t)WdfCommonBufferGetAlignedLogicalAddress(
            owner->segments[0]).QuadPart;
        WcnGetBootVector(owner, &image.vector_address, &bytes);
        if (bytes <= UINT32_MAX)
            image.vector_size = (uint32_t)bytes;
    }
    return WcnBootInit(session, image, first_id, vector_id, now_ms, timeout_ms);
}

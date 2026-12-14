#include <ntifs.h>
#include "firmware_windows.h"
#include <bcrypt.h>

static const UCHAR firmware_digest[32] = {
    0x27,0x63,0x4b,0x3c,0xd3,0xd6,0x76,0xcf,0x28,0x17,0x1b,0x2c,0x22,0xb1,0xec,0xcd,
    0xc3,0xd6,0xc8,0x6f,0x9d,0x4e,0x78,0xa2,0xaa,0xcf,0x77,0xeb,0xf2,0x5a,0xa1,0xe3
};

static NTSTATUS ReadVerifiedFirmware(PDRIVER_OBJECT driver, PUNICODE_STRING name,
                                     ULONG size, const UCHAR expected[32], UCHAR **image)
{
    HANDLE directory = NULL, file = NULL;
    OBJECT_ATTRIBUTES attributes;
    IO_STATUS_BLOCK io;
    FILE_STANDARD_INFORMATION info;
    UCHAR digest[32];
    UCHAR *bytes = NULL;
    NTSTATUS status;
    status = IoGetDriverDirectory(driver, DriverDirectoryImage, 0, &directory);
    if (!NT_SUCCESS(status)) return status;
    InitializeObjectAttributes(&attributes, name, OBJ_CASE_INSENSITIVE | OBJ_KERNEL_HANDLE,
                               directory, NULL);
    status = ZwOpenFile(&file, FILE_READ_DATA | FILE_READ_ATTRIBUTES | SYNCHRONIZE,
                        &attributes, &io, FILE_SHARE_READ,
                        FILE_NON_DIRECTORY_FILE | FILE_SYNCHRONOUS_IO_NONALERT);
    ZwClose(directory);
    if (!NT_SUCCESS(status)) return status;
    status = ZwQueryInformationFile(file, &io, &info, sizeof(info), FileStandardInformation);
    if (!NT_SUCCESS(status)) goto done;
    if (info.EndOfFile.QuadPart != size) {
        status = STATUS_INVALID_IMAGE_FORMAT;
        goto done;
    }
    bytes = ExAllocatePool2(POOL_FLAG_PAGED, size, 'FnCW');
    if (!bytes) {
        status = STATUS_INSUFFICIENT_RESOURCES;
        goto done;
    }
    status = ZwReadFile(file, NULL, NULL, NULL, &io, bytes, size, NULL, NULL);
    if (!NT_SUCCESS(status)) goto done;
    if (io.Information != size) {
        status = STATUS_END_OF_FILE;
        goto done;
    }
    status = BCryptHash(BCRYPT_SHA256_ALG_HANDLE, NULL, 0, bytes, size,
                        digest, sizeof(digest));
    if (!NT_SUCCESS(status)) goto done;
    if (RtlCompareMemory(expected, digest, sizeof(digest)) != sizeof(digest)) {
        status = STATUS_INVALID_IMAGE_HASH;
        goto done;
    }
    *image = bytes;
    bytes = NULL;
done:
    if (bytes) ExFreePoolWithTag(bytes, 'FnCW');
    ZwClose(file);
    return status;
}

NTSTATUS WcnReadWlfwAsset(PDRIVER_OBJECT driver, unsigned asset, UCHAR **bytes, ULONG *length)
{
    static const PCWSTR names[] = {WCN_NCM865_BDF, L"regdb.bin", L"phy_ucode20.elf"};
    static const ULONG sizes[] = {88728, 24278, 299660};
    static const UCHAR digests[][32] = {
        {0x44,0x84,0x60,0x45,0x98,0x8e,0x12,0xfb,0xac,0x49,0x1a,0x8d,0xe6,0xf1,0x7d,0xb3,0x0d,0x8f,0x9c,0xa4,0x64,0x61,0x9f,0x9d,0x8c,0x91,0x9b,0x52,0xd0,0xe7,0x09,0x78},
        {0x77,0xc9,0x9a,0x81,0x57,0xbe,0x7e,0xd4,0x15,0x7a,0x30,0x11,0x61,0xc3,0xce,0x07,0xf8,0xac,0x71,0xe4,0x64,0x13,0x46,0x96,0x17,0xc9,0x0b,0x59,0xa7,0x6a,0x8a,0x5a},
        {0xff,0x40,0xc5,0x75,0x56,0xc2,0xfa,0xc5,0x52,0xac,0x19,0x2c,0x6e,0x2a,0xd5,0x96,0x89,0xfd,0x8f,0x50,0xc9,0xf9,0xbc,0xc9,0x97,0xd1,0x36,0x23,0xc2,0xbc,0xee,0x86}
    };
    UNICODE_STRING name;
    if (asset >= WcnWlfwAssetCount) return STATUS_INVALID_PARAMETER;
    RtlInitUnicodeString(&name, names[asset]);
    *length = sizes[asset];
    return ReadVerifiedFirmware(driver, &name, *length, digests[asset], bytes);
}

void WcnFreeFirmwareFile(UCHAR *bytes)
{
    if (bytes) ExFreePoolWithTag(bytes, 'FnCW');
}

static void ReleaseBuffer(PDMA_ADAPTER dma, WcnCommonBuffer *buffer)
{
    if (!buffer->cpu) return;
    dma->DmaOperations->FreeCommonBuffer(dma, buffer->length, buffer->logical, buffer->cpu, TRUE);
    RtlZeroMemory(buffer, sizeof(*buffer));
}

void WcnReleaseFirmwareDma(PDMA_ADAPTER dma, WcnFirmwareDma *firmware)
{
    ReleaseBuffer(dma, &firmware->vector);
    for (unsigned i = 0; i < WcnBhieSegmentCount; ++i)
        ReleaseBuffer(dma, &firmware->segments[i]);
}

static NTSTATUS AllocateBuffer(PDMA_ADAPTER dma, WcnCommonBuffer *buffer, ULONG bytes,
                               ULONG alignment)
{
    uint64_t address;
    buffer->length = bytes;
    buffer->cpu = dma->DmaOperations->AllocateCommonBuffer(dma, bytes, &buffer->logical, TRUE);
    if (!buffer->cpu) return STATUS_INSUFFICIENT_RESOURCES;
    address = (uint64_t)buffer->logical.QuadPart;
    if ((address & (alignment - 1)) || address > UINT32_MAX - (bytes - 1))
        return STATUS_DEVICE_CONFIGURATION_ERROR;
    return STATUS_SUCCESS;
}

NTSTATUS WcnStageFirmwareDma(PDRIVER_OBJECT driver, PDMA_ADAPTER dma, WcnFirmwareDma *firmware)
{
    UCHAR *bytes = NULL;
    WcnMappedBuffer views[WcnBhieSegmentCount];
    WcnSpan image;
    ULONG remaining = WCN_FW_BYTES;
    UNICODE_STRING name = RTL_CONSTANT_STRING(L"wlanfw20.mbn");
    NTSTATUS status = ReadVerifiedFirmware(driver, &name, WCN_FW_BYTES, firmware_digest, &bytes);
    if (!NT_SUCCESS(status)) return status;
    /* This experiment sends the entire verified New/Wlan image. */
    if (RtlCompareMemory(bytes + WCN_BHI_PREFIX_SIZE, "\x7f" "ELF", 4) == 4) {
        status = STATUS_INVALID_IMAGE_FORMAT;
        goto done;
    }
    for (unsigned i = 0; i < WcnBhieSegmentCount; ++i) {
        WcnCommonBuffer *segment = &firmware->segments[i];
        ULONG length = remaining < WCN_BOOT_SEGMENT_SIZE ? remaining : WCN_BOOT_SEGMENT_SIZE;
        status = AllocateBuffer(dma, segment, length, PAGE_SIZE);
        if (!NT_SUCCESS(status)) goto done;
        views[i].cpu = segment->cpu;
        views[i].capacity = segment->length;
        views[i].device_address = (uint64_t)segment->logical.QuadPart;
        remaining -= length;
    }
    status = AllocateBuffer(dma, &firmware->vector, WcnBhieVectorBytes, 16);
    if (!NT_SUCCESS(status)) goto done;
    image.bytes = bytes;
    image.size = WCN_FW_BYTES;
    if (WcnPrepareBhie(image, views, WcnBhieSegmentCount, firmware->vector.cpu,
                       firmware->vector.length) != WcnOk)
        status = STATUS_INVALID_PARAMETER;
done:
    ExFreePoolWithTag(bytes, 'FnCW');
    if (!NT_SUCCESS(status)) WcnReleaseFirmwareDma(dma, firmware);
    return status;
}

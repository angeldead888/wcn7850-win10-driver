#ifndef WCN_FIRMWARE_WINDOWS_H
#define WCN_FIRMWARE_WINDOWS_H
#include <ntddk.h>
#include "bhie.h"

#define WCN_FW_BYTES 6103104u
#define WCN_NCM865_BDF L"bdwlan_wcn785x_2p0_ncm865.elf"
enum {
    WcnBhieSegmentCount = (WCN_FW_BYTES + WCN_BOOT_SEGMENT_SIZE - 1) / WCN_BOOT_SEGMENT_SIZE,
    WcnBhieVectorBytes = WcnBhieSegmentCount * 16
};
typedef struct {
    PVOID cpu;
    PHYSICAL_ADDRESS logical;
    ULONG length;
} WcnCommonBuffer;
typedef struct {
    WcnCommonBuffer segments[WcnBhieSegmentCount];
    WcnCommonBuffer vector;
} WcnFirmwareDma;

/* A failed preparation publishes no addresses. After a doorbell attempt,
   the caller must confirm device quiescence before calling Release. */
NTSTATUS WcnStageFirmwareDma(PDRIVER_OBJECT, PDMA_ADAPTER, WcnFirmwareDma *);
void WcnReleaseFirmwareDma(PDMA_ADAPTER, WcnFirmwareDma *);
enum { WcnWlfwBoardAsset, WcnWlfwRegAsset, WcnWlfwM3Asset, WcnWlfwAssetCount };
NTSTATUS WcnReadWlfwAsset(PDRIVER_OBJECT, unsigned asset, UCHAR **bytes, ULONG *length);
void WcnFreeFirmwareFile(UCHAR *bytes);
#endif

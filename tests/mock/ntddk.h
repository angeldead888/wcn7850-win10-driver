#ifndef MOCK_NTDDK_H
#define MOCK_NTDDK_H
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
typedef unsigned char UCHAR;
typedef uint32_t ULONG;
typedef int32_t LONG;                    /* M7-7: WcnMmioFrozen, WcnMmioBlocked */
typedef int KSPIN_LOCK, KIRQL;
#define KeInitializeSpinLock(p) (*(p)=0)
#define KeAcquireSpinLock(p,i) do { if (*(p)) abort(); *(p)=1; *(i)=0; } while (0)
#define KeReleaseSpinLock(p,i) do { if (!*(p) || (i)) abort(); *(p)=0; } while (0)
#define STATUS_DEVICE_DATA_ERROR (-4)
#define STATUS_SUCCESS 0
#define RtlZeroMemory(p,n) memset(p,0,n)
#define READ_REGISTER_ULONG(p) (*(p))
#ifdef WCN_GATE_TEST
void MockRegisterWrite(volatile ULONG *p, ULONG value);
#define WRITE_REGISTER_ULONG(p,v) MockRegisterWrite((p),(v))
#else
#define WRITE_REGISTER_ULONG(p,v) (*(p)=(v))
#endif
#include <stdint.h>
#define _IRQL_requires_(level)
#define ANYSIZE_ARRAY 1
#define POOL_FLAG_NON_PAGED 0
#define STATUS_INSUFFICIENT_RESOURCES (-1)
#define STATUS_INVALID_PARAMETER (-2)
#define STATUS_INVALID_DEVICE_STATE (-3)
#define NT_SUCCESS(status) ((status) >= 0)
#define KeMemoryBarrier() ((void)0)
typedef int NTSTATUS;
void *ExAllocatePool2(unsigned flags, size_t size, unsigned tag);
void ExFreePoolWithTag(void *memory, unsigned tag);
#define STATUS_NO_SUCH_DEVICE (-5)
#define STATUS_DEVICE_NOT_READY (-6)
#define STATUS_DEVICE_CONFIGURATION_ERROR (-7)
#define STATUS_NOT_SUPPORTED (-8)
#define RtlCopyMemory(dst,src,n) memcpy(dst,src,n)
#define CmResourceTypeMemory 3
#define CM_RESOURCE_MEMORY_READ_ONLY 1
#define CM_RESOURCE_MEMORY_WRITE_ONLY 2
#define PAGE_READWRITE 4
#define PAGE_NOCACHE 512
typedef struct { int64_t QuadPart; } PHYSICAL_ADDRESS;
typedef struct {
    unsigned short Type, Flags;
    union { struct { PHYSICAL_ADDRESS Start; ULONG Length; } Memory; } u;
} CM_PARTIAL_RESOURCE_DESCRIPTOR;
/* Fixed storage for the resource fixtures. No WDK ABI is implied. */
typedef struct {
    ULONG Count;
    CM_PARTIAL_RESOURCE_DESCRIPTOR PartialDescriptors[4];
} CM_PARTIAL_RESOURCE_LIST;
typedef struct {
    ULONG Count;
    struct { CM_PARTIAL_RESOURCE_LIST PartialResourceList; } List[1];
} CM_RESOURCE_LIST;
void *MmMapIoSpaceEx(PHYSICAL_ADDRESS address, size_t length, ULONG protect);
void MmUnmapIoSpace(void *address, size_t length);
#endif

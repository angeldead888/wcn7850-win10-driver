#ifndef MOCK_WDF_H
#define MOCK_WDF_H
#include "ntddk.h"
#define WDF_NO_OBJECT_ATTRIBUTES NULL
typedef void *WDFCOMMONBUFFER;
typedef void *WDFDMAENABLER;
typedef struct { int64_t QuadPart; } MOCK_ADDRESS;
int WdfCommonBufferCreate(void *enabler, size_t length, void *attributes, void **buffer);
void WdfObjectDelete(void *buffer);
void *WdfCommonBufferGetAlignedVirtualAddress(void *buffer);
MOCK_ADDRESS WdfCommonBufferGetAlignedLogicalAddress(void *buffer);
#endif

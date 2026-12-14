#include <assert.h>
#include "../src/bar_windows.h"

static ULONG registers[1024];
static int maps, releases, fail_map;
static const int64_t translated_start = 0x20abc00000LL;

void *MmMapIoSpaceEx(PHYSICAL_ADDRESS address, size_t length, ULONG protect)
{
    assert(address.QuadPart == translated_start && length == sizeof(registers));
    assert(protect == (PAGE_READWRITE | PAGE_NOCACHE));
    ++maps;
    return fail_map ? NULL : registers;
}
void MmUnmapIoSpace(void *address, size_t length)
{
    assert(address == registers && length == sizeof(registers));
    ++releases;
}

int main(void)
{
    UCHAR pci[64] = {0xcb,0x17,0x07,0x11,2};
    WcnSpan header = {pci, sizeof(pci)};
    WcnMappedBar bar = {0};
    CM_RESOURCE_LIST raw = {0}, translated = {0};
    CM_PARTIAL_RESOURCE_DESCRIPTOR *r = raw.List[0].PartialResourceList.PartialDescriptors;
    CM_PARTIAL_RESOURCE_DESCRIPTOR *t = translated.List[0].PartialResourceList.PartialDescriptors;
    pci[8] = 1;
    pci[44] = 0x5b; pci[45] = 0x10; pci[46] = 0xf7; pci[47] = 0xe0;
    pci[16] = 4; pci[19] = 0xa0; pci[20] = 1; /* 64-bit BAR0 */
    raw.Count = translated.Count = 1;
    raw.List[0].PartialResourceList.Count = translated.List[0].PartialResourceList.Count = 3;
    r[0].Type = 2;  /* interrupt */
    r[1].Type = CmResourceTypeMemory;
    r[1].u.Memory.Start.QuadPart = 0xa0000000; /* same low dword */
    r[1].u.Memory.Length = sizeof(registers);
    r[2] = r[1]; r[2].u.Memory.Start.QuadPart = 0x1a0000000LL;
    memcpy(t, r, 3 * sizeof(*r));
    t[2].u.Memory.Start.QuadPart = translated_start;
    registers[0x28 / 4] = 0x100;
    registers[0x2c / 4] = 0x200;
    assert(WcnMapBootBar(&bar, header, &raw, &translated) == STATUS_SUCCESS);
    assert(bar.registers.bar == (void *)registers && bar.length == sizeof(registers));
    assert(WcnMapBootBar(&bar, header, &raw, &translated) == STATUS_INVALID_DEVICE_STATE);
    WcnUnmapBootBar(&bar);
    WcnUnmapBootBar(&bar);
    assert(maps == 1 && releases == 1 && !bar.registers.io.context && !bar.length);

    pci[16] = 0; /* legitimate 32-bit BAR0, unrelated high register */
    r[1].u.Memory.Start.QuadPart = 0x80000000;
    r[2].u.Memory.Start.QuadPart = 0xa0000000;
    assert(WcnMapBootBar(&bar, header, &raw, &translated) == STATUS_SUCCESS);
    WcnUnmapBootBar(&bar);
    r[1].u.Memory.Start = r[2].u.Memory.Start;
    assert(WcnMapBootBar(&bar, header, &raw, &translated) == STATUS_DEVICE_CONFIGURATION_ERROR);
    r[1].u.Memory.Start.QuadPart = 0x80000000;
    --t[2].u.Memory.Length;
    assert(WcnMapBootBar(&bar, header, &raw, &translated) == STATUS_DEVICE_CONFIGURATION_ERROR);
    ++t[2].u.Memory.Length;
    t[2].Type = 2;
    assert(WcnMapBootBar(&bar, header, &raw, &translated) == STATUS_DEVICE_CONFIGURATION_ERROR);
    t[2].Type = CmResourceTypeMemory;
    translated.List[0].PartialResourceList.Count = 2;
    assert(WcnMapBootBar(&bar, header, &raw, &translated) == STATUS_DEVICE_CONFIGURATION_ERROR);
    translated.List[0].PartialResourceList.Count = 3;
    pci[4] = 0;
    assert(WcnMapBootBar(&bar, header, &raw, &translated) == STATUS_DEVICE_NOT_READY);
    pci[4] = 2;
    pci[8] = 2;
    assert(WcnMapBootBar(&bar, header, &raw, &translated) == STATUS_NO_SUCH_DEVICE);
    pci[8] = 1;
    assert(maps == 2 && releases == 2);
    fail_map = 1;
    assert(WcnMapBootBar(&bar, header, &raw, &translated) == STATUS_INSUFFICIENT_RESOURCES);
    fail_map = 0;
    registers[0x28 / 4] = 0xffffffff;
    assert(WcnMapBootBar(&bar, header, &raw, &translated) == STATUS_DEVICE_DATA_ERROR);
    WcnUnmapBootBar(&bar);
    assert(maps == 4 && releases == 3 && !bar.registers.bar && !bar.length);
    return 0;
}

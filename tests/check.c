#include "../src/bss.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void pci_test(void)
{
    uint8_t config[64] = {0xcb, 0x17, 7, 0x11};
    WcnPciId id;
    WcnSpan header = {config, sizeof(config)};
    config[14] = 0x80;
    config[44] = 0x5b;
    config[45] = 0x10;
    config[8] = 1;
    config[46] = 0xf7;
    config[47] = 0xe0;
    assert(WcnIdentifyPci(header, &id) == WcnOk);
    assert(id.subvendor == 0x105b && id.subdevice == 0xe0f7 && id.pci_revision == 1);
    config[2]++;
    assert(WcnIdentifyPci(header, &id) == WcnWrongDevice && id.vendor == 0);
    header.size--;
    assert(WcnIdentifyPci(header, &id) == WcnInvalid);
}

static void board_test(void)
{
    uint8_t data[84] = "QCA-ATH12K-BOARD";
    const uint8_t record[] = {0,0,0,0,24,0,0,0, 0,0,0,0,3,0,0,0,'a','b','c',0,
                              1,0,0,0,2,0,0,0,42,99,0,0};
    WcnSpan name = {(const uint8_t *)"abc", 3};
    WcnSpan board, fw = {data, 52};
    size_t i;
    memcpy(data + 20, record, sizeof(record));
    assert(WcnSelectBoard(fw, name, &board) == WcnOk && board.size == 2);
    assert(board.bytes[0] == 42 && board.bytes[1] == 99);
    for (i = 0; i < 52; i++) {
        fw.size = i;
        assert(WcnSelectBoard(fw, name, &board) != WcnOk && !board.bytes);
    }
    fw.size = 52;
    name.size = 2;
    assert(WcnSelectBoard(fw, name, &board) == WcnMissing);
    name.size = 3;
    memcpy(data + 52, record, sizeof(record));
    fw.size = sizeof(data);
    assert(WcnSelectBoard(fw, name, &board) == WcnAmbiguous && !board.bytes);
    memset(data + 24, 255, 4);
    assert(WcnSelectBoard(fw, name, &board) == WcnInvalid);
}

static void bss_test(void)
{
    uint8_t packet[45] = {0x80};
    WcnSpan frame = {packet, 41};
    WcnBss bss;
    packet[24] = 0x34;
    packet[31] = 0x12;
    packet[32] = 100;
    packet[37] = 3;
    memcpy(packet + 38, "lab", 3);
    assert(WcnDecodeBss(frame, &bss) == WcnOk && bss.beacon_interval == 100);
    assert(bss.timestamp == UINT64_C(0x1200000000000034));
    assert(bss.ssid.size == 3 && !memcmp(bss.ssid.bytes, "lab", 3));
    frame.size = 40;
    assert(WcnDecodeBss(frame, &bss) == WcnInvalid && !bss.ssid.bytes);
    packet[0] = 0x50;
    packet[37] = 0;
    frame.size = 38;
    assert(WcnDecodeBss(frame, &bss) == WcnOk && bss.ssid.size == 0);
    frame.size = 40;
    packet[38] = packet[39] = 0;
    assert(WcnDecodeBss(frame, &bss) == WcnInvalid);
    frame.size = 36;
    assert(WcnDecodeBss(frame, &bss) == WcnMissing);
}

int main(void)
{
    pci_test();
    board_test();
    bss_test();
    puts("PASS: PCI identity, board API 2, beacon/probe response");
    return 0;
}

#include "../src/mhi_host.h"
#include "../src/qrtr_m1.h"
#include <assert.h>
#include <string.h>

static void CheckTransport(void)
{
    uint8_t bytes[WCN_HOST_BYTES] = {0};
    WcnMappedBuffer mapping;
    WcnHost host;
    WcnEvent event = {0};
    uint64_t command, first;
    unsigned slot, length;
    mapping.cpu = bytes;
    mapping.capacity = sizeof(bytes);
    mapping.device_address = 0x10000;
    assert(WcnDmaRange32(0xffffffffu, 1));
    assert(!WcnDmaRange32(0xffffffffu, 2));
    assert(!WcnDmaRange32(UINT64_C(0x100000000), 1));
    assert(WcnHostInit(&host, mapping, 1, 2) == WcnOk);
    assert(WcnHostPrime(&host) == WcnOk);
    assert(WcnIpcrStartCommand(&host, WcnIpcrTx, 0x20001, &command) == WcnInvalid);
    assert(WcnIpcrStartCommand(&host, WcnIpcrTx, 0x20000, &first) == WcnOk);
    assert(WcnIpcrStartCommand(&host, WcnIpcrTx, 0x20000, &command) == WcnInvalid);
    event.pointer = first;
    event.control = 0x210000;
    event.data = 0x01000000;
    assert(WcnIpcrCommandDone(&event, first) == WcnOk);
    event.data = 0x10000000;
    assert(WcnIpcrCommandDone(&event, first) == WcnInvalid);
    assert(WcnIpcrStartCommand(&host, WcnIpcrRx, 0x20400, &command) == WcnOk);
    assert(command == first + WcnMhiTreBytes);
    assert(WcnIpcrCommandDone(&event, command) == WcnInvalid);
    event.pointer = 0x20400;
    event.control = 0x15220000;
    event.data = 0x02000034;
    assert(WcnIpcrTransferDone(&event, WcnIpcrRx, 0x20400, 0, 63, 4096, &slot, &length) == WcnOk);
    assert(slot == 0 && length == 52);
    assert(WcnIpcrTransferDone(&event, WcnIpcrRx, 0x20400, 1, 63, 4096, &slot, &length) == WcnInvalid);
    assert(WcnIpcrTransferDone(&event, WcnIpcrTx, 0x20400, 0, 1, 256, &slot, &length) == WcnInvalid);
    event.data = 0x02001001;
    assert(WcnIpcrTransferDone(&event, WcnIpcrRx, 0x20400, 0, 63, 4096, &slot, &length) == WcnInvalid);
    assert(WcnIpcrWriteTre(bytes, UINT32_MAX, 52) == WcnInvalid);
    assert(WcnIpcrWriteTre(bytes, 0x30000, 52) == WcnOk && bytes[8] == 52 && bytes[14] == 2);
}

static void CheckQrtr(void)
{
    uint8_t bytes[WcnM1FrameBytes];
    static const uint8_t advertisement[] = {
        3, 4, 0, 0, 20, 0, 0, 0, 7, 0, 0xfe, 0xff, 1, 0, 0xfe, 0xff,
        4, 0, 0, 0, 69, 0, 0, 0, 1, 1, 0, 0, 7, 0, 0, 0, 3, 0, 0, 0
    };
    uint8_t response[] = {
        3, 1, 1, 0, 14, 0, 0, 0, 7, 0, 3, 0, 1, 0, 0, 0x40,
        2, 1, 0, 0x57, 0, 7, 0, 2, 4, 0, 1, 0, 94, 0, 0, 0
    };
    WcnQrtrPacket packet;
    WcnWlfwEndpoint server;
    uint16_t result, error;
    assert(WcnEncodeHello(bytes, 7) == 52);
    assert(WcnDecodeQrtr(bytes, 52, &packet) && packet.type == WcnQrtrHello && packet.dst_node == 7);
    assert(!WcnEncodeSilentHello(bytes, 1999, 0, 0));
    assert(!WcnEncodeSilentHello(bytes, 2000, 1, 0));
    assert(!WcnEncodeSilentHello(bytes, 4000, 0, 1));
    assert(WcnEncodeSilentHello(bytes, 2000, 0, 0) == 52);
    assert(WcnDecodeQrtr(bytes, 52, &packet) && packet.node == 1 && packet.dst_node == 7 &&
           packet.port == WCN_QRTR_CONTROL && packet.dst_port == WCN_QRTR_CONTROL &&
           packet.size == 20 && packet.payload[0] == WcnQrtrHello);
    assert(!WcnDecodeQrtr(advertisement, sizeof(advertisement) - 1, &packet));
    assert(WcnDecodeQrtr(advertisement, sizeof(advertisement), &packet));
    assert(WcnDecodeWlfw(&packet, &server) && server.node == 7 && server.port == 3 && server.instance == 257);
    assert(WcnEncodePhyRequest(bytes, server, 1) == 40);
    assert(WcnDecodeQrtr(bytes, 40, &packet) && packet.size == 7 && packet.dst_port == 3);
    assert(packet.payload[3] == WcnPhyCapability);
    assert(WcnDecodeQrtr(response, sizeof(response), &packet) && packet.confirm);
    assert(WcnEncodeResume(bytes, &packet) == 52);
    assert(WcnDecodePhyResponse(&packet, server, 2, &result, &error) == 0);
    assert(WcnDecodePhyResponse(&packet, server, 1, &result, &error) == 1 && result == 1 && error == 94);
    response[24] = 5; /* Result TLV overflows the declared payload. */
    assert(WcnDecodePhyResponse(&packet, server, 1, &result, &error) == -1);
    response[3] = 200;
    assert(!WcnDecodeQrtr(response, sizeof(response), &packet));
}

int main(void)
{
    CheckTransport();
    CheckQrtr();
    return 0;
}

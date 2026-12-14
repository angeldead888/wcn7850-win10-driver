#include "../src/wlfw_m2.h"
#include <assert.h>
#include <string.h>

int main(void)
{
    static uint8_t body[WlfwMaxBody], frame[8192], bdf[WlfwBdfChunk + 1];
    static uint8_t mem_request[] = {1, 10, 0, 1, 0, 0x20, 0, 0, 1, 0, 0, 0, 0};
    static const uint8_t cap[] = {
        2, 4, 0, 0, 0, 0, 0,
        0x11, 4, 0, 24, 0, 0, 0,
        0x13, 4, 0, 0x34, 0x12, 0, 0,
        0x14, 3, 0, 'O', 'E', 'M'
    };
    static const uint8_t cap_default[] = {
        0x01, 1, 0, 0x11,
        2, 4, 0, 0, 0, 0, 0,
        0x91, 2, 0, 0x11, 0x02,
        0x91, 0, 0
    };
    static const uint8_t malformed_board[] = {0x11, 1, 0, 0xff};
    static const uint8_t register_body[] = {
        0x10, 1, 0, 1, 0x15, 4, 0, 0x4c, 0x45, 0x4e, 0x4b,
        0x16, 1, 0, 1, 0x17, 1, 0, 1, 0x18, 1, 0, 1, 0x1b, 1, 0, 1
    };
    static const uint8_t host_body[] = {
        0x10, 4, 0, 1, 0, 0, 0,
        0x13, 1, 0, 6, 0x14, 1, 0, 1, 0x16, 1, 0, 1, 0x17, 1, 0, 1,
        0x1a, 1, 0, 0, 0x1c, 1, 0, 0, 0x27, 8, 0, 0x18, 0, 0, 0, 0, 0, 0, 0
    };
    WcnWlfwMemory memory[WlfwMaxSegments];
    WcnWlfwMessage message = {4, 0, WlfwRequestMemory, mem_request, sizeof(mem_request)};
    WcnWlfwEndpoint endpoint = {7, 1, 257};
    WcnQrtrPacket packet;
    uint16_t status, error;
    uint32_t sent, board, version;
    char build[129];
    unsigned count = 0;
    size_t bytes;

    assert(WcnWlfwMemoryRequest(&message, memory, &count) && count == 1);
    assert(memory[0].size == 8192 && memory[0].type == 1);
    memory[0].address = 0x12340000;
    assert(WcnWlfwMemoryBody(body, memory, count) == 21);
    assert(body[0] == 1 && body[1] == 18 && body[3] == 1 && body[6] == 0x34 &&
           body[7] == 0x12 && body[16] == 1 && body[20] == 0);
    --message.length;
    assert(!WcnWlfwMemoryRequest(&message, memory, &count));
    ++message.length;
    mem_request[3] = 53;
    assert(!WcnWlfwMemoryRequest(&message, memory, &count));
    mem_request[3] = 1;
    mem_request[7] = 5; /* 80 MiB */
    assert(!WcnWlfwMemoryRequest(&message, memory, &count));

    message.type = 2;
    message.txn = 5;
    message.id = WlfwTargetCap;
    message.body = cap;
    message.length = sizeof(cap);
    assert(WcnWlfwResult(&message, &status, &error) && status == 0 && error == 0);
    assert(WcnWlfwBoardId(&message, &board) == 1 && board == 24);
    WcnWlfwFirmwareId(&message, &version, build);
    assert(version == 0x1234 && !strcmp(build, "OEM"));
    --message.length;
    assert(!WcnWlfwResult(&message, &status, &error));

    message.body = cap_default;
    message.length = sizeof(cap_default);
    assert(WcnWlfwResult(&message, &status, &error) && status == 0 && error == 0);
    assert(WcnWlfwBoardId(&message, &board) == 0 && board == 0xff);
    WcnWlfwFirmwareId(&message, &version, build);
    assert(version == 0 && build[0] == 0);
    --message.length;
    assert(WcnWlfwBoardId(&message, &board) == -1);
    message.body = malformed_board;
    message.length = sizeof(malformed_board);
    assert(WcnWlfwBoardId(&message, &board) == -1);

    bytes = WcnWlfwBdfBody(body, bdf, sizeof(bdf), 0, board, WlfwBoardFile, &sent);
    assert(sent == WlfwBdfChunk && bytes <= sizeof(body));
    assert(body[4] == 0x10 && body[7] == 0xff);
    assert(body[bytes - 5] == 0 && body[bytes - 1] == WlfwBoardFile);
    bytes = WcnWlfwBdfBody(body, bdf + sent, 1, 1, board, WlfwBoardFile, &sent);
    assert(sent == 1 && body[bytes - 5] == 1 && body[bytes - 1] == WlfwBoardFile);
    assert(WcnWlfwM3Body(body, 0x10000, 299660) == 18 && body[5] == 1 && body[11] == 2);
    assert(WcnWlfwRegisterBody(body) == sizeof(register_body));
    assert(!memcmp(body, register_body, sizeof(register_body)));
    bytes = WcnWlfwHostBody(body);
    assert(bytes == sizeof(host_body) && !memcmp(body, host_body, bytes));
    assert(!WcnEncodeQmiRequest(frame, 32, endpoint, 3, WlfwHostCap, body, bytes));
    assert(WcnEncodeQmiRequest(frame, sizeof(frame), endpoint, 3, WlfwHostCap, body, bytes));
    assert(WcnDecodeQrtr(frame, (39 + bytes + 3) & ~(size_t)3, &packet));
    assert(packet.payload[1] == 3 && packet.payload[3] == WlfwHostCap && packet.size == bytes + 7);
    assert(WcnWlfwDecode(&packet, endpoint, &message) == 0);
    packet.node = 7;
    packet.port = 1;
    packet.dst_node = 1;
    packet.dst_port = WcnQrtrClientPort;
    assert(WcnWlfwDecode(&packet, endpoint, &message) == 1 && message.txn == 3);
    --packet.size;
    assert(WcnWlfwDecode(&packet, endpoint, &message) == -1);

    for (unsigned id = WlfwBdf; id <= WlfwM3; id += WlfwM3 - WlfwBdf) {
        assert(WcnEncodeQmiRequest(frame, sizeof(frame), endpoint, 5, (uint16_t)id,
                                   cap_default, sizeof(cap_default)));
        frame[32] = 2;
        packet.payload = frame + 32;
        packet.size = 7 + sizeof(cap_default);
        assert(WcnWlfwDecode(&packet, endpoint, &message) == 1 && message.id == id);
        assert(WcnWlfwResult(&message, &status, &error) && status == 0 && error == 0);
        message.body = cap_default + 11;
        message.length = sizeof(cap_default) - 11;
        assert(!WcnWlfwResult(&message, &status, &error));
    }

    for (unsigned id = WlfwFwReady; id <= WlfwFwInitDone; id += WlfwFwInitDone - WlfwFwReady) {
        assert(WcnEncodeQmiRequest(frame, sizeof(frame), endpoint, 0, (uint16_t)id, NULL, 0));
        frame[32] = 4;
        packet.size = 7;
        assert(WcnWlfwDecode(&packet, endpoint, &message) == 1 &&
               message.id == id && message.type == 4 && message.length == 0);
    }
    frame[37] = 3;
    frame[39] = 0x91;
    frame[40] = 0;
    frame[41] = 0;
    packet.size += 3;
    assert(WcnWlfwDecode(&packet, endpoint, &message) == 1);
    frame[40] = 1;
    assert(WcnWlfwDecode(&packet, endpoint, &message) == -1);
    return 0;
}

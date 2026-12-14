#include "../src/wlfw_m2.h"
#include <assert.h>
#include <stdlib.h>
#include <string.h>

static uint32_t Le32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static void CheckQmi(const WcnCeLayout *layout)
{
    static const uint8_t ini[] = {0x10, 1, 0, 1};
    static const uint8_t mode[] = {1, 4, 0, 0, 0, 0, 0, 0x10, 1, 0, 0};
    static const uint32_t shadow[] = {0x1b80400, 0x1b83400, 0x1b8340c, 0x1b85400,
                                      0x1b8540c, 0x1b86400, 0x1b88400};
    uint8_t body[WlfwMaxBody];
    size_t bytes;
    const uint8_t *p = body;

    assert(WcnWlfwWlanBody(body, WlfwWlanIni, layout) == sizeof(ini));
    assert(!memcmp(body, ini, sizeof(ini)));
    assert(WcnWlfwWlanBody(body, WlfwWlanMode, layout) == sizeof(mode));
    assert(!memcmp(body, mode, sizeof(mode)));
    {   /* M7-6: WLAN_MODE OFF (ATH12K_FIRMWARE_MODE_OFF 4), hw_debug 0 */
        static const uint8_t off[] = {1, 4, 0, 4, 0, 0, 0, 0x10, 1, 0, 0};
        assert(WcnWlfwModeBody(body, WlfwModeOff) == sizeof(off) && !memcmp(body, off, sizeof(off)));
    }
    bytes = WcnWlfwWlanBody(body, WlfwWlanCfg, layout);
    assert(p[0] == 0x10 && p[1] == 3 && !memcmp(p + 3, "WIN", 3));
    p += 6;
    assert(p[0] == 0x11 && p[1] == 181 && p[2] == 0 && p[3] == 9);
    assert(Le32(p + 4 + 20) == 1 && Le32(p + 8 + 20) == 1);
    assert(Le32(p + 16 + 20) == 2048 && Le32(p + 20 + 4 * 20) == 8);
    p += 184;
    assert(p[0] == 0x12 && p[1] == 169 && p[2] == 0 && p[3] == 14);
    assert(Le32(p + 4 + 13 * 12) == 0x300 && Le32(p + 12 + 13 * 12) == 1);
    p += 172;
    assert(p[0] == 0x17 && p[1] == 29 && p[2] == 0 && p[3] == WcnCeRingCount);
    for (unsigned i = 0; i < WcnCeRingCount; ++i) assert(Le32(p + 4 + i * 4) == shadow[i]);
    assert(bytes == (size_t)(p - body) + 32);
}

static void CheckHtc(void)
{
    uint8_t packet[20] = {0, 0, 8, 0, 0, 0, 0, 0, 1, 0, 16, 0, 0, 2, 9, 0};
    WcnHtcReady ready;
    assert(WcnDecodeHtcReady(packet, 16, &ready) == WcnOk);
    assert(ready.credits == 16 && ready.credit_size == 512 && ready.endpoints == 9);
    assert(WcnDecodeHtcReady(packet, 15, &ready) == WcnInvalid);
    packet[8] = 3;
    assert(WcnDecodeHtcReady(packet, 16, &ready) == WcnMissing);
    packet[8] = 1;
    packet[10] = 0;
    assert(WcnDecodeHtcReady(packet, 16, &ready) == WcnInvalid);
    packet[10] = 16;
    packet[1] = 2; packet[2] = 12; packet[4] = 4;
    assert(WcnDecodeHtcReady(packet, sizeof(packet), &ready) == WcnOk);
    packet[4] = 5;
    assert(WcnDecodeHtcReady(packet, sizeof(packet), &ready) == WcnInvalid);
    packet[0] = 1;
    assert(WcnDecodeHtcReady(packet, sizeof(packet), &ready) == WcnInvalid);
}

int main(void)
{
    WcnCeLayout layout;
    WcnMappedBuffer buf;
    uint32_t offset, selector;
    size_t end = 0;
    WcnCeMakeLayout(&layout);
    buf.cpu = malloc(layout.bytes);
    assert(buf.cpu);
    buf.capacity = layout.bytes;
    buf.device_address = UINT64_C(0x100000000) - layout.bytes;
    assert(WcnCePrepare(&layout, buf));
    buf.device_address += WcnCeAlignment;
    assert(!WcnCePrepare(&layout, buf));
    buf.device_address = 0x100040;
    --buf.capacity;
    assert(!WcnCePrepare(&layout, buf));
    ++buf.capacity;
    ++buf.device_address;
    assert(!WcnCePrepare(&layout, buf));
    --buf.device_address;
    assert(WcnCePrepare(&layout, buf));

    for (unsigned i = 0; i < WcnCeRingCount; ++i) {
        WcnCeRing *r = &layout.rings[i];
        assert(r->descriptors >= end && !(r->descriptors % WcnCeAlignment));
        assert(r->writeback >= r->descriptors + r->slots * r->words * 4);
        assert(r->payload >= r->writeback + 4 && !(r->payload % WcnCeAlignment));
        end = r->payload + ((size_t)r->slots * r->buffer_bytes);
        if (r->kind == WcnCeRx) {
            assert(Le32(buf.cpu + r->descriptors) == buf.device_address + r->payload);
            assert(Le32(buf.cpu + r->descriptors + (r->slots - 1) * 8) ==
                   buf.device_address + end - WcnCeRxBytes);
        }
        if (r->kind == WcnCeStatus) {
            WcnCeRing *rx = r - 1;
            unsigned bytes;
            const uint8_t *packet;
            assert(WcnCePollRx(rx, r, buf.cpu, 0, &bytes, &packet) == WcnMissing);
            assert(WcnCePollRx(rx, r, buf.cpu, 1, &bytes, &packet) == WcnInvalid);
            assert(WcnCePollRx(rx, r, buf.cpu, r->slots * r->words, &bytes, &packet) == WcnInvalid);
            assert(WcnCePollRx(rx, r, buf.cpu, (r->slots - 1) * r->words,
                              &bytes, &packet) == WcnInvalid);
            for (unsigned j = 0; j < r->slots * 2; ++j) {
                unsigned slot = j % r->slots;
                unsigned producer = (slot + 1) % r->slots * r->words;
                uint8_t *entry = buf.cpu + r->descriptors + slot * r->words * 4;
                entry[2] = 16;
                assert(WcnCePollRx(rx, r, buf.cpu, producer, &bytes, &packet) == WcnOk);
                assert(bytes == 16 && packet == buf.cpu + rx->payload + slot * WcnCeRxBytes);
                WcnCeRecycle(rx, r);
                assert(r->consumer == producer / r->words);
                assert(rx->posted == (slot + 1 + r->slots - 2) % r->slots);
                assert(WcnCePollRx(rx, r, buf.cpu, producer, &bytes, &packet) == WcnMissing);
            }
            buf.cpu[r->descriptors + 3] = 9;
            assert(WcnCePollRx(rx, r, buf.cpu, r->words, &bytes, &packet) == WcnInvalid);
        }
    }
    assert(end == layout.bytes);
    free(buf.cpu);

    assert(WcnCeMapRegister(0xfdc, 0x100000, &offset, &selector) && offset == 0xfdc && !selector);
    assert(WcnCeMapRegister(WcnCeWakeThreshold, 0x100000, &offset, &selector) &&
           offset == 0xfe0 && !selector);
    assert(WcnCeMapRegister(0x7fffc, 0x80000, &offset, &selector) && offset == 0x7fffc && !selector);
    assert(WcnCeMapRegister(0x80000, 0x100000, &offset, &selector) &&
           offset == 0x80000 && selector == 0x40000001);
    assert(WcnCeMapRegister(0x1b83400, 0x100000, &offset, &selector) &&
           offset == 0x83400 && selector == 0x40000037);
    assert(!WcnCeMapRegister(0x1b83400, 0x83400, &offset, &selector));
    assert(!WcnCeMapRegister(0x2000000, 0x100000, &offset, &selector));
    assert(!WcnCeMapRegister(3, 0x100000, &offset, &selector));
    assert(WcnCeMsi(0, 1) == UINT32_MAX && WcnCeMsi(1, 2) == 3);
    assert(WcnCeMsi(5, 2) == 5 && WcnCeMsi(5, 4) == UINT32_MAX);
    CheckQmi(&layout);
    CheckHtc();
    return 0;
}

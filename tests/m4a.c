/* M4a model test: byte references of HTT H2T messages, derived from build/ref-layout-0.7.0.27.md
   (field masks and struct offsets identical in qwz and ath12k) and the review decisions
   (qwz ring sizes, MSI 0, PRE_FETCH 0, no RESPONSE_REQUIRED). */
#include "../src/htt_m4a.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void Expect(const uint8_t *body, size_t bytes, const uint32_t *words, size_t count, const char *name)
{
    assert(bytes == count * 4);
    for (size_t i = 0; i < count; ++i) {
        uint32_t got = body[4 * i] | (uint32_t)body[4 * i + 1] << 8 |
                       (uint32_t)body[4 * i + 2] << 16 | (uint32_t)body[4 * i + 3] << 24;
        if (got != words[i]) {
            printf("FAIL %s word %u: 0x%08X != 0x%08X\n", name, (unsigned)i, got, words[i]);
            assert(0);
        }
    }
}

int main(void)
{
    uint8_t body[128];
    /* info0, base lo, base hi, info1, head lo, head hi, tail lo, tail hi, msi lo, msi hi, msi data,
       intr_info, info2 */
    static const uint32_t refill[13] = {
        0x0205000B, 0x10000000, 0, 0x00022000, 0x10008000, 0, 0x10008004, 0, 0, 0, 0, 0x003E0000, 0x00000400};
    static const uint32_t mac0[13] = {
        0x0100010B, 0x20000000, 0, 0x02021000, 0x20004000, 0, 0x20004004, 0, 0, 0, 0, 0x003E0000, 0x00000200};
    static const uint32_t mac1[13] = {
        0x0100020B, 0x30000000, 0, 0x02021000, 0x30004000, 0, 0x30004004, 0, 0, 0, 0, 0x003E0000, 0x00000200};
    static const uint32_t err[13] = {
        0x0007010B, 0x40000000, 0, 0x00082000, 0x40008000, 0, 0x40008004, 0, 0, 0, 0, 0x00200008, 0};
    /* info0, info1, flags0..3, rx_filter_tlv, packet|header, mpdu end|start, msdu end|start, attn,
       info2, reserved[2], mpdu mask, msdu mask, info3 */
    static const uint32_t sel0[17] = {
        0x0400010C, 0x00000800, 0, 0, 0x01000000, 0x01240000, 0x0000000D, 0x01100190, 0x00900000, 0, 0,
        0, 0, 0, 0, 0, 0};
    static const uint32_t sel1[17] = {
        0x0400020C, 0x00000800, 0, 0, 0x01000000, 0x01240000, 0x0000000D, 0x01100190, 0x00900000, 0, 0,
        0, 0, 0, 0, 0, 0};
    const uint32_t bases[4] = {0x10000000, 0x20000000, 0x30000000, 0x40000000};
    const uint32_t *expect[4] = {refill, mac0, mac1, err};

    for (unsigned i = 0; i < WcnM4aRingCount; ++i) {
        const WcnM4aRingSpec *r = &WcnM4aRings[i];
        uint32_t bytes = (uint32_t)r->entries * r->entry_words * 4;
        size_t n = WcnHttSringSetupBody(body, r, bases[i], bases[i] + bytes, bases[i] + bytes + 4);
        Expect(body, n, expect[i], 13, r->name);
    }
    assert(WcnM4aRings[0].entries == 4096 && WcnM4aRings[1].entries == 2048 &&
           WcnM4aRings[2].entries == 2048 && WcnM4aRings[3].entries == 1024);
    assert(WcnM4aRings[0].hal_id == 0xa0 && WcnM4aRings[1].hal_id == 0xa1 &&
           WcnM4aRings[2].hal_id == 0xa8 && WcnM4aRings[3].hal_id == 0xb9);
    Expect(body, WcnHttRxSelectionBody(body, 0), sel0, 17, "rx_selection mac0");
    Expect(body, WcnHttRxSelectionBody(body, 1), sel1, 17, "rx_selection mac1");
    /* RESPONSE_REQUIRED (bit 19) and PRE_FETCH (bits 16..18) are never set. */
    for (unsigned i = 0; i < WcnM4aRingCount; ++i) {
        WcnHttSringSetupBody(body, &WcnM4aRings[i], 0x1000, 0x2000, 0x2004);
        assert(!(body[50] & 0x0f));
    }
    /* 0.7.0.30 refill entries (build/m4a-buffers-ref-0.7.0.30.md): info0 = address,
       info1 = RBM 6 << 8 | cookie << 12, cookie = (256 + n/512) << 9 | n%512. */
    {
        static const uint32_t e0[2] = {0x10000000, 0x20000600};
        static const uint32_t e513[2] = {0x10100800, 0x20201600};
        static const uint32_t e4094[2] = {0x107FF000, 0x20FFE600};
        Expect(body, WcnRefillEntry(body, 0x10000000, 0), e0, 2, "refill entry 0");
        Expect(body, WcnRefillEntry(body, 0x10100800, 513), e513, 2, "refill entry 513");
        Expect(body, WcnRefillEntry(body, 0x107FF000, 4094), e4094, 2, "refill entry 4094");
        assert(WcnRefillEntry(body, 0x10000000, WcnRefillBuffers) == 0);
        assert(WcnRefillEntry(body, 0x100000000ull, 0) == 0);
        assert(WcnRefillEntry(body, 0x10000040, 0) == 0);
        assert(WcnRefillCookie(4094) <= 0xFFFFF);
        assert(WcnRefillHead(WcnRefillBuffers) == 8190);
        assert(WcnRefillBuffers == WcnM4aRings[0].entries - 1);
        assert(WcnRefillBuffers * WcnRefillBufferBytes == 8386560);
    }
    puts("PASS: M4a HTT SRING_SETUP x4, RX_RING_SELECTION_CFG x2, refill entries byte references");
    return 0;
}

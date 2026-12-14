#include "../src/wmi_m3b.h"
#include "../src/wlfw_m2.h"
#include "frames/m3b_0_7_0_25_htc_ready.h"
#include "frames/m3b_0_7_0_25_connect_htt.h"
#include "frames/m3b_0_7_0_25_connect_wmi.h"
#include "frames/m3b_0_7_0_25_service_available.h"
#include <assert.h>
#include <stdlib.h>
#include <string.h>

static void Put(uint8_t *p, uint32_t v)
{
    for (unsigned i = 0; i < 4; ++i) p[i] = (uint8_t)(v >> (i * 8));
}

static uint32_t Get(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static uint8_t *Tlv(uint8_t *p, uint32_t tag, unsigned len)
{
    Put(p, (tag << 16) | len);
    memset(p + 4, 0, len);
    return p + 4;
}

static void CheckCredits(void)
{
    WcnHtc htc;
    WcnHtcReady ready = {2, 2176, 5};
    WcnHtcPacket packet;
    uint8_t tx[12], resp[20] = {0, 0, 12, 0, 0, 0, 0, 0, 3, 0, 0, 3, 0, 1, 0, 8};
    uint8_t report[20] = {1, 2, 12, 0, 12, 0, 0, 0, 1, 8, 0, 0, 2, 1, 0, 0, 2, 1, 0, 0};

    WcnHtcStart(&htc, ready);
    assert(WcnHtcConnectBody(tx, WcnHtcHtt, ready.credits) == 8);
    assert(Get(tx) == 0x03000002 && Get(tx + 4) == 8);
    assert(WcnHtcHeaderWrite(&htc, 0, 8, tx) == WcnOk && tx[1] == 0);
    assert(WcnHtcReceive(&htc, 2, resp, sizeof(resp), &packet) == WcnOk);
    assert(WcnHtcConnect(&htc, WcnHtcWmi, &packet) == WcnInvalid);
    assert(WcnHtcConnect(&htc, WcnHtcHtt, &packet) == WcnOk && htc.htt == 1);
    resp[11] = 1;
    resp[13] = 2;
    assert(WcnHtcConnectBody(tx, WcnHtcWmi, ready.credits) == 8);
    assert(Get(tx) == 0x01000002 && Get(tx + 4) == 0x200);
    assert(WcnHtcReceive(&htc, 2, resp, sizeof(resp), &packet) == WcnOk);
    assert(WcnHtcConnect(&htc, WcnHtcWmi, &packet) == WcnOk && htc.wmi == 2);
    assert(WcnHtcHeaderWrite(&htc, 2, 400, tx) == WcnOk && tx[1] == 1 && tx[5] == 0);
    assert(WcnHtcHeaderWrite(&htc, 2, 20, tx) == WcnOk && tx[5] == 1);
    assert(WcnHtcHeaderWrite(&htc, 2, 20, tx) == WcnMissing && htc.endpoints[2].sequence == 2);
    assert(WcnHtcHeaderWrite(&htc, 1, 4, tx) == WcnOk && tx[1] == 0);
    assert(WcnHtcReceive(&htc, 2, report, sizeof(report), &packet) == WcnInvalid);
    report[16] = 9;
    assert(WcnHtcReceive(&htc, 1, report, sizeof(report), &packet) == WcnInvalid);
    assert(!htc.endpoints[2].credits);
    report[16] = 2;
    report[9] = 9;
    assert(WcnHtcReceive(&htc, 1, report, sizeof(report), &packet) == WcnInvalid);
    assert(!htc.endpoints[2].credits);
    report[9] = 8;
    assert(WcnHtcReceive(&htc, 1, report, sizeof(report), &packet) == WcnOk);
    assert(!packet.bytes && packet.credits[2] == 2 && htc.endpoints[2].credits == 2);
    assert(WcnHtcReceive(&htc, 1, report, sizeof(report), &packet) == WcnInvalid);
    assert(WcnHtcHeaderWrite(&htc, 2, 20, tx) == WcnOk && tx[5] == 2);
}

static void CheckTx(void)
{
    WcnCeLayout layout;
    WcnCeRing *r;
    uint8_t *arena;
    size_t off;
    WcnCeMakeLayout(&layout);
    arena = calloc(1, layout.bytes);
    assert(arena);
    r = &layout.rings[0];
    assert(r->kind == WcnCeTx && r->buffer_bytes == 2048);
    assert(WcnCeTxSlot(r, 1, &off) == WcnInvalid);
    assert(WcnCeTxSlot(r, r->words, &off) == WcnInvalid);
    for (unsigned i = 0; i < r->slots - 1; ++i) {
        uint32_t dma = 0x100000;
        assert(WcnCeTxSlot(r, 0, &off) == WcnOk);
        assert(off == r->payload + (size_t)i * r->buffer_bytes);
        assert(WcnCeTxDescriptor(r, arena, dma + off, 20) == WcnOk);
        assert(Get(arena + r->descriptors + i * 16) == dma + off);
        assert(Get(arena + r->descriptors + i * 16 + 4) == (20u << 16));
    }
    assert(WcnCeTxSlot(r, 0, &off) == WcnMissing);
    assert(WcnCeTxSlot(r, r->words, &off) == WcnOk);
    assert(WcnCeTxDescriptor(r, arena, UINT64_C(0xfffffffc), 20) == WcnInvalid);
    assert(WcnCeTxDescriptor(r, arena, 0x100000 + off, 20) == WcnOk && !r->posted);
    assert(WcnCeTxSlot(r, 0, &off) == WcnOk && r->consumer == 0);
    assert(off == r->payload);
    free(arena);
}

/* 0.7.0.64 (H1): a slot has been read once the read index of the card is past it and not past posted; the CE copy of
   a key is wiped then (0.7.0.63 wiped it on the answer of the firmware) */
static void CheckTxConsumed(void)
{
    WcnCeLayout layout;
    WcnCeRing *r;
    WcnCeMakeLayout(&layout);
    r = &layout.rings[0];
    r->posted = 3;                                                   /* slots 0..2 sent */
    assert(!WcnCeTxConsumed(r, 0, 1) && !WcnCeTxConsumed(r, r->words, 1));
    assert(WcnCeTxConsumed(r, 2 * r->words, 1) && WcnCeTxConsumed(r, 3 * r->words, 1));
    assert(!WcnCeTxConsumed(r, 4 * r->words, 1));                    /* past posted: impossible */
    assert(!WcnCeTxConsumed(r, 2 * r->words + 1, 1) && !WcnCeTxConsumed(r, r->slots * r->words, 1));
    assert(!WcnCeTxConsumed(r, 2 * r->words, r->slots));
    r->posted = 1;                                                   /* over the end: slots-1 and 0 sent */
    assert(!WcnCeTxConsumed(r, (r->slots - 1) * r->words, r->slots - 1) && WcnCeTxConsumed(r, 0, r->slots - 1));
    assert(!WcnCeTxConsumed(r, 0, 0) && WcnCeTxConsumed(r, r->words, 0));
    r->kind = WcnCeRx;
    assert(!WcnCeTxConsumed(r, r->words, 0));
}

static void CheckWmi(void)
{
    uint8_t event[512], init[1024], *p, *mem;
    unsigned len;
    uint32_t id;
    WcnWmi wmi = {0}, bad = {0};
    uint8_t major, minor;

    Put(event, WcnWmiAvailable);
    p = Tlv(event + 4, WcnWmiTagServiceAvailable, 20);
    Put(p, 128);
    Put(p + 12, UINT32_C(1) << 28); /* Service 220: EXT2 */
    assert(WcnWmiEvent(&wmi, event, 28, &id) == WcnOk && id == WcnWmiAvailable);
    assert(WcnWmiHasService(&wmi, WcnWmiServiceExt2Bit));

    Put(event, WcnWmiServiceReady);
    p = Tlv(event + 4, WcnWmiTagServiceReady, 132);
    Put(p + 36, 2);
    Put(p + 72, 2);
    p = Tlv(p + 132, WcnWmiTagArrayU32, 128);
    Put(p + 4, 4); /* Base service 6 */
    p = Tlv(p + 128, WcnWmiTagArrayStruct, 40);
    mem = Tlv(p, WcnWmiTagHostMemReq, 16);
    Put(mem, 7);
    Put(mem + 4, 13);
    Put(mem + 8, 2);
    mem = Tlv(p + 20, WcnWmiTagHostMemReq, 16);
    Put(mem, 9);
    Put(mem + 4, 1024);
    Put(mem + 12, 2);
    len = (unsigned)(mem + 16 - event);
    assert(WcnWmiEvent(&bad, event, len - 4, &id) == WcnInvalid);
    assert(WcnWmiEvent(&wmi, event, len, &id) == WcnOk);
    assert(wmi.count == 2 && wmi.rx_chains == 2 && WcnWmiHasService(&wmi, 6));
    assert(!WcnWmiCanInit(&wmi));

    Put(event, WcnWmiServiceExt);
    p = Tlv(event + 4, WcnWmiTagServiceExt, 76);
    p = Tlv(p + 76, WcnWmiTagSocHwMode, 8);
    Put(p, 1);
    p = Tlv(p + 8, WcnWmiTagArrayStruct, 16);
    p = Tlv(p, WcnWmiTagHwMode, 12);
    Put(p, 1);
    Put(p + 4, 3);
    Put(p + 8, 1);
    assert(WcnWmiEvent(&wmi, event, (size_t)(p + 12 - event), &id) == WcnOk);
    assert(wmi.phy_mask == 3 && !WcnWmiCanInit(&wmi));
    Put(event, WcnWmiServiceExt2);
    p = Tlv(event + 4, WcnWmiTagServiceExt2, 32);
    Put(p + 28, 2);
    assert(WcnWmiEvent(&wmi, event, 40, &id) == WcnOk && !WcnWmiCanInit(&wmi));
    assert(!WcnWmiInitBody(&wmi, init, sizeof(init)));
    wmi.count = 0;
    assert(WcnWmiCanInit(&wmi));
    len = (unsigned)WcnWmiInitBody(&wmi, init, sizeof(init));
    assert(len == 332 && Get(init) == WcnWmiCmdInit && Get(init + 4) == ((uint32_t)WcnWmiTagInit << 16 | 28) && Get(init + 32) == 0);
    assert(Get(init + 36) == ((uint32_t)WcnWmiTagResource << 16 | 0x120) && Get(init + 40) == 4 && Get(init + 44) == 16);
    assert(Get(init + 40 + 67 * 4) == 0x220);
    assert(Get(init + 328) == (uint32_t)WcnWmiTagArrayStruct << 16);
    assert(!WcnWmiInitBody(&wmi, init, len - 1));

    Put(event, WcnWmiReady);
    p = Tlv(event + 4, WcnWmiTagReady, 44);
    assert(WcnWmiEvent(&wmi, event, 52, &id) == WcnInvalid);
    p[24] = 3;
    assert(WcnWmiEvent(&wmi, event, 52, &id) == WcnInvalid);
    p[24] = 2;
    Put(p + 32, 9);
    assert(WcnWmiEvent(&wmi, event, 52, &id) == WcnInvalid && wmi.status == 9);
    Put(p + 32, 0);
    assert(WcnWmiEvent(&wmi, event, 52, &id) == WcnOk && wmi.mac[0] == 2);

    assert(WcnWmiDbsBody(init) == 20 && Get(init) == WcnWmiCmdSetHwMode && Get(init + 12) == 1);
    Put(event, WcnWmiHwModeResponse);
    p = Tlv(event + 4, WcnWmiTagHwModeResponse, 16);
    Put(p + 8, 1);
    assert(WcnWmiEvent(&wmi, event, 24, &id) == WcnOk);
    Put(p + 4, 2);
    assert(WcnWmiEvent(&wmi, event, 24, &id) == WcnInvalid);
    Put(event, 0x00030700);
    assert(WcnHttVersion(event, 3, &major, &minor) == WcnInvalid);
    assert(WcnHttVersion(event, 4, &major, &minor) == WcnOk && major == 3 && minor == 7);
    event[2] = 4;
    assert(WcnHttVersion(event, 4, &major, &minor) == WcnInvalid);
}

/* Regression: real RX frames of the 0.7.0.25 run (ETW 14:48:32), dumped by tools/dump-etw-frame.ps1. */
static void CheckRealServiceAvailable(void)
{
    WcnHtc htc;
    WcnHtcReady ready;
    WcnHtcPacket packet;
    WcnWmi wmi = {0};
    uint32_t id = 0, before[12];
    uint8_t copy[sizeof(m3b_0_7_0_25_service_available)];

    assert(WcnDecodeHtcReady(m3b_0_7_0_25_htc_ready, sizeof(m3b_0_7_0_25_htc_ready), &ready) == WcnOk);
    assert(ready.credits == 2 && ready.credit_size == 2176 && ready.endpoints == 5);
    WcnHtcStart(&htc, ready);
    assert(WcnHtcReceive(&htc, 2, m3b_0_7_0_25_connect_htt, sizeof(m3b_0_7_0_25_connect_htt), &packet) == WcnOk);
    assert(WcnHtcConnect(&htc, WcnHtcHtt, &packet) == WcnOk && htc.htt == 1);
    assert(WcnHtcReceive(&htc, 2, m3b_0_7_0_25_connect_wmi, sizeof(m3b_0_7_0_25_connect_wmi), &packet) == WcnOk);
    assert(WcnHtcConnect(&htc, WcnHtcWmi, &packet) == WcnOk && htc.wmi == 2);

    assert(WcnHtcReceive(&htc, 2, m3b_0_7_0_25_service_available, sizeof(m3b_0_7_0_25_service_available),
                         &packet) == WcnOk);
    assert(packet.endpoint == 2 && packet.bytes == 64);
    assert(WcnWmiEvent(&wmi, packet.body, packet.bytes, &id) == WcnOk && id == WcnWmiAvailable);
    assert(wmi.services[4] == 0xDF75F488u && wmi.services[7] == 0x6EFDF615u);   /* services 128..255 */
    assert(wmi.services[8] == 0xE3F8EA2Eu && wmi.services[11] == 0x18C85034u);  /* ext2 256..383, first 4 words */
    assert(WcnWmiHasService(&wmi, WcnWmiServiceExt2Bit));

    /* ARRAY_UINT32 shorter than 4 words is rejected and leaves the bitmap unchanged. */
    memcpy(copy, m3b_0_7_0_25_service_available, sizeof(copy));
    copy[36] = 12;
    memcpy(before, wmi.services, sizeof(before));
    assert(WcnWmiEvent(&wmi, copy + 8, 64, &id) == WcnInvalid && id == WcnWmiAvailable);
    assert(!memcmp(before, wmi.services, sizeof(before)));
}

static void CheckCmem(void)
{
    uint8_t tlv[67] = {0x1c, 64, 0};
    WcnWlfwMessage m = {2, 1, WlfwTargetCap, tlv, sizeof(tlv)};
    uint32_t base, length;
    Put(tlv + 3, 0x113000);
    Put(tlv + 11, 0x5000);
    assert(WcnWlfwCmem(&m, &base, &length) == 1 && base == 0x113000 && length == 0x5000);
    tlv[7] = 1;
    assert(WcnWlfwCmem(&m, &base, &length) == -1);
}

int main(void)
{
    CheckCredits();
    CheckTx();
    CheckTxConsumed();
    CheckWmi();
    CheckRealServiceAvailable();
    CheckCmem();
    return 0;
}

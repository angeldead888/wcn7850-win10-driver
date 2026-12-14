/* REO command / status ring model test (build/notes/reo-cmd.md). The expected words are worked by hand from
   qwzreg.h and qwz.c (lines in the comments), not from src/reo_regs.h: they check the generated constants as well.
   Queue addresses: the REO block of 0.7.0.48 (M5a2Stop ReoDma 0x999F2000) and qwz qdesc sizes (wmi_m5a2.c). */
#include <stdio.h>
#include <string.h>
#include "../src/reo_cmd.h"
#include "../src/wmi_m5a2.h"

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++failures; } } while (0)

static uint32_t R32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static void W32(uint8_t *p, uint32_t v) { for (unsigned i = 0; i < 4; ++i) p[i] = (uint8_t)(v >> (8 * i)); }

static void Words(const uint8_t *b, const uint32_t *w, unsigned n, int line)
{
    for (unsigned i = 0; i < n; ++i)
        if (R32(b + 4 * i) != w[i]) { printf("FAIL line %d word %u: %08X != %08X\n", line, i, R32(b + 4 * i), w[i]); ++failures; }
}

#define Block 0x999F2000u
static uint8_t Ring[WcnReoCmdEntries * WcnReoCmdBytes];

/* as M3bPrepareDp: command number slot + 1 in word 2 of every entry */
static void Fresh(void)
{
    memset(Ring, 0xEE, sizeof(Ring));
    for (unsigned slot = 0; slot < WcnReoCmdEntries; ++slot) W32(Ring + slot * WcnReoCmdBytes + 8, slot + 1);
}

/* DpRings ids 20 and 21: DpReo + 0x28c / 0x3020, DpReo + 0xa84 / 0x30a8; 12 and 28 words */
typedef char SizesMatch[(WcnReoCmdWords == 12 && WcnReoStatusWords == 28 && WcnReoQueues == 17 &&
                         WCN_HAL_REO_CMD_RING_BASE == 0x28c && WCN_HAL_REO_CMD_HP == 0x3020 &&
                         WCN_HAL_REO_STATUS_RING_BASE == 0xa84 && WCN_HAL_REO_STATUS_HP == 0x30a8 &&
                         WCN_HAL_SRNG_RING_ID_REO_CMD == 20 && WCN_HAL_SRNG_RING_ID_REO_STATUS == 21) ? 1 : -1];

/* the first command of the run: statistics of the TID 0 queue, nothing changes in REO */
static void TestQueueStats(void)
{
    /* tag 0x119 << 1 (qwzreg.h:8044, 8162), length 40 << 10; cmd number 1 | STATUS_REQUIRED (8725-8726) */
    static const uint32_t stats[12] = {0x0000A232, 0, 0x00010001, Block, 0, 0, 0, 0, 0, 0, 0, 0};
    static const uint32_t clear[12] = {0x0000A232, 0, 0x00010002, Block + 512, 0x100, 0, 0, 0, 0, 0, 0, 0};
    Fresh();
    CHECK(WcnReoCmdQueueStats(Ring, Block + WcnM5a2QdescOffset(0), 0) == 1);
    Words(Ring, stats, 12, __LINE__);
    CHECK(WcnReoCmdQueueStats(Ring + WcnReoCmdBytes, Block + WcnM5a2QdescOffset(1), 1) == 2);
    Words(Ring + WcnReoCmdBytes, clear, 12, __LINE__);
    CHECK(Ring[2 * WcnReoCmdBytes] == 0xEE);                          /* the next entry is not touched */
    /* not usable: nothing is written */
    CHECK(!WcnReoCmdQueueStats(Ring + 2 * WcnReoCmdBytes, Block + 64, 0) && Ring[2 * WcnReoCmdBytes] == 0xEE);
    CHECK(!WcnReoCmdQueueStats(Ring + 2 * WcnReoCmdBytes, 0x100000000ull, 0) && Ring[2 * WcnReoCmdBytes] == 0xEE);
    CHECK(!WcnReoCmdQueueStats(Ring + 2 * WcnReoCmdBytes, 0, 0) && !WcnReoCmdQueueStats(NULL, Block, 0));
    W32(Ring + 2 * WcnReoCmdBytes + 8, 0x10000);                      /* command number 0 */
    CHECK(!WcnReoCmdQueueStats(Ring + 2 * WcnReoCmdBytes, Block, 0));
}

/* the second step: PN check on all 17 queues after INSTALL_KEY of the PTK (qwz.c:23299-23361, peers-review 1) */
static void TestPn(void)
{
    /* tag 0x153 << 1 (qwzreg.h:8157), length 36 << 10; info0 PN 30, PN_VALID 29, SVLD 25, PN_SIZE 23, PN_CHECK 19
       (10068-10079); info1 PN_CHECK 27 (10091); info2 window 2 - 1, PN_SIZE 48 = 1 << 10 (9924, 10097-10098) */
    static const uint32_t on[12] = {0x000092A6, 0, 0x00010011, Block + 16 * 512, 0x62880000, 0x08000000, 0x401,
                                    0, 0, 0, 0, 0};
    static const uint32_t off[12] = {0x000092A6, 0, 0x00010012, Block, 0x62880000, 0, 0x1, 0, 0, 0, 0, 0};
    WcnReoPending p;
    unsigned kind, queue;
    Fresh();
    WcnReoPendingReset(&p);
    for (unsigned tid = 0; tid < WcnReoQueues; ++tid) {
        uint8_t *e = Ring + tid * WcnReoCmdBytes;
        unsigned num = WcnReoCmdUpdatePn(e, Block + WcnM5a2QdescOffset(tid), 1);
        CHECK(num == tid + 1 && R32(e + 12) == Block + tid * 512 && WcnReoPendingAdd(&p, num, WcnReoUpdatePn, tid));
    }
    Words(Ring + 16 * WcnReoCmdBytes, on, 12, __LINE__);
    CHECK(p.count == 17 && WcnReoPendingTake(&p, 17, &kind, &queue) && kind == WcnReoUpdatePn && queue == 16);
    CHECK(!WcnReoPendingTake(&p, 17, &kind, &queue) && p.count == 16);
    CHECK(WcnReoCmdUpdatePn(Ring + 17 * WcnReoCmdBytes, Block, 0) == 18);
    Words(Ring + 17 * WcnReoCmdBytes, off, 12, __LINE__);
}

/* later: ADDBA accepted (qwz.c:23038-23066): BA_WINDOW_SIZE 18 and SSN 26 in info0, SSN 24:13 in info2 */
static void TestBa(void)
{
    static const uint32_t ba[12] = {0x000092A6, 0, 0x00010001, Block, 0x04040000, 0, 0x0024603F, 0, 0, 0, 0, 0};
    Fresh();
    CHECK(WcnReoCmdUpdateBa(Ring, Block, 64, 1, 0x123) == 1);
    Words(Ring, ba, 12, __LINE__);
    CHECK(WcnReoCmdUpdateBa(Ring + WcnReoCmdBytes, Block, 1, 0, 0) == 2 &&
          R32(Ring + WcnReoCmdBytes + 16) == 0x40000 && R32(Ring + WcnReoCmdBytes + 24) == 1);
    CHECK(!WcnReoCmdUpdateBa(Ring + 2 * WcnReoCmdBytes, Block, 65, 0, 0) && Ring[2 * WcnReoCmdBytes] == 0xEE);
    CHECK(!WcnReoCmdUpdateBa(Ring + 2 * WcnReoCmdBytes, Block, 0, 0, 0));
    CHECK(!WcnReoCmdUpdateBa(Ring + 2 * WcnReoCmdBytes, Block, 8, 1, 0x1000));
}

static void TestRings(void)
{
    const uint32_t cmd = WcnReoCmdEntries * WcnReoCmdWords, st = WcnReoStatusEntries * WcnReoStatusWords;
    uint32_t tp = 0;
    CHECK(WcnReoSrcFree(0, 0, cmd, 12) == 255 && WcnReoSrcFree(12 * 255, 0, cmd, 12) == 0);
    CHECK(WcnReoSrcFree(0, 12, cmd, 12) == 0 && WcnReoSrcFree(24, 12, cmd, 12) == 254);
    CHECK(WcnReoSrcFree(5, 0, cmd, 12) == 0 && WcnReoSrcFree(cmd, 0, cmd, 12) == 0);
    CHECK(WcnReoDstNext(&tp, 0, st, 28) == -1 && WcnReoDstNext(&tp, 28, st, 28) == 0 && tp == 28);
    CHECK(WcnReoDstNext(&tp, 28, st, 28) == -1);
    tp = st - 28;
    CHECK(WcnReoDstNext(&tp, 0, st, 28) == (int)(st - 28) && tp == 0);
    tp = 3;
    CHECK(WcnReoDstNext(&tp, 28, st, 28) == -1 && tp == 3);
}

static void TestStatus(void)
{
    uint8_t e[WcnReoStatusBytes];
    WcnReoStatus s;
    memset(e, 0, sizeof(e));
    /* GET_QUEUE_STATS_STATUS: tag 0x11D (qwzreg.h:8049), length 104; header 10130-10132; fields 10165-10182 */
    W32(e, 0x11D << 1 | 104 << 10);
    W32(e + 8, 1 | 5 << 16);
    W32(e + 12, 0x1234);
    W32(e + 16, 0x7B | 3 << 12);
    W32(e + 20, 0x32);
    W32(e + 36, 0xAAAA0001); W32(e + 40, 0xAAAA0002);
    for (unsigned i = 0; i < 9; ++i) W32(e + 44 + 4 * i, 0x100 + i);
    W32(e + 80, 2 | 5 << 7);
    W32(e + 84, 1 << 4 | 2 << 10 | 7 << 16);
    W32(e + 88, 100 | 1u << 24);
    W32(e + 92, 50); W32(e + 96, 60); W32(e + 100, 7000);
    W32(e + 104, 3 | 1 << 12 | 0xAB << 16);
    W32(e + 108, 2u << 28);
    CHECK(WcnReoStatusParse(e, sizeof(e), &s) == WcnReoStatusOk && s.tag == 0x11D && s.length == 104);
    CHECK(s.cmd_num == 1 && s.exec_time == 5 && s.exec_status == 0 && s.timestamp == 0x1234);
    CHECK(s.ssn == 0x7B && s.cur_idx == 3 && s.pn[0] == 0x32 && !s.pn[1]);
    CHECK(s.enqueue_ts == 0xAAAA0001 && s.dequeue_ts == 0xAAAA0002 && s.bitmap[0] == 0x100 && s.bitmap[8] == 0x108);
    CHECK(s.mpdu_count == 2 && s.msdu_count == 5 && s.timeout_count == 1 && s.fdtb_count == 2 && s.duplicate_count == 7);
    CHECK(s.fio_count == 100 && s.bar_count == 1 && s.num_mpdu == 50 && s.num_msdu == 60 && s.total_bytes == 7000);
    CHECK(s.late_rx_mpdu == 3 && s.window_jump_2k == 1 && s.info4 == (3 | 1 << 12 | 0xAB << 16) && s.looping == 2);
    CHECK(WcnReoStatusParse(e, sizeof(e) - 1, &s) == WcnReoStatusShort);
    W32(e, 0x11D << 1 | 100 << 10);
    CHECK(WcnReoStatusParse(e, sizeof(e), &s) == WcnReoStatusBadLength);
    /* UPDATE_RX_REO_QUEUE_STATUS (qwzreg.h:7891): the header only; status FAILED */
    memset(e, 0, sizeof(e));
    W32(e, 0xAC << 1 | 8 << 10);
    W32(e + 8, 17 | 2u << 26);
    CHECK(WcnReoStatusParse(e, 16, &s) == WcnReoStatusBadLength);
    W32(e, 0xAC << 1 | (WcnReoStatusBytes - WCN_SIZEOF_hal_tlv_64_hdr) << 10);
    CHECK(WcnReoStatusParse(e, 16, &s) == WcnReoStatusShort);
#ifndef H1_BASELINE
    CHECK(WcnReoChunk(6, 8, 2) == 1 && WcnReoChunk(7, 8, 2) == 1 && WcnReoChunk(0, 8, 2) == 2);
    CHECK(WcnReoAvailable(0, 28, 32, 4) == 1 && WcnReoAvailable(4, 28, 32, 4) == 2);
    CHECK(WcnReoAvailable(0, 29, 32, 4) < 0 && WcnReoAvailable(32, 0, 32, 4) < 0);
#endif
    CHECK(WcnReoStatusParse(e, sizeof(e), &s) == WcnReoStatusOk && s.cmd_num == 17 && s.exec_status == 2);
    CHECK(!strcmp(WcnReoExecName(s.exec_status), "Failed") && !strcmp(WcnReoExecName(9), "?"));
    /* anything else: raw bytes, stop */
    W32(e, 0x11C << 1 | 8 << 10);
    CHECK(WcnReoStatusParse(e, 16, &s) == WcnReoStatusUnknown && s.tag == 0x11C && s.cmd_num == 17);
    CHECK(WcnReoStatusParse(e, 15, &s) == WcnReoStatusShort);
}

static void TestPending(void)
{
    WcnReoPending p;
    unsigned kind, queue;
    WcnReoPendingReset(&p);
    for (unsigned i = 1; i <= WcnReoPendingMax; ++i) CHECK(WcnReoPendingAdd(&p, i, WcnReoGetQueueStats, 0));
    CHECK(!WcnReoPendingAdd(&p, 100, WcnReoGetQueueStats, 0));        /* full */
    CHECK(WcnReoPendingTake(&p, 5, &kind, &queue) && !WcnReoPendingAdd(&p, 6, WcnReoUpdatePn, 1));  /* waiting */
    CHECK(WcnReoPendingAdd(&p, 5, WcnReoUpdateBa, 16) && WcnReoPendingTake(&p, 5, &kind, &queue) &&
          kind == WcnReoUpdateBa && queue == 16);
    CHECK(!WcnReoPendingAdd(&p, 0, 1, 0) && !WcnReoPendingAdd(&p, 0x10000, 1, 0) && !WcnReoPendingAdd(&p, 40, 1, 17));
    CHECK(!WcnReoPendingTake(&p, 999, &kind, &queue));
}

/* M7-1: what the probes read. Tags by hand from qwzreg.h:7891, 8049-8052, 8080, 8083. */
static void TestObserve(void)
{
    const uint32_t words = WcnReoStatusEntries * 28;
    CHECK(WcnReoDstWritten(0, words, 28) == 0);
    CHECK(WcnReoDstWritten(28 * 3, words, 28) == 3);
    CHECK(WcnReoDstWritten(27, words, 28) == -1 && WcnReoDstWritten(words, words, 28) == -1);
    CHECK(WcnReoDstWritten(0, words, 0) == -1 && WcnReoDstWritten(0, 100, 28) == -1);
    CHECK(!strcmp(WcnReoStatusTagName(0x11D), "GetQueueStats") && !strcmp(WcnReoStatusTagName(0x11E), "FlushQueue"));
    CHECK(!strcmp(WcnReoStatusTagName(0x11F), "FlushCache") && !strcmp(WcnReoStatusTagName(0x120), "UnblockCache"));
    CHECK(!strcmp(WcnReoStatusTagName(0x132), "FlushTimeoutList"));
    CHECK(!strcmp(WcnReoStatusTagName(0x133), "DescThresholdReached"));
    CHECK(!strcmp(WcnReoStatusTagName(0xAC), "UpdateRxQueue") && !strcmp(WcnReoStatusTagName(0x11C), "?"));
    /* a status of no pending command: the pending list (empty in M7-1) does not take it */
    {
        WcnReoPending p;
        unsigned kind, queue;
        WcnReoPendingReset(&p);
        CHECK(p.count == 0 && !WcnReoPendingTake(&p, 1, &kind, &queue));
    }
}

/* M7-2: the reference status, written down byte by byte as the card should write entry 0 of REO_STATUS for our one
   command (layout by hand, qwzreg.h:10130-10182): GET_QUEUE_STATS_STATUS 0x11D, length 104, number 1, success,
   exec time 3; SSN 0x15A, cur_idx 0, PN 0, enqueue/dequeue 0x0123ABCD/0x0123ABD0, bitmap word 0 = 1, counts in the
   window 0, num_mpdu = num_msdu = 312, total bytes 30576, info4 0, looping 1. And the driver's sequence around it
   (M7ReoQueueStats): entry 0 -> number 1, pending, hp 12; status hp 28 -> one entry, ours, tp 28. */
static const uint8_t Reference[WcnReoStatusBytes] = {
    0x3A, 0xA2, 0x01, 0x00,  0x00, 0x00, 0x00, 0x00,  0x01, 0x00, 0x03, 0x00,  0x34, 0x12, 0x5A, 0x5A,
    0x5A, 0x01, 0x00, 0x00,  0x00, 0x00, 0x00, 0x00,  0x00, 0x00, 0x00, 0x00,  0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00,  0xCD, 0xAB, 0x23, 0x01,  0xD0, 0xAB, 0x23, 0x01,  0x01, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00,  0x00, 0x00, 0x00, 0x00,  0x00, 0x00, 0x00, 0x00,  0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00,  0x00, 0x00, 0x00, 0x00,  0x00, 0x00, 0x00, 0x00,  0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00,  0x00, 0x00, 0x00, 0x00,  0x00, 0x00, 0x00, 0x00,  0x38, 0x01, 0x00, 0x00,
    0x38, 0x01, 0x00, 0x00,  0x70, 0x77, 0x00, 0x00,  0x00, 0x00, 0x00, 0x00,  0x00, 0x00, 0x00, 0x10
};

static void TestReference(void)
{
    const uint32_t cmd_words = WcnReoCmdEntries * WcnReoCmdWords, st_words = WcnReoStatusEntries * WcnReoStatusWords;
    uint64_t qdesc = Block + WcnM5a2QdescOffset(0);
    WcnReoPending p;
    WcnReoStatus s;
    unsigned kind = 99, queue = 99, num;
    uint32_t tp = 0;
    /* command: entry 0 of a fresh ring, TID 0, no CLEAR */
    CHECK((qdesc & 127) == 0 && !(qdesc >> 32));
    Fresh();
    num = WcnReoCmdQueueStats(Ring, qdesc, 0);
    CHECK(num == 1 && R32(Ring + 12) == (uint32_t)qdesc && R32(Ring + 16) == 0);
    WcnReoPendingReset(&p);
    CHECK(WcnReoPendingAdd(&p, num, WcnReoGetQueueStats, 0) && p.count == 1);
    CHECK(WcnReoSrcFree(WcnReoCmdWords, 0, cmd_words, WcnReoCmdWords) == 254);           /* hp 12, not taken yet */
    CHECK(WcnReoSrcFree(WcnReoCmdWords, WcnReoCmdWords, cmd_words, WcnReoCmdWords) == 255); /* REO took it: tp 12 */
    /* status: hp slot 28 = one entry */
    CHECK(WcnReoDstWritten(WcnReoStatusWords, st_words, WcnReoStatusWords) == 1);
    CHECK(WcnReoDstNext(&tp, WcnReoStatusWords, st_words, WcnReoStatusWords) == 0 && tp == WcnReoStatusWords);
    CHECK(WcnReoDstNext(&tp, WcnReoStatusWords, st_words, WcnReoStatusWords) == -1);     /* nothing more */
    CHECK(WcnReoStatusParse(Reference, sizeof(Reference), &s) == WcnReoStatusOk);
    CHECK(s.tag == 0x11D && s.length == 104 && s.cmd_num == 1 && s.exec_status == 0 && s.exec_time == 3);
    CHECK(s.timestamp == 0x5A5A1234 && s.info0 == 0x00030001 && !strcmp(WcnReoExecName(s.exec_status), "Success"));
    CHECK(!strcmp(WcnReoStatusTagName(s.tag), "GetQueueStats"));
    CHECK(s.ssn == 0x15A && s.cur_idx == 0 && !s.pn[0] && !s.pn[1] && !s.pn[2] && !s.pn[3]);
    CHECK(s.enqueue_ts == 0x0123ABCD && s.dequeue_ts == 0x0123ABD0 && s.bitmap[0] == 1 && !s.bitmap[1] && !s.bitmap[8]);
    CHECK(!s.mpdu_count && !s.msdu_count && !s.timeout_count && !s.fdtb_count && !s.duplicate_count);
    CHECK(!s.fio_count && !s.bar_count && s.num_mpdu == 312 && s.num_msdu == 312 && s.total_bytes == 30576);
    CHECK(!s.info4 && !s.late_rx_mpdu && !s.window_jump_2k && s.looping == 1);
    CHECK(WcnReoPendingTake(&p, s.cmd_num, &kind, &queue) && kind == WcnReoGetQueueStats && queue == 0 && !p.count);
    CHECK(!WcnReoPendingTake(&p, s.cmd_num, &kind, &queue));                             /* no second answer */
    /* the stop cases of M7-2: FAILED, another number, another tag */
    {
        uint8_t e[WcnReoStatusBytes];
        memcpy(e, Reference, sizeof(e));
        e[11] = 0x08;                                    /* exec_status 2 (bits 27:26) */
        CHECK(WcnReoStatusParse(e, sizeof(e), &s) == WcnReoStatusOk && s.exec_status == 2 && s.num_mpdu == 312);
        memcpy(e, Reference, sizeof(e));
        e[8] = 2;                                        /* number 2: not pending */
        CHECK(WcnReoStatusParse(e, sizeof(e), &s) == WcnReoStatusOk && s.cmd_num == 2 &&
              !WcnReoPendingTake(&p, s.cmd_num, &kind, &queue));
        memcpy(e, Reference, sizeof(e));
        e[0] = 0x3C;                                     /* tag 0x11E FLUSH_QUEUE_STATUS */
        CHECK(WcnReoStatusParse(e, sizeof(e), &s) == WcnReoStatusUnknown && s.tag == 0x11E);
    }
}

/* M7-1: Block Ack action frames, IEEE 802.11-2020 9.6.4 / net80211 ieee80211_recv_addba_req, worked by hand. */
static void TestBaAction(void)
{
    static const uint8_t bssid[6] = {0x02, 0x00, 0x00, 0x00, 0x00, 0x03}, sta[6] = {0x02, 0x00, 0x00, 0x00, 0x00, 0x01};
    uint8_t f[40];
    WcnBaAction a;
    memset(f, 0, sizeof(f));
    f[0] = 0xD0;
    memcpy(f + 4, sta, 6); memcpy(f + 10, bssid, 6); memcpy(f + 16, bssid, 6);
    /* ADDBA Request: token 7, params = immediate | TID 5 | bufsz 64 = 0x2 | 5 << 2 | 64 << 6 = 0x1016,
       timeout 0, SSN 0x123 -> SSN control 0x1230 */
    f[24] = 3; f[25] = 0; f[26] = 7; f[27] = 0x16; f[28] = 0x10; f[29] = 0; f[30] = 0; f[31] = 0x30; f[32] = 0x12;
    CHECK(WcnBaParse(f, 33, &a) == WcnBaAddbaReq && a.token == 7 && a.tid == 5 && a.bufsz == 64 && a.policy == 1 &&
          !a.amsdu && a.ssn == 0x123 && a.timeout == 0 && a.params == 0x1016 && !strcmp(WcnBaName(a.kind), "AddbaReq"));
    CHECK(WcnBaParse(f, 32, &a) == WcnBaShort);
    /* A-MSDU bit, TID 0, bufsz 256 (0x4000 | 1) */
    f[27] = 0x01; f[28] = 0x40;
    CHECK(WcnBaParse(f, 33, &a) == WcnBaAddbaReq && a.amsdu == 1 && a.policy == 0 && a.tid == 0 && a.bufsz == 256);
    /* ADDBA Response: token 9, status 37, params TID 3 bufsz 32, timeout 100 */
    f[25] = 1; f[26] = 9; f[27] = 37; f[28] = 0; f[29] = (uint8_t)(3 << 2 | 2); f[30] = 32 >> 2; f[31] = 100; f[32] = 0;
    CHECK(WcnBaParse(f, 33, &a) == WcnBaAddbaResp && a.token == 9 && a.status == 37 && a.tid == 3 && a.bufsz == 32 &&
          a.timeout == 100);
    /* DELBA: params initiator | TID 6 = 0x0800 | 0x6000, reason 39 */
    f[25] = 2; f[26] = 0x00; f[27] = 0x68; f[28] = 39; f[29] = 0;
    CHECK(WcnBaParse(f, 30, &a) == WcnBaDelba && a.tid == 6 && a.initiator == 1 && a.reason == 39);
    CHECK(WcnBaParse(f, 29, &a) == WcnBaShort);
    f[25] = 4;
    CHECK(WcnBaParse(f, 26, &a) == WcnBaOtherAction && a.action == 4);
    f[24] = 4;                                                 /* category public: not ours */
    CHECK(WcnBaParse(f, 30, &a) == WcnBaNone && a.category == 4);
    f[24] = 3; f[1] = 0x40;                                    /* protected: nothing read */
    CHECK(WcnBaParse(f, 30, &a) == WcnBaProtected && a.action == 0);
    f[1] = 0; f[0] = 0x08;                                     /* data frame */
    CHECK(WcnBaParse(f, 30, &a) == WcnBaNone);
    f[0] = 0xD0;
    CHECK(WcnBaParse(f, 25, &a) == WcnBaShort && WcnBaParse(f, 24, &a) == WcnBaNone && WcnBaParse(NULL, 30, &a) == WcnBaNone);
    CHECK(!strcmp(WcnBaName(WcnBaKinds), "?"));
}

/* M7-5: ADDBA Response by hand from net80211 (input.c:3115-3120, output.c:1986-2012) and the real request of the
   AP in the 0.7.0.54 trace (BaAction 1: token 1, params 0x1003 = A-MSDU | immediate | TID 0 | bufsz 64, timeout 0). */
static void TestBaResp(void)
{
    static const uint8_t bssid[6] = {0x02, 0x00, 0x00, 0x00, 0x00, 0x03}, sta[6] = {0x02, 0x00, 0x00, 0x00, 0x00, 0x01};
    static const uint8_t want[33] = {0xD0, 0, 0, 0, 0x02, 0x00, 0x00, 0x00, 0x00, 0x03, 0x02, 0x00, 0x00, 0x00, 0x00, 0x01,
                                     0x02, 0x00, 0x00, 0x00, 0x00, 0x03, 0, 0, 3, 1, 1, 0, 0, 0x03, 0x10, 0, 0};
    static const uint8_t req54[33] = {0xD0, 0x00, 0x3C, 0x00, 0x02, 0x00, 0x00, 0x00, 0x00, 0x01, 0x02, 0x00, 0x00, 0x00,
                                      0x00, 0x03, 0x02, 0x00, 0x00, 0x00, 0x00, 0x03, 0x90, 0x01, 0x03, 0x00, 0x01, 0x03,
                                      0x10, 0x00, 0x00, 0x10, 0x00};
    uint8_t out[40];
    WcnBaAction a;
    CHECK(WcnBaParse(req54, sizeof(req54), &a) == WcnBaAddbaReq && a.token == 1 && a.tid == 0 && a.bufsz == 64 &&
          a.ssn == 1 && a.timeout == 0 && a.policy == 1 && a.amsdu == 1);
    memset(out, 0xEE, sizeof(out));
    CHECK(WcnBaRespFrame(bssid, sta, &a, WcnBaStatusSuccess, out, sizeof(out)) == 33 && !memcmp(out, want, 33) &&
          out[33] == 0xEE);
    CHECK(WcnBaParse(out, 33, &a) == WcnBaAddbaResp && a.status == 0 && a.token == 1 && a.bufsz == 64 && a.amsdu == 1);
    /* TID 6, no A-MSDU asked (1 given), bufsz 0 -> 64, timeout 0x1234 echoed, token 0x5A */
    WcnBaParse(req54, sizeof(req54), &a);
    a.tid = 6; a.params = (uint16_t)(2 | 6 << 2); a.bufsz = 0; a.timeout = 0x1234; a.token = 0x5A;
    CHECK(WcnBaRespFrame(bssid, sta, &a, WcnBaStatusSuccess, out, sizeof(out)) == 33 && out[26] == 0x5A &&
          out[29] == (uint8_t)(1 | 2 | 6 << 2) && out[30] == (64 << 6) >> 8 && out[31] == 0x34 && out[32] == 0x12);
    a.bufsz = 32;
    CHECK(WcnBaRespFrame(bssid, sta, &a, WcnBaStatusSuccess, out, sizeof(out)) == 33 &&
          (out[29] | out[30] << 8) == (1 | 2 | 6 << 2 | 32 << 6));
    /* 0.7.0.64 (H1): delayed policy: no Success (0.7.0.63 answered Success with policy 0), refused as net80211 does
       (input.c:3102-3104, 3144-3148; output.c:2003-2011): status 37, params TID only, timeout 0 */
    a.params = (uint16_t)(6 << 2); a.policy = 0;
    memset(out, 0xEE, sizeof(out));
    CHECK(!WcnBaRespFrame(bssid, sta, &a, WcnBaStatusSuccess, out, sizeof(out)) && out[0] == 0xEE);
    CHECK(WcnBaRespFrame(bssid, sta, &a, WcnBaStatusRefused, out, sizeof(out)) == 33 && out[26] == 0x5A &&
          out[27] == 37 && !out[28] && out[29] == 6 << 2 && !out[30] && !out[31] && !out[32] && out[33] == 0xEE);
    CHECK(WcnBaParse(out, 33, &a) == WcnBaAddbaResp && a.status == 37 && a.token == 0x5A && a.tid == 6 && !a.policy &&
          !a.bufsz && !a.amsdu && !a.timeout);
    CHECK(WcnBaWindow(0) == 64 && WcnBaWindow(1) == 1 && WcnBaWindow(64) == 64 && WcnBaWindow(65) == 64 &&
          WcnBaWindow(1023) == 64);
    WcnBaParse(req54, sizeof(req54), &a);
    CHECK(!WcnBaRespFrame(bssid, sta, &a, WcnBaStatusSuccess, out, 32) &&
          !WcnBaRespFrame(NULL, sta, &a, WcnBaStatusSuccess, out, 40));
    a.kind = WcnBaDelba;
    CHECK(!WcnBaRespFrame(bssid, sta, &a, WcnBaStatusRefused, out, sizeof(out)));
}

/* 0.7.0.64 (H1): a Block Ack frame is served only from the BSSID to this station and without an RX error (0.7.0.63:
   addr2 not checked on the data path, the RX status looked at after the frame was queued on the MGMT path) */
static void TestBaToUs(void)
{
    static const uint8_t bssid[6] = {0x02, 0x00, 0x00, 0x00, 0x00, 0x03}, sta[6] = {0x02, 0x00, 0x00, 0x00, 0x00, 0x01};
    uint8_t f[33] = {0xD0, 0};
    memcpy(f + 4, sta, 6); memcpy(f + 10, bssid, 6); memcpy(f + 16, bssid, 6);
    CHECK(WcnBaToUs(f, 33, sta, bssid, 0) && WcnBaToUs(f, 24, sta, bssid, 0) && !WcnBaToUs(f, 23, sta, bssid, 0));
    CHECK(!WcnBaToUs(f, 33, sta, bssid, 0x01) && !WcnBaToUs(f, 33, sta, bssid, 0x20));   /* CRC, KEY_CACHE_MISS */
    f[15] ^= 1; CHECK(!WcnBaToUs(f, 33, sta, bssid, 0));                                   /* another transmitter */
    f[15] ^= 1; f[9] ^= 1; CHECK(!WcnBaToUs(f, 33, sta, bssid, 0));                        /* another receiver */
    f[9] ^= 1; CHECK(!WcnBaToUs(NULL, 33, sta, bssid, 0) && !WcnBaToUs(f, 33, sta, NULL, 0));
}

/* M7-4: error ring entries. Hand values from qwzreg.h: hal_reo_dest_ring info0 at byte 28 (8462), BUFFER_TYPE bit 0,
   PUSH_REASON 2:1, ERROR_CODE 7:3 (8455-8457), ERR_DETECTED 0 (8431), PN_CHECK_FAILED 11 (8436-8447);
   hal_wbm_release_ring_rx info0 at byte 8 (9639), SRC_MODULE 2:0, DESC_TYPE 8:6, RXDMA push 18:17 and code 23:19,
   REO push 25:24 and code 30:26 (9595-9603), CC_STATUS bit 16 (9635), RXDMA 1, REO 2 (9538-9540). */
static void TestErrRing(void)
{
    uint8_t e[32];
    WcnReoErr r;
    memset(e, 0, sizeof(e));
    W32(e + 28, 11u << 3);                                     /* REO2SW0: ERR_DETECTED, PN_CHECK_FAILED */
    CHECK(WcnReoErrDecode(WcnErrRingReo, e, 32, &r) == 0 && r.info0 == 0x58 && r.error_code == 11 &&
          r.push_reason == 0 && r.reo_code && r.pn_check_failed);
    W32(e + 28, 11u << 3 | 1u << 1);                          /* routing instruction: not an error */
    CHECK(WcnReoErrDecode(WcnErrRingReo, e, 32, &r) == 0 && r.push_reason == 1 && !r.pn_check_failed);
    W32(e + 28, 12u << 3 | 1u);                               /* 2K_ERR_FLAG_SET, link descriptor */
    CHECK(WcnReoErrDecode(WcnErrRingReo, e, 32, &r) == 0 && r.error_code == 12 && r.buffer_type == 1 && !r.pn_check_failed);
    memset(e, 0, sizeof(e));
    W32(e + 8, 2u | 11u << 26 | 1u << 16);                    /* WBM2SW3: from REO, PN_CHECK_FAILED, CC */
    CHECK(WcnReoErrDecode(WcnErrRingWbm, e, 32, &r) == 0 && r.src_module == 2 && r.cc && r.reo_code &&
          r.error_code == 11 && r.pn_check_failed && r.desc_type == 0);
    W32(e + 8, 1u | 11u << 19 | 3u << 6);                     /* from RXDMA, code 11 is an RXDMA code: not PN */
    CHECK(WcnReoErrDecode(WcnErrRingWbm, e, 32, &r) == 0 && r.src_module == 1 && !r.reo_code &&
          r.error_code == 11 && r.desc_type == 3 && !r.pn_check_failed);
    W32(e + 8, 4u | 11u << 26);                                /* from SW: no code */
    CHECK(WcnReoErrDecode(WcnErrRingWbm, e, 32, &r) == 0 && !r.error_code && !r.pn_check_failed);
    W32(e + 28, 11u << 3);                                     /* REO2SW0 bytes are not read for WBM */
    W32(e + 8, 0);
    CHECK(WcnReoErrDecode(WcnErrRingWbm, e, 32, &r) == 0 && !r.pn_check_failed);
    /* DA_MCBC: rx_mpdu_desc info0 bit 28 (8191), rx_msdu_desc info0 bit 26 (8277); REO2SW0 mpdu at 8, msdu at 16,
       WBM2SW3 mpdu at 12, msdu at 20 */
    memset(e, 0, sizeof(e));
    W32(e + 8, 1u << 28);
    CHECK(WcnReoErrDecode(WcnErrRingReo, e, 32, &r) == 0 && r.group && r.group_qwz && !r.group_ath12k && r.mpdu_info0 == 1u << 28);
    CHECK(WcnReoErrDecode(WcnErrRingWbm, e, 32, &r) == 0 && !r.group);  /* byte 8 is info0 there */
    memset(e, 0, sizeof(e));
    W32(e + 20, 1u << 26);
    CHECK(WcnReoErrDecode(WcnErrRingWbm, e, 32, &r) == 0 && r.group && r.msdu_info0 == 1u << 26);
    W32(e + 16, 1u << 26);
    CHECK(WcnReoErrDecode(WcnErrRingReo, e, 32, &r) == 0 && r.group);
    W32(e + 16, 0); W32(e + 20, 0); W32(e + 12, 1u << 28);
    CHECK(WcnReoErrDecode(WcnErrRingWbm, e, 32, &r) == 0 && r.group);
    W32(e + 12, 0);
    /* ath12k: rx_msdu_desc info0 bit 20 (wifi7_hal_desc.h:599) */
    W32(e + 20, 1u << 20);
    CHECK(WcnReoErrDecode(WcnErrRingWbm, e, 32, &r) == 0 && r.group && r.group_ath12k && !r.group_qwz);
    W32(e + 20, 0); W32(e + 16, 1u << 20);
    CHECK(WcnReoErrDecode(WcnErrRingReo, e, 32, &r) == 0 && r.group && r.group_ath12k && !r.group_qwz);
    W32(e + 16, 0);
    CHECK(WcnReoErrDecode(WcnErrRingReo, e, 32, &r) == 0 && !r.group);
    CHECK(WcnReoErrDecode(WcnErrRingReo, e, 31, &r) == -1 && !r.info0 && WcnReoErrDecode(2, e, 32, &r) == -1 &&
          WcnReoErrDecode(WcnErrRingReo, NULL, 32, &r) == -1);
}

int main(void)
{
    TestErrRing();
    TestObserve();
    TestReference();
    TestBaAction();
    TestBaResp();
    TestBaToUs();
    TestQueueStats();
    TestPn();
    TestBa();
    TestRings();
    TestStatus();
    TestPending();
    if (failures) return 1;
    printf("reo: all checks passed\n");
    return 0;
}

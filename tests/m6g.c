/* M6 step 5 model test: the replay check on the host (5a) and the group key handshake (5b). The access point and the
   keys are the model of tests/m6.c; mpdu_start is the one of a group frame of 0.7.0.46. */
#define main m6_main
#include "m6.c"
#undef main
#include "../src/m6_rekey.h"

static uint8_t B[2048];
static WcnRxFrame F;
static WcnPn P;
static uint64_t Seen;
static WcnPnSeen S;                     /* all of the last Ring() */

static void Le32(uint8_t *p, uint32_t v) { for (unsigned i = 0; i < 4; ++i) p[i] = (uint8_t)(v >> (8 * i)); }
static void SetPn(uint64_t pn) { for (unsigned i = 0; i < 16; ++i) B[152 + 12 + i] = (uint8_t)(i < 8 ? pn >> (8 * i) : 0); }

/* A frame as the card gives it. key: key id in the descriptor; tid 16: without QoS (mpdu_start NON_QOS) */
static void Rx(int group, unsigned key, unsigned tid, uint64_t pn)
{
    static const char mpdu[] =
        "000000000000000000000000010000000000000000000000000000001A04000002000000042056253E0002005F020500010700008DC00800"
        "0842000001005E0000FB020000000002020000000002000000000000";
    static const uint8_t mdns[6] = {1, 0, 0x5E, 0, 0, 0xFB};
    uint8_t *p = B + 400;
    memset(B, 0, sizeof(B));
    Hex(mpdu, B + 152);
    B[50] = 0x80; B[51] = 0x72;          /* msdu_end info5: first and last MSDU */
    Le32(B + 80, 200);                   /* MSDU length */
    B[85] = 1;                           /* native wifi */
    Le32(B + 132, 1u << 31);             /* done, decrypt status OK */
    if (!group) memcpy(B + 152 + 60, Sta, 6);
    B[152 + 48] = (uint8_t)key;
    Le32(B + 152 + 28, 0x41A | (tid & 15) << 15);
    if (tid < WcnPnNonQos) B[152 + 54] &= (uint8_t)~0x08; else B[152 + 54] |= 0x08; /* info6 bit 19 */
    SetPn(pn);
    p[0] = 0x08; p[1] = 0x42;
    memcpy(p + 4, group ? mdns : Sta, 6); memcpy(p + 10, Ap, 6); memcpy(p + 16, Ap, 6);
    memcpy(p + 24, "\xAA\xAA\x03\0\0\0\x08\0", 8);
}

static int Ring(unsigned ring)
{
    WcnPnSeen s;
    int kind;
    WcnRxDecode(B, sizeof(B), Ap, Sta, &F);
    CHECK(F.kind == WcnRxDataFromAp);
    kind = WcnPnCheck(&P, ring, B, sizeof(B), &F, &s);
    S = s;
    Seen = 0;
    for (unsigned i = WcnPnBytes; i--;) Seen = Seen << 8 | s.raw[i];
    return kind;
}

static int Pn(int group, unsigned key, unsigned tid, uint64_t pn) { Rx(group, key, tid, pn); return Ring(0); }

/* the six bytes most significant first */
static int PnBe(int group, unsigned key, unsigned tid, uint64_t pn)
{
    Rx(group, key, tid, 0);
    for (unsigned i = 0; i < WcnPnBytes; ++i) B[152 + 12 + i] = (uint8_t)(pn >> (8 * (WcnPnBytes - 1 - i)));
    return Ring(0);
}

static void TestPn(void)
{
    static const uint8_t rsc[8] = {0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0, 0};
    WcnPnReset(&P);
    /* no key yet: nothing is accepted and nothing is remembered */
    CHECK(Pn(1, 1, 0, 9) == WcnPnNoKey && Seen == 9 && Pn(0, 0, 0, 9) == WcnPnNoKey);
    WcnPnKey(&P, 0, NULL);
    CHECK(Pn(1, 1, 0, 9) == WcnPnNoKey);
    WcnPnKey(&P, 1, NULL);
    /* the numbers of 0.7.0.46 */
    CHECK(Pn(1, 1, 0, 1) == WcnPnOk && Pn(1, 1, 0, 2) == WcnPnOk && Pn(1, 1, 0, 3) == WcnPnOk && Seen == 3);
    /* repeated, rolled back, a gap, back into the gap */
    CHECK(Pn(1, 1, 0, 3) == WcnPnReplay && Seen == 3 && Pn(1, 1, 0, 1) == WcnPnReplay);
    CHECK(Pn(1, 1, 0, 500) == WcnPnOk && Pn(1, 1, 0, 499) == WcnPnReplay && Pn(1, 1, 0, 4) == WcnPnReplay);
    CHECK(Pn(1, 1, 0, 500) == WcnPnReplay && Pn(1, 1, 0, 501) == WcnPnOk);
    /* a refused frame changes nothing */
    CHECK(Pn(1, 1, 0, 7) == WcnPnReplay && Pn(1, 1, 0, 501) == WcnPnReplay);
    /* unicast apart from group, and by TID */
    CHECK(Pn(0, 0, 0, 1) == WcnPnOk && Pn(0, 0, 0, 1) == WcnPnCandidate && Pn(1, 1, 0, 502) == WcnPnOk);
    CHECK(Pn(0, 0, 0, 900) == WcnPnOk && Pn(1, 1, 0, 503) == WcnPnOk && Pn(1, 1, 0, 600) == WcnPnOk);
    CHECK(Pn(0, 0, 6, 2) == WcnPnOk && Pn(0, 0, 6, 2) == WcnPnCandidate && Pn(0, 0, 0, 900) == WcnPnCandidate);
    CHECK(Pn(0, 0, 15, 1) == WcnPnOk && Pn(0, 0, 14, 1) == WcnPnOk);
    /* two group keys at a time */
    CHECK(Pn(1, 2, 0, 1) == WcnPnNoKey);
    WcnPnKey(&P, 2, NULL);
    CHECK(Pn(1, 2, 0, 1) == WcnPnOk && Pn(1, 2, 0, 1) == WcnPnReplay && Pn(1, 1, 0, 601) == WcnPnOk);
    /* Key RSC: the next number is the first one accepted, with every TID */
    WcnPnKey(&P, 3, rsc);
    CHECK(Pn(1, 3, 0, 0x262524232221) == WcnPnReplay && Pn(1, 3, 0, 0x262524232222) == WcnPnOk);
    CHECK(Pn(1, 3, 5, 0x262524232221) == WcnPnReplay && Pn(1, 3, 5, 0x262524232222) == WcnPnOk);
    CHECK(Pn(1, 3, 0, 0x212223242526) == WcnPnReplay);
    /* all 48 bits */
    WcnPnKey(&P, 0, NULL);
    for (unsigned i = 0; i < 48; ++i) CHECK(Pn(0, 0, 0, 1ull << i) == WcnPnOk && Pn(0, 0, 0, 1ull << i) == WcnPnCandidate);
    CHECK(Pn(0, 0, 0, 0xFFFFFFFFFFFF) == WcnPnOk && Seen == 0xFFFFFFFFFFFF);
    CHECK(Pn(0, 0, 0, 1) == WcnPnCandidate);                            /* it never starts anew with the same key */
    WcnPnKey(&P, 4, NULL);                                           /* no such key */
    CHECK(Pn(1, 1, 0, 601) == WcnPnReplay);
    /* a new key starts anew, the others go on */
    WcnPnKey(&P, 0, NULL);
    CHECK(Pn(0, 0, 0, 1) == WcnPnOk && Pn(0, 0, 6, 1) == WcnPnOk && Pn(1, 1, 0, 601) == WcnPnReplay);
}

/* a format error: dropped, the numbers stay; the slot it closed is opened again for the next case */
static int Bad(void)
{
    WcnPn before = P;
    int kind = Ring(0);
    memset(P.off, 0, sizeof(P.off));
    return kind == WcnPnFormat && !WcnPnPass(kind) && !memcmp(before.last, P.last, sizeof(P.last));
}

static void TestPnFormat(void)
{
    WcnPnReset(&P);
    WcnPnKey(&P, 0, NULL); WcnPnKey(&P, 1, NULL);
    Rx(1, 1, 0, 5); B[152 + 45] &= (uint8_t)~2; CHECK(Bad());        /* no encryption info */
    Rx(1, 1, 0, 5); Le32(B + 152 + 28, 0x41E); CHECK(Bad());         /* open network */
    Rx(1, 1, 0, 5); Le32(B + 152 + 28, 0x412); CHECK(Bad());         /* TKIP */
    Rx(1, 1, 0, 0); CHECK(Bad());
    Rx(1, 0, 0, 5); CHECK(Bad());                                    /* group frame under the pairwise key */
    Rx(0, 1, 0, 5); CHECK(Bad());                                    /* and the other way round */
    Rx(1, 4, 0, 5); CHECK(Bad());
    Rx(1, 0x60, 0, 5); CHECK(Bad());                                 /* the octet of the CCMP header */
    for (unsigned i = 6; i < 16; ++i) { Rx(1, 1, 0, 5); B[152 + 12 + i] = 1; CHECK(Bad()); }
    Rx(1, 1, 0, 5); Le32(B + 132, 1u << 31 | 2u << 10);              /* not decrypted: the caller's error */
    CHECK(Ring(0) == WcnPnFormat && Clean(P.off, sizeof(P.off)));
    Rx(1, 1, 0, 5); CHECK(Ring(4) == WcnPnFormat);
    Rx(1, 1, 0, 5); WcnRxDecode(B, sizeof(B), Ap, Sta, &F);
    CHECK(WcnPnCheck(&P, 0, B, 399, &F, NULL) == WcnPnFormat && WcnPnCheck(&P, 0, B, 400, &F, NULL) == WcnPnOk);
    /* 0.7.0.64: decrypted without the Protected bit in the header: checked by the descriptor all the same */
    Rx(0, 0, 0, 5); B[401] = 2; CHECK(Ring(0) == WcnPnOk);
    Rx(0, 0, 0, 5); B[401] = 2; CHECK(Ring(0) == WcnPnCandidate);
    CHECK(!strcmp(WcnPnName(WcnPnReplay), "Replay") && !strcmp(WcnPnName(9), "?"));
}

static int Part(unsigned ring, int first, int last, uint64_t pn)
{
    Rx(0, 0, 0, pn);
    B[51] = (uint8_t)(0x42 | (first ? 0x10 : 0) | (last ? 0x20 : 0));
    if (!first) memset(B + 152 + 12, 0xEE, 16);                      /* valid in the first descriptor only */
    return Ring(ring);
}

static void TestAmsdu(void)
{
    WcnPnReset(&P);
    WcnPnKey(&P, 0, NULL);
    CHECK(Part(0, 0, 1, 0) == WcnPnFormat);                          /* nothing to go on with */
    CHECK(Part(0, 1, 0, 5) == WcnPnOk && Part(0, 0, 0, 0) == WcnPnOk && Part(0, 0, 1, 0) == WcnPnOk);
    CHECK(Part(0, 0, 1, 0) == WcnPnFormat);                          /* it is over */
    CHECK(Part(0, 1, 0, 5) == WcnPnCandidate && Part(0, 0, 0, 0) == WcnPnCandidate && Part(0, 0, 1, 0) == WcnPnCandidate);
    /* two rings at a time */
    CHECK(Part(0, 1, 0, 6) == WcnPnOk && Part(3, 1, 0, 4) == WcnPnCandidate);
    CHECK(Part(0, 0, 1, 0) == WcnPnOk && Part(3, 0, 1, 0) == WcnPnCandidate);
    /* an open one is ended by the next first MSDU */
    CHECK(Part(0, 1, 0, 7) == WcnPnOk && Part(0, 1, 1, 7) == WcnPnCandidate && Part(0, 0, 1, 0) == WcnPnFormat);
    CHECK(P.count[0][WcnPnOk] == 6 && P.count[0][WcnPnCandidate] == 6 && !P.count[0][WcnPnReplay] && P.count[0][WcnPnFormat] == 3);
    CHECK(Clean(P.count[1], sizeof(P.count[1])) && Clean(P.off, sizeof(P.off)));
}

/* 0.7.0.49: a counter per key and slot, slot 16 for frames without QoS. 0.7.0.64: unicast of slot 16 is checked */
static void TestSlots(void)
{
    WcnPnReset(&P);
    WcnPnKey(&P, 0, NULL); WcnPnKey(&P, 1, NULL);
    /* a frame without QoS (as the group frame of 0.7.0.46): slot 16, apart from TID 0 */
    Rx(1, 1, 16, 10); CHECK(Ring(0) == WcnPnOk && S.slot == WcnPnNonQos && S.key == 1 && !S.retry);
    CHECK(Pn(1, 1, 16, 10) == WcnPnReplay && S.before == 10 && S.last_ring == 0);
    CHECK(Pn(1, 1, 0, 3) == WcnPnOk && S.slot == 0 && Pn(1, 1, 0, 3) == WcnPnReplay && Pn(1, 1, 16, 11) == WcnPnOk);
    CHECK(Pn(1, 1, 7, 1) == WcnPnOk && Pn(1, 1, 16, 4) == WcnPnReplay && WcnPnLast(&P, 1) == 11);
    /* unicast TID 0..15: an old number passes (REO checked it), the last one stays; the ring and the retry bit kept */
    Rx(0, 0, 0, 50); CHECK(Ring(3) == WcnPnOk && S.last_ring == 0xFF);
    Rx(0, 0, 0, 49); B[152 + 46] |= 0x08;                            /* info4 bit 19: MPDU_RETRY */
    CHECK(Ring(1) == WcnPnCandidate && S.retry && S.before == 50 && S.last_ring == 3 && S.slot == 0 && Seen == 49);
    CHECK(Pn(0, 0, 0, 50) == WcnPnCandidate && !S.retry && Pn(0, 0, 0, 51) == WcnPnOk && WcnPnLast(&P, 0) == 51);
    /* unicast without QoS: REO has no PN_CHECK for it, the host drops an old number (0.7.0.63: Candidate, passed) */
    CHECK(Pn(0, 0, 16, 1) == WcnPnOk && Pn(0, 0, 16, 1) == WcnPnReplay && S.slot == WcnPnNonQos && S.before == 1);
    CHECK(P.count[0][WcnPnCandidate] == 2 && P.count[0][WcnPnReplay] == 1 && P.count[1][WcnPnReplay] == 3 &&
          !P.count[1][WcnPnCandidate]);
    /* a new key forgets the rings */
    WcnPnKey(&P, 0, NULL);
    CHECK(Pn(0, 0, 0, 1) == WcnPnOk && S.last_ring == 0xFF && P.last_ring[0][0] == 0);
    CHECK(!strcmp(WcnPnName(WcnPnCandidate), "Candidate"));
}

/* 0.7.0.64 (H1): the order is LE from the first frame (0.7.0.63 learnt it and let the first frames pass); the first
   number of a key is its Key RSC, RSC 0: only PN > 0 (net80211 ieee80211_input.c:206) */
static void TestFirst(void)
{
    static const uint8_t rsc[8] = {9, 0, 0, 0, 0, 0, 0, 0};
    WcnPnReset(&P);
    WcnPnKey(&P, 0, NULL); WcnPnKey(&P, 1, NULL);
    CHECK(WcnPnLast(&P, 1) == 0 && WcnPnLast(&P, 0) == 0);
    CHECK(Pn(1, 1, 0, 1) == WcnPnOk && Pn(1, 1, 0, 1) == WcnPnReplay && !WcnPnPass(WcnPnReplay));
    CHECK(Pn(0, 0, 0, 7) == WcnPnOk && Pn(0, 0, 0, 7) == WcnPnCandidate && WcnPnPass(WcnPnCandidate));
    CHECK(WcnPnPass(WcnPnOk) && WcnPnLast(&P, 1) == 1 && WcnPnLast(&P, 0) == 7);
    Rx(0, 0, 9, 0); CHECK(Ring(0) == WcnPnFormat);                   /* RSC 0, PN 0 */
    /* Key RSC of message 3 or group message 1: equal is a replay, the next one passes, in every slot */
    WcnPnKey(&P, 2, rsc);
    CHECK(WcnPnLast(&P, 2) == 9 && Pn(1, 2, 0, 9) == WcnPnReplay && Pn(1, 2, 3, 8) == WcnPnReplay);
    CHECK(Pn(1, 2, 0, 10) == WcnPnOk && Pn(1, 2, 16, 10) == WcnPnOk && WcnPnLast(&P, 2) == 10);
    /* the six bytes are read LE only: written most significant first they are a large number */
    CHECK(PnBe(1, 2, 0, 11) == WcnPnOk && Seen == 0x0B0000000000 && WcnPnLast(&P, 2) == 0x0B0000000000);
    CHECK(Pn(1, 2, 0, 11) == WcnPnReplay);
    CHECK(Pn(1, 3, 0, 1) == WcnPnNoKey && !WcnPnPass(WcnPnNoKey) && !WcnPnLast(&P, 3) && !WcnPnLast(&P, 4));
    CHECK(P.count[1][WcnPnOk] == 4 && P.count[1][WcnPnReplay] == 4 && P.count[0][WcnPnFormat] == 1);
}

/* 0.7.0.64 (H1): a format error closes its key and slot only, its frames are dropped (0.7.0.63: the check went off
   for all slots and every frame passed) */
static void TestOff(void)
{
    WcnPnReset(&P);
    WcnPnKey(&P, 0, NULL); WcnPnKey(&P, 1, NULL);
    CHECK(Pn(1, 1, 3, 5) == WcnPnOk && Pn(1, 1, 0, 5) == WcnPnOk);
    Rx(1, 1, 3, 6); B[152 + 45] &= (uint8_t)~2;
    CHECK(Ring(0) == WcnPnFormat && P.off[1][3] && !WcnPnPass(WcnPnFormat));
    /* the slot stays closed, a good number does not open it */
    CHECK(Pn(1, 1, 3, 7) == WcnPnOff && !WcnPnPass(WcnPnOff) && WcnPnLast(&P, 1) == 5);
    /* the other slots and keys go on */
    CHECK(Pn(1, 1, 0, 5) == WcnPnReplay && Pn(1, 1, 0, 6) == WcnPnOk && Pn(0, 0, 3, 1) == WcnPnOk);
    /* a new key opens it again */
    WcnPnKey(&P, 1, NULL);
    CHECK(!P.off[1][3] && Pn(1, 1, 3, 1) == WcnPnOk);
    /* no key: dropped, nothing closed */
    WcnPnReset(&P);
    WcnPnKey(&P, 1, NULL);
    Rx(0, 0, 0, 5); CHECK(Ring(0) == WcnPnNoKey);
    CHECK(Clean(P.off, sizeof(P.off)) && Pn(1, 1, 0, 1) == WcnPnOk && P.count[0][WcnPnNoKey] == 1);
    /* a key id that cannot be trusted closes nothing */
    Rx(1, 0, 0, 5); CHECK(Ring(0) == WcnPnFormat && Clean(P.off, sizeof(P.off)));
    /* an A-MSDU part with nothing before it */
    WcnPnReset(&P);
    WcnPnKey(&P, 0, NULL);
    Rx(0, 0, 0, 5); B[51] = 0x62; CHECK(Ring(0) == WcnPnFormat && Clean(P.off, sizeof(P.off)));
    CHECK(!strcmp(WcnPnName(WcnPnOff), "Off") && !strcmp(WcnPnName(WcnPnKinds), "?"));
}

/* ---- group key handshake ---- */

static WcnRekey K;

static int Give(int secured) { return WcnRekeyInput(&K, &W, Frame, FrameBytes, secured, &R); }

static void Up(void)
{
    ToKeys();
    memset(&K, 0, sizeof(K));
    WcnPnReset(&P);
    WcnPnKey(&P, 0, NULL);
    WcnPnKey(&P, 1, NULL);
}

/* the answer in K.frame, as the AP reads it */
static void Reply2(void)
{
    static const uint8_t llc[8] = {0xAA, 0xAA, 3, 0, 0, 0, 0x88, 0x8E};
    const uint8_t *f = K.frame;
    CHECK(K.state == WcnRekeyReply && K.bytes == 32 + WcnKeyHeader);
    CHECK(f[0] == 0x08 && f[1] == 0x41 && !memcmp(f + 4, Ap, 6) && !memcmp(f + 10, Sta, 6) && !memcmp(f + 16, Ap, 6));
    CHECK(!memcmp(f + 24, llc, 8));
    memset(Out, 0, sizeof(Out));
    memcpy(Out, f + 16, 6); memcpy(Out + 6, f + 10, 6); memcpy(Out + 12, f + 30, K.bytes - 30);
    Answer(0x0302, 0);
    CHECK(Clean(Out + 14 + WcnKeyNonce, 32));
}

static void Send2(int ok)
{
    unsigned answered = K.answered, unanswered = K.unanswered;
    Reply2();
    WcnRekeySent(&K, 2000);
    CHECK(K.state == WcnRekeyReplyWait && Clean(K.frame, sizeof(K.frame)) && !K.bytes);
    WcnRekeyTxDone(&K, ok);
    CHECK(K.state == WcnRekeyIdle && K.answered == answered + !!ok && K.unanswered == unanswered + !ok);
}

/* a new GTK from message 1 to the event of the card; the answer is not sent yet */
static void NewKey(unsigned index, unsigned fill)
{
    GtkIndex = index;
    memset(Gtk, (int)fill, 16);
    G1();
    CHECK(Give(1) == WcnRekeyTaken && R.install_gtk && K.state == WcnRekeyKey && K.index == index && !WcnRekeyStop(&K, 1000));
    CHECK(!memcmp(W.gtk, Gtk, 16) && W.gtk_index == index && !memcmp(W.gtk_rsc, Rsc, 8));
    WcnRekeySent(&K, 1000);
    CHECK(K.state == WcnRekeyKeyWait);
    WcnRekeyKeyDone(&K, &W, &P, 0, 1015);
    CHECK(!K.failed && Clean(W.gtk, 16) && !W.gtk_pending && W.inst_gtk_ok[index] && !memcmp(W.inst_gtk[index], Gtk, 16));
}

static void TestRotation(void)
{
    unsigned installed;
    Up();
    memset(Rsc, 0, 8);
    CHECK(Pn(1, 1, 0, 700) == WcnPnOk && Pn(1, 2, 0, 1) == WcnPnNoKey && Pn(0, 0, 0, 40) == WcnPnOk);
    /* 1 -> 2; both keys receive in between */
    Rsc[0] = 5;
    NewKey(2, 0x77);
    CHECK(Pn(1, 2, 0, 5) == WcnPnReplay && Pn(1, 2, 0, 6) == WcnPnOk);
    CHECK(Pn(1, 1, 0, 700) == WcnPnReplay && Pn(1, 1, 0, 701) == WcnPnOk && Pn(0, 0, 0, 40) == WcnPnCandidate);
    Send2(1);
    CHECK(K.taken == 1 && K.installed == 1 && K.answered == 1);
    /* message 1 again, the answer was lost: only the answer, and the packet numbers go on */
    CHECK(Pn(1, 2, 0, 300) == WcnPnOk);
    installed = K.installed;
    G1();
    CHECK(Give(1) == WcnRekeyRepeated && !R.install_gtk && R.action == WcnWpaSendG2);
    Send2(1);
    CHECK(K.installed == installed && K.repeated == 1 && Pn(1, 2, 0, 300) == WcnPnReplay && Pn(1, 2, 0, 6) == WcnPnReplay);
    /* the very same frame: replay, no answer */
    CHECK(Give(1) == WcnRekeyNotOurs && R.reason == WcnWpaReplayed && K.state == WcnRekeyIdle && !K.failed);
    /* that key under another index: not installed either */
    GtkIndex = 3; G1();
    CHECK(Give(1) == WcnRekeyRepeated && !R.install_gtk && !W.inst_gtk_ok[3]);
    Send2(1);
    CHECK(Pn(1, 3, 0, 1) == WcnPnNoKey);
    /* 2 -> 1 -> 2, each time with a new key: its numbers start anew */
    Rsc[0] = 0;
    CHECK(Pn(1, 1, 0, 1) == WcnPnReplay);
    NewKey(1, 0x78);
    CHECK(Pn(1, 1, 0, 1) == WcnPnOk && Pn(1, 2, 0, 300) == WcnPnReplay && Pn(1, 2, 0, 301) == WcnPnOk);
    Send2(1);
    NewKey(2, 0x79);
    CHECK(Pn(1, 2, 0, 1) == WcnPnOk && Pn(1, 1, 0, 1) == WcnPnReplay && Pn(0, 0, 0, 41) == WcnPnOk);
    Send2(1);
    CHECK(K.taken == 3 && K.installed == 3 && K.repeated == 2 && K.answered == 5 && !K.unanswered && !K.busy);
}

static void TestLosses(void)
{
    WcnWpa before;
    Up();
    NewKey(2, 0x77);
    /* the answer does not reach the AP, it asks again: no second installation */
    CHECK(Pn(1, 2, 0, 0x262524232299) == WcnPnOk);
    Send2(0);
    CHECK(!WcnRekeyStop(&K, 99999));
    G1(); CHECK(Give(1) == WcnRekeyRepeated);
    Send2(1);
    CHECK(K.installed == 1 && Pn(1, 2, 0, 0x262524232299) == WcnPnReplay);
    /* a message while the key is being installed: not looked at; its repetition is answered */
    Up();
    GtkIndex = 2; memset(Gtk, 0x77, 16); G1();
    CHECK(Give(1) == WcnRekeyTaken);
    for (int i = 0; i < 2; ++i) {
        before = W;
        G1(); CHECK(Give(1) == WcnRekeyBusy && !memcmp(&before, &W, sizeof(W)));
        WcnRekeySent(&K, 1000);
    }
    CHECK(K.state == WcnRekeyKeyWait && K.busy == 2);
    WcnRekeyKeyDone(&K, &W, &P, 0, 1015);
    before = W;
    G1(); CHECK(Give(1) == WcnRekeyBusy && !memcmp(&before, &W, sizeof(W)));
    CHECK(K.state == WcnRekeyReply && K.bytes);
    WcnRekeySent(&K, 1020); WcnRekeyTxDone(&K, 1);
    G1(); CHECK(Give(1) == WcnRekeyRepeated);
    Send2(1);
    CHECK(K.installed == 1 && K.taken == 1 && K.busy == 3);
    /* in the clear */
    before = W;
    GtkIndex = 1; memset(Gtk, 0x78, 16); G1();
    CHECK(Give(0) == WcnRekeyOpen && K.plain == 1 && K.state == WcnRekeyIdle && !memcmp(&before, &W, sizeof(W)));
    CHECK(Give(1) == WcnRekeyTaken);
}

static void TestBad(void)
{
    WcnWpa before;
    Up();
    /* not ours: 4-way messages, another protocol, rubbish; the handshake is not touched */
    before = W;
    M1(); CHECK(Give(1) == WcnRekeyNotOurs && !memcmp(&before, &W, sizeof(W)));
    M3(Mixed, sizeof(Mixed)); CHECK(Give(1) == WcnRekeyNotOurs && !memcmp(&before, &W, sizeof(W)));
    G1(); Frame[13] = 0; CHECK(Give(1) == WcnRekeyNotOurs && !memcmp(&before, &W, sizeof(W)));
    G1(); Frame[15] = 0; CHECK(Give(1) == WcnRekeyNotOurs && !memcmp(&before, &W, sizeof(W)));
    G1(); FrameBytes = 14 + WcnKeyHeader - 1; CHECK(Give(1) == WcnRekeyNotOurs && !memcmp(&before, &W, sizeof(W)));
    /* a wrong MIC or wrapping is no reason to leave */
    GtkIndex = 2; memset(Gtk, 0x77, 16);
    G1(); Frame[14 + WcnKeyMic] ^= 1; CHECK(Give(1) == WcnRekeyNotOurs && R.reason == WcnWpaBadMic);
    G1(); Frame[14 + WcnKeyHeader] ^= 1; Sign(); CHECK(Give(1) == WcnRekeyNotOurs && R.reason == WcnWpaBadWrap);
    CHECK(K.state == WcnRekeyIdle && !K.failed && !K.taken && W.inst_gtk_ok[1] && !W.inst_gtk_ok[2]);
    /* a GTK with index 0 is */
    GtkIndex = 0; G1(); CHECK(Give(1) == WcnRekeyNotOurs && !strcmp(WcnRekeyStop(&K, 0), "RekeyRefused"));
    GtkIndex = 2; G1(); CHECK(Give(1) == WcnRekeyBusy);              /* nothing more after a failure */
    /* the card refuses the key */
    Up();
    GtkIndex = 2; memset(Gtk, 0x77, 16); G1(); CHECK(Give(1) == WcnRekeyTaken);
    WcnRekeySent(&K, 1000);
    CHECK(!WcnRekeyStop(&K, 3999) && !strcmp(WcnRekeyStop(&K, 4000), "RekeyNoEvent"));
    WcnRekeyKeyDone(&K, &W, &P, 1, 1010);
    CHECK(!strcmp(WcnRekeyStop(&K, 1010), "RekeyGtkRefused") && !P.live[2] && !W.inst_gtk_ok[2] && !K.installed);
    CHECK(K.state == WcnRekeyKeyWait);                               /* and it is not answered */
    /* an event nobody waits for */
    Up();
    WcnRekeyKeyDone(&K, &W, &P, 0, 1010); CHECK(!strcmp(WcnRekeyStop(&K, 0), "RekeyKeyEvent"));
    Up();
    GtkIndex = 2; memset(Gtk, 0x77, 16); G1(); CHECK(Give(1) == WcnRekeyTaken);
    WcnRekeyKeyDone(&K, &W, &P, 0, 1010); CHECK(!strcmp(WcnRekeyStop(&K, 0), "RekeyKeyEvent") && !P.live[2]);
    /* a 4-way message in between, against the rules */
    Up();
    GtkIndex = 2; memset(Gtk, 0x77, 16); G1(); CHECK(Give(1) == WcnRekeyTaken);
    WcnRekeySent(&K, 1000);
    GtkIndex = 3; memset(Gtk, 0x79, 16); M3(Mixed, sizeof(Mixed)); Input(1);
    CHECK(R.action == WcnWpaSendM4);
    WcnRekeyKeyDone(&K, &W, &P, 0, 1010);
    CHECK(!strcmp(WcnRekeyStop(&K, 0), "RekeyState") && !P.live[2] && !P.live[3]);
    /* the answer hangs */
    Up();
    NewKey(2, 0x77);
    WcnRekeyTxDone(&K, 1); CHECK(K.state == WcnRekeyReply && !K.answered);
    WcnRekeySent(&K, 2000);
    CHECK(!WcnRekeyStop(&K, 6999) && !strcmp(WcnRekeyStop(&K, 7000), "RekeyTxStuck"));
    WcnRekeySent(&K, 6000); CHECK(K.state == WcnRekeyReplyWait && K.since_ms == 2000);
}

static void TestFrame(void)
{
    uint8_t eth[200], out[256];
    memset(eth, 0x5A, sizeof(eth));
    memcpy(eth, Ap, 6); memcpy(eth + 6, Sta, 6); eth[12] = 0x88; eth[13] = 0x8E;
    CHECK(WcnEapolProtected(eth, 113, Ap, Sta, out, sizeof(out)) == 131 && out[0] == 8 && out[1] == 0x41);
    CHECK(!memcmp(out + 32, eth + 14, 99) && out[30] == 0x88 && out[31] == 0x8E);
    CHECK(WcnEapolProtected(eth, 113, Ap, Sta, out, 131) == 131 && !WcnEapolProtected(eth, 113, Ap, Sta, out, 130));
    CHECK(!WcnEapolProtected(eth, 13, Ap, Sta, out, sizeof(out)) && !WcnEapolProtected(NULL, 113, Ap, Sta, out, sizeof(out)));
    eth[13] = 0; CHECK(!WcnEapolProtected(eth, 113, Ap, Sta, out, sizeof(out))); eth[13] = 0x8E;
    eth[0] ^= 1; CHECK(!WcnEapolProtected(eth, 113, Ap, Sta, out, sizeof(out))); eth[0] ^= 1;
    eth[6] ^= 1; CHECK(!WcnEapolProtected(eth, 113, Ap, Sta, out, sizeof(out)));
}

int main(void)
{
    TestPn();
    TestPnFormat();
    TestFirst();
    TestOff();
    TestAmsdu();
    TestSlots();
    TestRotation();
    TestLosses();
    TestBad();
    TestFrame();
    printf(failed ? "m6g FAIL\n" : "m6g ok\n");
    return failed;
}

/* M7-6, D5b R1: order of the sequence over a substitute BAR (a register array, every write logged in order),
   and nothing written after a failed step. M7-7: R2 (M3) after a Done R1, the same rule. */
#include "../src/d5b_r1.h"
#include "../src/boot_protocol.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

enum { Bar = 0x4000, WakeDb = 0x1418, CmdDb = 0x70, TxDb = 0x1000 + 8 * 20, LogMax = 64 };
typedef struct { char kind; uint32_t address; uint64_t value; uint64_t at; } Write;
typedef struct {
    uint32_t regs[Bar / 4];
    uint32_t ee;
    Write log[LogMax];
    unsigned writes;
    uint64_t now;
    /* behaviour */
    unsigned lose_read_at, reads;        /* the n-th read returns 0xFFFFFFFF */
    WcnR1Qmi qmi;
    int stop_code[2], stop_silent[2], syserr_in_stop[2], status_syserr_after_qmi;
    unsigned extra_ctrl, drain_data;
    unsigned data_calls;                 /* ring 1 events handed to the data hook */
    /* R2: MHISTATUS says M3 on the m3_at-th status read after the MHICTRL write (0: never) */
    unsigned m3_at, m3_reads, m3_event, syserr_at, syserr_event_at, lose_status_at, ee_after;
    int m3_requested;
    unsigned pk;                         /* the private cursor of ring 0 (R2) */
    /* R3: MHICTRL RESET bit clears on the reset_clear_at-th MHICTRL read after the RESET write (0: never) */
    unsigned reset_clear_at, reset_reads, lose_bhi_at, bhi_reads, syserr_reset_at;
    int reset_requested;
    uint32_t bhi[0x40 / 4];
    /* R4 (M7-9): WLAON behind the window; the 0x3008 pulse; after it MHISTATUS = status_pulse (+ SYSERR when
       pulse_syserr), EE = 0 from the pbl_ee_at-th EE read on (0: at once); an MHI RESET clears SYSERR on the
       r4_clear_at-th MHICTRL read (keep_syserr: it stays) */
    uint32_t cookie, warm, window, status_pulse;
    int pulse_set, pulse_done, pulse_syserr, keep_syserr, lose_set_flush, lose_clear_flush, refuse_window, r4_reset;
    unsigned pbl_ee_at, ee_reads, r4_clear_at, r4_reads, lose_wread_at, wreads;
    unsigned writes_at_read[256], r4_first_read;
    uint32_t read_addr[256];
    /* M7-10: the gate sealed by a 30 s timeout of Shutdown / Halt (at once, or from seal_at on): no write reaches the
       card, each refused one counted */
    int sealed;
    uint64_t seal_at;
    unsigned blocked;
    /* event queue of ring 0 / 1 */
    WcnEvent q[2][16];
    unsigned qn[2], qr[2];
} Mock;

static void Log(Mock *m, char kind, uint32_t address, uint64_t value)
{
    assert(m->writes < LogMax);
    m->log[m->writes].kind = kind;
    m->log[m->writes].address = address;
    m->log[m->writes].value = value;
    m->log[m->writes].at = m->now;
    ++m->writes;
}

static int Sealed(Mock *m)
{
    if (!m->sealed && !(m->seal_at && m->now >= m->seal_at)) return 0;
    ++m->blocked;
    return 1;
}

static void Push(Mock *m, unsigned ring, uint64_t pointer, uint32_t data, uint32_t control)
{
    WcnEvent *e = &m->q[ring][m->qn[ring]++];
    assert(m->qn[ring] <= 16);
    e->pointer = pointer;
    e->data = data;
    e->control = control;
}

static int Read(void *ctx, uint32_t address, uint32_t *value)
{
    Mock *m = ctx;
    assert(address < Bar);
    if (address == WcnR1MhiCtrl && m->reset_requested) {
        ++m->reset_reads;
        if (m->reset_reads == m->reset_clear_at) m->regs[address / 4] &= ~(uint32_t)WcnR3MhiReset;
        if (m->reset_reads == m->syserr_reset_at) m->regs[WcnR1MhiStatus / 4] |= WcnR1MhiSysErr;
    }
    if (address == WcnR1MhiStatus && m->m3_requested && !m->reset_requested) {
        ++m->m3_reads;
        if (m->m3_reads == m->lose_status_at) { *value = 0xFFFFFFFFu; return 0; }
        if (m->m3_reads == m->syserr_at) m->regs[address / 4] |= WcnR1MhiSysErr;
        if (m->m3_reads == m->syserr_event_at) Push(m, 0, 0, 0xffu << 24, 0x20u << 16);
        if (m->m3_reads == m->m3_at) {
            m->regs[address / 4] = (m->regs[address / 4] & ~0xff00u) | 0x500u;
            if (m->m3_event) Push(m, 0, 0, 0x05000000u, 0x20u << 16);   /* state change M3 */
            if (m->ee_after) m->ee = m->ee_after;
        }
    }
    if (address == WcnR1MhiCtrl && m->r4_reset && ++m->r4_reads == m->r4_clear_at) {
        m->regs[address / 4] &= ~(uint32_t)WcnR3MhiReset;
        if (!m->keep_syserr) m->regs[WcnR1MhiStatus / 4] &= ~(uint32_t)WcnR1MhiSysErr;
    }
    assert(m->reads + 1 < 256);
    m->writes_at_read[m->reads + 1] = m->writes;
    m->read_addr[m->reads + 1] = address;
    if (address == WcnR4SocReset && m->pulse_set && !m->pulse_done && m->lose_set_flush) {
        ++m->reads;
        *value = 0xFFFFFFFFu;
        return 0;
    }
    if (address == WcnR4SocReset && m->pulse_done == 1 && m->lose_clear_flush) {
        ++m->reads;
        m->pulse_done = 2;
        *value = 0xFFFFFFFFu;
        return 0;
    }
    *value = ++m->reads == m->lose_read_at ? 0xFFFFFFFFu : m->regs[address / 4];
    return *value != 0xFFFFFFFFu;
}
static int ReadEe(void *ctx, uint32_t *value)
{
    Mock *m = ctx;
    if (m->pulse_done && ++m->ee_reads >= m->pbl_ee_at) m->ee = 0;
    *value = m->ee;
    return 1;
}
static int WriteReg(void *ctx, uint32_t address, uint32_t value)
{
    Mock *m = ctx;
    assert(address < Bar);
    if (Sealed(m)) return 0;
    m->regs[address / 4] = value;
    Log(m, 'W', address, value);
    if (address == WcnR1MhiCtrl && ((value >> 8) & 0xffu) == 5) m->m3_requested = 1;
    if (address == WcnR1MhiCtrl && value == WcnR3MhiReset) {
        m->reset_requested = 1;
        m->bhi[WcnBhiIntVec / 4] = 0x55;            /* "the device clears INTVEC": any value, R3 writes 0 */
    }
    if (address == WcnR1MhiCtrl && value == WcnR3MhiReset && m->pulse_done) m->r4_reset = 1;
    if (address == WcnR4SocReset && (value & WcnR4SocResetV)) m->pulse_set = 1;
    if (address == WcnR4SocReset && !(value & WcnR4SocResetV) && m->pulse_set && !m->pulse_done) {
        m->pulse_done = 1;                          /* the SoC came out of reset: MHI as after power-on */
        m->regs[WcnR1MhiCtrl / 4] = 0;
        m->regs[WcnR1MhiStatus / 4] = m->status_pulse | (m->pulse_syserr ? WcnR1MhiSysErr : 0);
        m->ee = 2;                                  /* still the old EE until the PBL reports */
    }
    return 1;
}
static void Doorbell(void *ctx, uint32_t offset, uint64_t value)
{
    Mock *m = ctx;
    if (Sealed(m)) return;
    m->regs[(offset + 4) / 4] = (uint32_t)(value >> 32);
    m->regs[offset / 4] = (uint32_t)value;
    Log(m, 'D', offset, value);
    if (offset != CmdDb) return;
    /* the command the doorbell published: STOP 20 first, then STOP 21 */
    {
        unsigned which = 0;
        for (unsigned n = 0; n + 1 < m->writes; ++n) which += m->log[n].address == CmdDb;
        if (m->extra_ctrl) Push(m, 0, 0, 0x02000000u, 0x20u << 16);   /* a state change, not ours */
        if (m->syserr_in_stop[which]) Push(m, 0, 0, 0xffu << 24, 0x20u << 16);
        else if (!m->stop_silent[which])
            Push(m, 0, value - WcnMhiTreBytes, (uint32_t)m->stop_code[which] << 24, WcnMhiCmdCompletion << 16);
    }
}
static WcnR1Qmi QmiOff(void *ctx, unsigned timeout_ms, uint16_t *result, uint16_t *error)
{
    Mock *m = ctx;
    assert(timeout_ms == 1000);
    if (m->qmi != WcnR1QmiNotSent && Sealed(m)) {   /* the request never leaves: no answer within 1 s */
        m->now += timeout_ms;
        *result = *error = 0;
        return WcnR1QmiTimeout;
    }
    if (m->qmi != WcnR1QmiNotSent) Log(m, 'D', TxDb, 0x22);
    if (m->qmi == WcnR1QmiTimeout) m->now += timeout_ms;
    if (m->status_syserr_after_qmi) m->regs[WcnR1MhiStatus / 4] |= WcnR1MhiSysErr;
    *result = *error = 0;
    return m->qmi;
}
static void Quiesce(void *ctx) { Log(ctx, 'Q', 0, 0); }
static unsigned foreign;
static WcnResult Poll(void *ctx, unsigned ring, WcnEvent *e)
{
    Mock *m = ctx;
    if (!ring && foreign) {
        --foreign; /* finite stream followed by the real completion: old driver accepts it late */
        m->now += WcnR1StopMs / 2;
        memset(e, 0, sizeof(*e));
        return WcnOk;
    }
    if (m->qr[ring] == m->qn[ring]) return WcnMissing;
    *e = m->q[ring][m->qr[ring]++];
    return WcnOk;
}
static uint64_t Now(void *ctx) { return ((Mock *)ctx)->now; }
static void Wait(void *ctx, unsigned ms) { ((Mock *)ctx)->now += ms; }
static void Data(void *ctx, const WcnEvent *e) { (void)e; ++((Mock *)ctx)->data_calls; }
static int BhiRead(void *ctx, uint32_t offset, uint32_t *value)
{
    Mock *m = ctx;
    assert(offset < sizeof(m->bhi));
    *value = ++m->bhi_reads == m->lose_bhi_at ? 0xFFFFFFFFu : m->bhi[offset / 4];
    return *value != 0xFFFFFFFFu;
}
static int BhiWrite(void *ctx, uint32_t offset, uint32_t value)
{
    Mock *m = ctx;
    assert(offset < sizeof(m->bhi));
    if (Sealed(m)) return 0;
    m->bhi[offset / 4] = value;
    Log(m, 'B', offset, value);
    return 1;
}
static WcnResult Peek(void *ctx, WcnEvent *e)
{
    Mock *m = ctx;
    if (m->pk == m->qn[0]) return WcnMissing;
    *e = m->q[0][m->pk++];
    return WcnOk;
}
/* R4: the window select is logged 'S'; WLAON reads / writes need that window ('W' in the log for a write) */
static int Window(void *ctx, uint32_t selector, uint32_t *readback)
{
    Mock *m = ctx;
    if (Sealed(m)) return 0;
    Log(m, 'S', 0x310c, selector);
    if (m->refuse_window) return 0;
    m->window = selector;
    *readback = selector;
    return 1;
}
static uint32_t *Wlaon(Mock *m, uint32_t address)
{
    assert(m->window == WcnR4WindowSelect);
    assert(address == WcnR4Cookie || address == WcnR4WarmSwEntry);
    return address == WcnR4Cookie ? &m->cookie : &m->warm;
}
static int WRead(void *ctx, uint32_t address, uint32_t *value)
{
    Mock *m = ctx;
    *value = ++m->wreads == m->lose_wread_at ? 0xFFFFFFFFu : *Wlaon(m, address);
    return *value != 0xFFFFFFFFu;
}
static int WWrite(void *ctx, uint32_t address, uint32_t value)
{
    Mock *m = ctx;
    if (Sealed(m)) return 0;
    *Wlaon(m, address) = value;
    Log(m, 'W', address, value);
    return 1;
}

static uint8_t bytes[WCN_HOST_BYTES];
static WcnHost host;

static void Fresh(Mock *m)
{
    WcnMappedBuffer mapping;
    uint64_t command;
    memset(m, 0, sizeof(*m));
    m->regs[WcnR1MhiCtrl / 4] = 0x200;          /* M0 requested, as on the card */
    m->regs[WcnR1MhiStatus / 4] = 0x200;          /* M0 */
    m->ee = 2;                                    /* AMSS */
    m->regs[WcnR4BhieOffset / 4] = WcnR4BhieBase;  /* R4: BHIe at 0x224, as on the card */
    m->regs[(WcnR4BhieBase + WcnR4TxVecDb) / 4] = 0x11;
    m->regs[(WcnR4BhieBase + WcnR4RxVecStatus) / 4] = 0x22;
    m->regs[WcnR4SocReset / 4] = 0x10;            /* other bits of 0x3008 are kept */
    m->cookie = 0xc0;
    m->warm = 0x7;
    m->qmi = WcnR1QmiAnswered;
    m->stop_code[0] = m->stop_code[1] = WcnMhiCcSuccess;
    memset(bytes, 0, sizeof(bytes));
    mapping.cpu = bytes;
    mapping.capacity = sizeof(bytes);
    mapping.device_address = 0x100000;
    assert(WcnHostInit(&host, mapping, 1, 2) == WcnOk);
    assert(WcnHostPrime(&host) == WcnOk);
    assert(WcnIpcrStartCommand(&host, WcnIpcrTx, 0x20000, &command) == WcnOk);
    assert(WcnIpcrStartCommand(&host, WcnIpcrRx, 0x20400, &command) == WcnOk);
}

static const char *Run(Mock *m, WcnR1Result *r)
{
    static const WcnR1Ops ops0 = {0, Read, ReadEe, WriteReg, Doorbell, QmiOff, Quiesce, Poll, Now, Wait, Data, Peek, BhiRead, BhiWrite};
    WcnR1Ops ops = ops0;
    WcnR1Config c = {WakeDb, CmdDb};
    ops.ctx = m;
    return WcnR1Run(&ops, &host, &c, r);
}

static void CheckOrder(void)
{
    Mock m;
    WcnR1Result r;
    const uint8_t *tre;
    Fresh(&m);
    m.extra_ctrl = 1;
    Push(&m, 1, 0x20400, 0x02000010u, (21u << 24) | (0x22u << 16));   /* a late IPCR RX event */
    assert(!strcmp(Run(&m, &r), "Done") && !strcmp(r.step, "AfterStop"));
    /* QMI TX doorbell, quiesce, wake doorbell, 0x3004 = 1, STOP 20, STOP 21: nothing else */
    assert(m.writes == 6);
    assert(m.log[0].kind == 'D' && m.log[0].address == TxDb);
    assert(m.log[1].kind == 'Q');
    assert(m.log[2].kind == 'D' && m.log[2].address == WakeDb && m.log[2].value == 1);
    assert(m.log[3].kind == 'W' && m.log[3].address == WcnR1ForceWake && m.log[3].value == 1);
    assert(m.log[4].kind == 'D' && m.log[4].address == CmdDb && m.log[4].value == 0x100000 + 8192 + 3 * 16);
    assert(m.log[5].kind == 'D' && m.log[5].address == CmdDb && m.log[5].value == 0x100000 + 8192 + 4 * 16);
    assert(r.writes == 4 && r.wake_readback == 1);
    /* TREs: STOP_CHAN (0x11) of channel 20 in slot 2, of 21 in slot 3; START ones untouched */
    tre = bytes + ((0u - 0x100000u) & 4095u) + 8192;
    assert(tre[2 * 16 + 14] == 0x11 && tre[2 * 16 + 15] == 20 && tre[3 * 16 + 14] == 0x11 && tre[3 * 16 + 15] == 21);
    assert(tre[14] == 0x12 && tre[15] == 20 && tre[16 + 14] == 0x12 && tre[16 + 15] == 21);
    assert(r.stop[0].done && r.stop[0].code == 1 && r.stop[0].command == 0x100000 + 8192 + 2 * 16);
    assert(r.stop[1].done && r.stop[1].code == 1 && (r.stop[0].context & 0xff) == 1 && (r.stop[1].context & 0xff) == 1);
    assert(r.other[0] == 2 && r.drained[1] == 1 && r.drained[0] == 0);
    assert(r.raw[1][0].control == ((21u << 24) | (0x22u << 16)));
    assert(m.data_calls == 1);                    /* M7-7: the drained ch21 event goes to the data hook */
    assert(r.regs[WcnR1Before].read && r.regs[WcnR1AfterQmi].read && r.regs[WcnR1AfterStop].read);
    assert(r.qmi == WcnR1QmiAnswered && r.regs[WcnR1AfterStop].mhistatus == 0x200 && r.regs[WcnR1Before].ee == 2);

    /* order is enforced: STOP 21 before STOP 20 is refused, a channel never started is refused */
    Fresh(&m);
    {
        uint64_t command;
        assert(WcnIpcrStopCommand(&host, WcnIpcrRx, &command) == WcnInvalid);
        assert(WcnIpcrStopCommand(&host, WcnIpcrTx, &command) == WcnOk);
        assert(WcnIpcrStopCommand(&host, WcnIpcrTx, &command) == WcnInvalid);
        assert(WcnIpcrStopCommand(&host, WcnIpcrRx, &command) == WcnOk);
        assert(WcnIpcrStopCommand(&host, 22, &command) == WcnInvalid);
    }
}

static void CheckQmi(void)
{
    Mock m;
    WcnR1Result r;
    /* a timeout of WLAN_MODE OFF is an outcome: the sequence goes on */
    Fresh(&m);
    m.qmi = WcnR1QmiTimeout;
    assert(!strcmp(Run(&m, &r), "Done") && r.qmi == WcnR1QmiTimeout && r.qmi_ms == 1000 && m.writes == 6);
    /* not sent (as qwz: logged, power down goes on) */
    Fresh(&m);
    m.qmi = WcnR1QmiNotSent;
    assert(!strcmp(Run(&m, &r), "Done") && m.writes == 5 && m.log[0].kind == 'Q');
    /* SYSERR seen while waiting, or in MHISTATUS after: nothing written after the request */
    Fresh(&m);
    m.qmi = WcnR1QmiSysErr;
    assert(!strcmp(Run(&m, &r), "SysErr") && !strcmp(r.step, "QmiOff") && m.writes == 1);
    Fresh(&m);
    m.qmi = WcnR1QmiRingBad;
    assert(!strcmp(Run(&m, &r), "EventRingBad") && !strcmp(r.step, "QmiOff") && m.writes == 1);
    Fresh(&m);
    m.status_syserr_after_qmi = 1;
    assert(!strcmp(Run(&m, &r), "SysErr") && !strcmp(r.step, "AfterQmi") && m.writes == 1);
}

static void CheckStops(void)
{
    Mock m;
    WcnR1Result r;
    /* 0xFFFFFFFF on the very first read: nothing at all */
    Fresh(&m);
    m.lose_read_at = 1;
    assert(!strcmp(Run(&m, &r), "MmioLost") && !strcmp(r.step, "Before") && m.writes == 0);
    /* SYSERR before: nothing at all */
    Fresh(&m);
    m.regs[WcnR1MhiStatus / 4] = 0xff04;
    assert(!strcmp(Run(&m, &r), "SysErr") && !strcmp(r.step, "Before") && m.writes == 0);
    /* lost on the read after QMI (reads 1-2 before, 3 after) */
    Fresh(&m);
    m.lose_read_at = 3;
    assert(!strcmp(Run(&m, &r), "MmioLost") && !strcmp(r.step, "AfterQmi") && m.writes == 1);
    /* lost on the force wake read back (reads 1-4, 5 = 0x3004): no STOP */
    Fresh(&m);
    m.lose_read_at = 5;
    assert(!strcmp(Run(&m, &r), "MmioLost") && !strcmp(r.step, "ForceWake") && m.writes == 4);
    /* STOP 20 not success: no STOP 21 */
    Fresh(&m);
    m.stop_code[0] = 2;
    assert(!strcmp(Run(&m, &r), "StopFailed") && !strcmp(r.step, "Stop20") && m.writes == 5);
    assert(r.stop[0].done && r.stop[0].code == 2 && !r.stop[1].sent);
    /* STOP 20 never answered: 5 s, no STOP 21 */
    Fresh(&m);
    m.stop_silent[0] = 1;
    assert(!strcmp(Run(&m, &r), "StopTimeout") && m.writes == 5 && r.stop[0].ms >= 5000 && r.stop[0].ms < 5100);
    /* STOP 21 not success / SYSERR while waiting for it */
    Fresh(&m);
    m.stop_code[1] = 4;
    assert(!strcmp(Run(&m, &r), "StopFailed") && !strcmp(r.step, "Stop21") && m.writes == 6);
    Fresh(&m);
    m.syserr_in_stop[1] = 1;
    assert(!strcmp(Run(&m, &r), "SysErr") && !strcmp(r.step, "Stop21") && m.writes == 6 &&
           (r.sys_err.data >> 24) == 0xff);
    /* lost on the last read: the sequence was complete, the stop is reported */
    Fresh(&m);
    m.lose_read_at = 7;
    assert(!strcmp(Run(&m, &r), "MmioLost") && !strcmp(r.step, "AfterStop") && m.writes == 6);
    assert(!strcmp(WcnR1QmiName(WcnR1QmiTimeout), "Timeout") && !strcmp(WcnR1QmiName((WcnR1Qmi)9), "?"));
}

/* M7-7: R1, then R2 only after a Done R1 (as M7R1 in wdi_miniport.c); the R2 cursor starts where R1 left ring 0 */
static const char *RunAll(Mock *m, WcnR1Result *r1, WcnR2Result *r2)
{
    WcnR1Ops ops;
    const char *result = Run(m, r1);
    memset(r2, 0, sizeof(*r2));
    if (strcmp(result, "Done")) return result;
    m->pk = m->qr[0];
    ops = (WcnR1Ops){m, Read, ReadEe, WriteReg, Doorbell, QmiOff, Quiesce, Poll, Now, Wait, Data, Peek, BhiRead, BhiWrite};
    return WcnR2Run(&ops, r2);
}

static void CheckR2(void)
{
    Mock m;
    WcnR1Result r1;
    WcnR2Result r;
    /* success: R1's six, then exactly one write, MHICTRL = 0x500; M3 on the 3rd status read, event raw */
    Fresh(&m);
    m.m3_at = 3;
    m.m3_event = 1;
    assert(!strcmp(RunAll(&m, &r1, &r), "Done") && !strcmp(r.step, "AfterM3"));
    assert(m.writes == 7 && r.writes == 1);
    assert(m.log[6].kind == 'W' && m.log[6].address == WcnR1MhiCtrl && m.log[6].value == 0x500 && r.ctrl_written == 0x500);
    assert(r.polls == 3 && r.ms == 20 && r.status_last == 0x500 && r.after.mhistatus == 0x500 && r.ee_same);
    assert(r.events == 1 && r.raw[0].data == 0x05000000u && r.before.mhistatus == 0x200 && r.before.ee == 2);
    /* the other MHICTRL bits are kept */
    Fresh(&m);
    m.regs[WcnR1MhiCtrl / 4] = 0x201;
    m.m3_at = 1;
    assert(!strcmp(RunAll(&m, &r1, &r), "Done") && r.ctrl_written == 0x501 && r.events == 0);
    /* EE changed: Done, reported */
    Fresh(&m);
    m.m3_at = 1;
    m.ee_after = 7;
    assert(!strcmp(RunAll(&m, &r1, &r), "Done") && !r.ee_same && r.after.ee == 7);
    /* not M0: nothing written by R2 */
    Fresh(&m);
    m.regs[WcnR1MhiStatus / 4] = 0x300;
    assert(!strcmp(RunAll(&m, &r1, &r), "NotM0") && m.writes == 6 && r.writes == 0);
    /* M3 never comes: 1 s (as qwz 100 x 10 ms), the write was the only one */
    Fresh(&m);
    assert(!strcmp(RunAll(&m, &r1, &r), "M3Timeout") && !strcmp(r.step, "WaitM3") && m.writes == 7);
    assert(r.ms >= 1000 && r.ms < 1100 && r.polls == 101 && r.status_last == 0x200);
    /* SYSERR in MHISTATUS / as an event while waiting; 0xFFFFFFFF on a status read */
    Fresh(&m);
    m.syserr_at = 2;
    assert(!strcmp(RunAll(&m, &r1, &r), "SysErr") && !strcmp(r.step, "WaitM3") && m.writes == 7 && r.polls == 2);
    Fresh(&m);
    m.syserr_event_at = 2;
    assert(!strcmp(RunAll(&m, &r1, &r), "SysErr") && m.writes == 7 && (r.sys_err.data >> 24) == 0xff);
    Fresh(&m);
    m.lose_status_at = 2;
    assert(!strcmp(RunAll(&m, &r1, &r), "MmioLost") && !strcmp(r.step, "WaitM3") && m.writes == 7 &&
           r.status_last == 0xFFFFFFFFu);
    /* lost on the first read of R2 (R1 made 7 reads): nothing written */
    Fresh(&m);
    m.lose_read_at = 8;
    assert(!strcmp(RunAll(&m, &r1, &r), "MmioLost") && !strcmp(r.step, "Before") && m.writes == 6);
    /* lost on the read after M3 (R2: reads 8-9 before, 10 the poll, 11 MHICTRL) */
    Fresh(&m);
    m.m3_at = 1;
    m.lose_read_at = 11;
    assert(!strcmp(RunAll(&m, &r1, &r), "MmioLost") && !strcmp(r.step, "AfterM3") && m.writes == 7);
    /* R1 stopped: R2 does not run */
    Fresh(&m);
    m.stop_code[0] = 2;
    m.m3_at = 1;
    assert(!strcmp(RunAll(&m, &r1, &r), "StopFailed") && m.writes == 5 && !r.result && !m.m3_requested);
}

/* M7-8: R1 -> R2 -> R3, R3 only after a Done R2 (as M7R2 in wdi_miniport.c); the cursor goes on from R2 */
static const char *RunAll3(Mock *m, WcnR1Result *r1, WcnR2Result *r2, WcnR3Result *r3)
{
    WcnR1Ops ops;
    const char *result = RunAll(m, r1, r2);
    memset(r3, 0, sizeof(*r3));
    if (strcmp(result, "Done")) return result;
    ops = (WcnR1Ops){m, Read, ReadEe, WriteReg, Doorbell, QmiOff, Quiesce, Poll, Now, Wait, Data, Peek, BhiRead, BhiWrite};
    return WcnR3Run(&ops, r3);
}

static void CheckR3(void)
{
    Mock m;
    WcnR1Result r1;
    WcnR2Result r2;
    WcnR3Result r;
    /* success: R1's 6 + R2's 1 + exactly 2: MHICTRL = 0x2 written whole, then BHI INTVEC = 0 */
    Fresh(&m);
    m.m3_at = 1;
    m.reset_clear_at = 2;
    assert(!strcmp(RunAll3(&m, &r1, &r2, &r), "Done") && !strcmp(r.step, "AfterReset"));
    assert(m.writes == 9 && r.writes == 2 && r.reset_written && r.intvec_written);
    assert(m.log[6].kind == 'W' && m.log[6].value == 0x500);
    assert(m.log[7].kind == 'W' && m.log[7].address == WcnR1MhiCtrl && m.log[7].value == WcnR3MhiReset);
    assert(m.log[8].kind == 'B' && m.log[8].address == WcnBhiIntVec && m.log[8].value == 0);
    assert(r.polls == 2 && r.ms == 10 && r.ctrl_last == 0 && r.before.mhictrl == 0x500 && r.before.mhistatus == 0x500);
    assert(r.after.read && r.after.intvec == 0 && r.after.mhictrl == 0);
    /* cleared on the last read the qwz timeout allows (24 ms: reads at 0, 10, 20, 24) */
    Fresh(&m);
    m.m3_at = 1;
    m.reset_clear_at = 4;
    assert(!strcmp(RunAll3(&m, &r1, &r2, &r), "Done") && r.polls == 4 && r.ms == 24 && m.writes == 9);
    /* never cleared: ResetTimeout at 24 ms, INTVEC not written */
    Fresh(&m);
    m.m3_at = 1;
    assert(!strcmp(RunAll3(&m, &r1, &r2, &r), "ResetTimeout") && !strcmp(r.step, "WaitReset"));
    assert(r.polls == 4 && r.ms == 24 && m.writes == 8 && !r.intvec_written && (r.ctrl_last & WcnR3MhiReset));
    /* SYSERR while waiting: no INTVEC */
    Fresh(&m);
    m.m3_at = 1;
    m.reset_clear_at = 3;
    m.syserr_reset_at = 1;
    assert(!strcmp(RunAll3(&m, &r1, &r2, &r), "SysErr") && !strcmp(r.step, "WaitReset") && m.writes == 8);
    /* 0xFFFFFFFF: on the first R3 read (R1 7 reads, R2 5), on a poll, on BHI before / after */
    Fresh(&m);
    m.m3_at = 1;
    m.lose_read_at = 13;
    assert(!strcmp(RunAll3(&m, &r1, &r2, &r), "MmioLost") && !strcmp(r.step, "Before") && m.writes == 7);
    /* 0.7.0.60: INTVEC 0xFFFFFFFF before RESET (seen on the card in M3) is recorded, R3 goes on; BHI status is a stop */
    Fresh(&m);
    m.m3_at = 1;
    m.reset_clear_at = 1;
    m.lose_bhi_at = 1;
    assert(!strcmp(RunAll3(&m, &r1, &r2, &r), "Done") && m.writes == 9 && !r.before.intvec_read &&
           r.before.intvec == 0xFFFFFFFFu && r.before.read && r.after.intvec_read && r.after.intvec == 0);
    Fresh(&m);
    m.m3_at = 1;
    m.lose_bhi_at = 2;
    assert(!strcmp(RunAll3(&m, &r1, &r2, &r), "MmioLost") && !strcmp(r.step, "Before") && m.writes == 7);
    Fresh(&m);
    m.m3_at = 1;
    m.reset_clear_at = 2;
    m.lose_read_at = 15;
    assert(!strcmp(RunAll3(&m, &r1, &r2, &r), "MmioLost") && !strcmp(r.step, "WaitReset") && m.writes == 8);
    Fresh(&m);
    m.m3_at = 1;
    m.reset_clear_at = 1;
    m.lose_bhi_at = 3;                   /* INTVEC after: recorded */
    assert(!strcmp(RunAll3(&m, &r1, &r2, &r), "Done") && !r.after.intvec_read && m.writes == 9);
    Fresh(&m);
    m.m3_at = 1;
    m.reset_clear_at = 1;
    m.lose_bhi_at = 4;                   /* BHI status after: a stop */
    assert(!strcmp(RunAll3(&m, &r1, &r2, &r), "MmioLost") && !strcmp(r.step, "AfterReset") && m.writes == 9);
    /* R2 not Done: R3 does not run */
    Fresh(&m);
    assert(!strcmp(RunAll3(&m, &r1, &r2, &r), "M3Timeout") && m.writes == 7 && !m.reset_requested && !r.result);
}

/* M7-9: R1 -> R2 -> R3 -> R4, R4 only after a Done R3 (as M7R3 in wdi_miniport.c); M3 at once, RESET clears at once */
static const WcnR4Ref RefZero = {1, 0, 0, 0};
static const char *RunAll4(Mock *m, const WcnR4Ref *ref, WcnR4Result *r4)
{
    WcnR1Result r1;
    WcnR2Result r2;
    WcnR3Result r3;
    WcnR1Ops ops;
    const char *result;
    m->m3_at = 1;
    m->reset_clear_at = 1;
    result = RunAll3(m, &r1, &r2, &r3);
    memset(r4, 0, sizeof(*r4));
    if (strcmp(result, "Done")) return result;
    m->r4_first_read = m->reads + 1;
    ops = (WcnR1Ops){m, Read, ReadEe, WriteReg, Doorbell, QmiOff, Quiesce, Poll, Now, Wait, Data, Peek, BhiRead, BhiWrite,
                     Window, WRead, WWrite};
    return WcnR4Run(&ops, ref, r4);
}

/* the R4 writes after R1-R3 (9): vectors, window, WARM_SW_ENTRY, set, clear (+ MHICTRL RESET, INTVEC on SYSERR) */
static void CheckR4Order(const Mock *m, int syserr)
{
    const Write *w = m->log;
    assert(m->writes == (syserr ? 19u : 17u));
    assert(w[8].kind == 'B' && w[8].address == WcnBhiIntVec);                      /* the last write of R3 */
    assert(w[9].kind == 'W' && w[9].address == 0x260 && w[9].value == 0 && w[9].at - w[8].at == 100);
    assert(w[10].kind == 'W' && w[10].address == 0x268 && w[10].value == 0);
    assert(w[11].kind == 'W' && w[11].address == 0x294 && w[11].value == 0);
    assert(w[12].kind == 'W' && w[12].address == 0x29c && w[12].value == 0);
    assert(w[13].kind == 'S' && w[13].address == 0x310c && w[13].value == 0x4000003fu);
    assert(w[14].kind == 'W' && w[14].address == 0x1f80504 && w[14].value == 0 && w[14].at - w[13].at == 10);
    assert(w[15].kind == 'W' && w[15].address == 0x3008 && w[15].value == 0x11 && w[15].at - w[14].at == 10);
    assert(w[16].kind == 'W' && w[16].address == 0x3008 && w[16].value == 0x10 && w[16].at - w[15].at == 10);
    if (!syserr) return;
    assert(w[17].kind == 'W' && w[17].address == WcnR1MhiCtrl && w[17].value == WcnR3MhiReset && w[17].at - w[16].at == 10);
    assert(w[18].kind == 'B' && w[18].address == WcnBhiIntVec && w[18].value == 0);
}

/* 0xFFFFFFFF on every read of R4 in turn: the two flush reads of 0x3008 are recorded (Done); any other is a stop with
   no write after that read */
static void CheckR4Losses(int syserr)
{
    Mock m;
    WcnR4Result r;
    unsigned first, last, soc = 0, flush[2] = {0, 0};
    Fresh(&m);
    m.pulse_syserr = syserr;
    m.r4_clear_at = 1;
    assert(!strcmp(RunAll4(&m, &RefZero, &r), "Done"));
    first = m.r4_first_read;
    last = m.reads;
    for (unsigned n = first; n <= last; ++n)
        if (m.read_addr[n] == WcnR4SocReset && (++soc == 2 || soc == 3)) flush[soc - 2] = n;
    assert(soc == 4 && flush[0] && flush[1]);
    for (unsigned n = first; n <= last; ++n) {
        Fresh(&m);
        m.pulse_syserr = syserr;
        m.r4_clear_at = 1;
        m.lose_read_at = n;
        if (n == flush[0] || n == flush[1]) {
            assert(!strcmp(RunAll4(&m, &RefZero, &r), "Done"));
            CheckR4Order(&m, syserr);
            assert(r.soc_set_flush == 0xFFFFFFFFu || r.soc_clear_flush == 0xFFFFFFFFu);
            continue;
        }
        assert(!strcmp(RunAll4(&m, &RefZero, &r), "MmioLost"));
        assert(m.writes == m.writes_at_read[n]);
    }
}

static void CheckR4(void)
{
    Mock m;
    WcnR4Result r;
    WcnR4Ref ref;
    /* success, no SYSERR after the pulse: 9 + 8 writes in order, no MHI RESET; PBL at the first poll = reference */
    Fresh(&m);
    assert(!strcmp(RunAll4(&m, &RefZero, &r), "Done") && !strcmp(r.step, "Pbl"));
    CheckR4Order(&m, 0);
    assert(r.writes == 8 && r.bhie_base == 0x224 && r.vec[0] == 0 && r.vec[3] == 0 && r.cookie == 0xc0);
    assert(r.warm_before == 7 && r.warm_after == 0 && m.warm == 0 && r.window_readback == 0x4000003fu);
    assert(r.soc_first == 0x10 && r.soc_set_flush == 0x11 && r.soc_clear_flush == 0x10 && r.soc_after == 0x10);
    assert(!r.syserr_pulse && !r.reset_written && !r.intvec_written && r.pbl_polls == 1 && r.ref_same && r.pbl.ee == 0);
    assert(r.before.mhistatus == 0x500 && r.before.ee == 2);
    /* SYSERR after the pulse: MHI RESET as R3, then INTVEC = 0: 9 + 10 */
    Fresh(&m);
    m.pulse_syserr = 1;
    m.r4_clear_at = 2;
    assert(!strcmp(RunAll4(&m, &RefZero, &r), "Done") && r.writes == 10 && r.syserr_pulse && r.reset_written);
    CheckR4Order(&m, 1);
    assert(r.intvec_written && r.reset_polls == 2 && r.reset_ms == 10 && r.ref_same && r.pbl_polls == 1);
    /* RESET never clears: ResetTimeout at 24 ms, INTVEC not written */
    Fresh(&m);
    m.pulse_syserr = 1;
    assert(!strcmp(RunAll4(&m, &RefZero, &r), "ResetTimeout") && !strcmp(r.step, "WaitReset"));
    assert(m.writes == 18 && r.reset_polls == 4 && r.reset_ms == 24 && !r.intvec_written);
    /* SYSERR stays after the RESET: PBL 1 s, then a stop */
    Fresh(&m);
    m.pulse_syserr = 1;
    m.r4_clear_at = 1;
    m.keep_syserr = 1;
    assert(!strcmp(RunAll4(&m, &RefZero, &r), "SysErr") && !strcmp(r.step, "Pbl") && m.writes == 19);
    assert(r.pbl_polls == 101 && r.pbl_ms == 1000);
    /* EE reaches 0 on the 5th poll: Done at 40 ms */
    Fresh(&m);
    m.pbl_ee_at = 5;
    assert(!strcmp(RunAll4(&m, &RefZero, &r), "Done") && r.pbl_polls == 5 && r.pbl_ms == 40 && m.writes == 17);
    /* EE never 0: PblTimeout after 1 s, nothing more written */
    Fresh(&m);
    m.pbl_ee_at = 1000;
    assert(!strcmp(RunAll4(&m, &RefZero, &r), "PblTimeout") && r.pbl_polls == 101 && r.pbl.ee == 2 && m.writes == 17);
    /* clean, but not the reference (MHISTATUS READY): recorded after 1 s, Done, not a stop */
    Fresh(&m);
    m.status_pulse = 0x101;
    assert(!strcmp(RunAll4(&m, &RefZero, &r), "Done") && !r.ref_same && r.pbl_polls == 101 && m.writes == 17);
    ref = RefZero;
    ref.mhistatus = 0x101;
    Fresh(&m);
    m.status_pulse = 0x101;
    assert(!strcmp(RunAll4(&m, &ref, &r), "Done") && r.ref_same && r.pbl_polls == 1);
    /* no reference (Open read 0xFFFFFFFF): Done after 1 s, ref_same 0 */
    ref.valid = 0;
    Fresh(&m);
    assert(!strcmp(RunAll4(&m, &ref, &r), "Done") && !r.ref_same && r.pbl_polls == 101);
    /* BHIe base not 0x224: a stop before any R4 write */
    Fresh(&m);
    m.regs[WcnR4BhieOffset / 4] = 0x324;
    assert(!strcmp(RunAll4(&m, &RefZero, &r), "BhieBaseWrong") && m.writes == 9 && r.writes == 0);
    /* SYSERR before R4: nothing written */
    Fresh(&m);
    m.m3_at = 1;
    {
        WcnR1Result r1;
        WcnR2Result r2;
        WcnR3Result r3;
        WcnR1Ops ops;
        m.reset_clear_at = 1;
        assert(!strcmp(RunAll3(&m, &r1, &r2, &r3), "Done"));
        m.regs[WcnR1MhiStatus / 4] |= WcnR1MhiSysErr;
        ops = (WcnR1Ops){&m, Read, ReadEe, WriteReg, Doorbell, QmiOff, Quiesce, Poll, Now, Wait, Data, Peek, BhiRead,
                         BhiWrite, Window, WRead, WWrite};
        assert(!strcmp(WcnR4Run(&ops, &RefZero, &r), "SysErr") && !strcmp(r.step, "Before") && m.writes == 9);
    }
    /* the window refused or wrong: a stop, WARM_SW_ENTRY / 0x3008 not written */
    Fresh(&m);
    m.refuse_window = 1;
    assert(!strcmp(RunAll4(&m, &RefZero, &r), "WindowBad") && m.writes == 14 && !m.pulse_set);
    /* 0xFFFFFFFF on the WLAON reads: cookie, WARM before (no write), WARM after (written, then stop) */
    Fresh(&m);
    m.lose_wread_at = 1;
    assert(!strcmp(RunAll4(&m, &RefZero, &r), "MmioLost") && !strcmp(r.step, "Cookie") && m.writes == 14);
    Fresh(&m);
    m.lose_wread_at = 2;
    assert(!strcmp(RunAll4(&m, &RefZero, &r), "MmioLost") && !strcmp(r.step, "WarmSw") && m.writes == 14);
    Fresh(&m);
    m.lose_wread_at = 3;
    assert(!strcmp(RunAll4(&m, &RefZero, &r), "MmioLost") && !strcmp(r.step, "WarmSw") && m.writes == 15 &&
           !m.pulse_set);
    /* the flush reads after set / clear lose (chip in reset): recorded, the clear is still written */
    Fresh(&m);
    m.lose_set_flush = 1;
    assert(!strcmp(RunAll4(&m, &RefZero, &r), "Done") && r.soc_set_flush == 0xFFFFFFFFu && m.writes == 17);
    CheckR4Order(&m, 0);
    Fresh(&m);
    m.lose_clear_flush = 1;
    assert(!strcmp(RunAll4(&m, &RefZero, &r), "Done") && r.soc_clear_flush == 0xFFFFFFFFu && m.writes == 17);
    /* every other read of R4 lost in turn */
    CheckR4Losses(0);
    CheckR4Losses(1);
    /* R3 not Done: R4 does not run */
    Fresh(&m);
    m.reset_clear_at = 0;
    {
        WcnR1Result r1;
        WcnR2Result r2;
        WcnR3Result r3;
        m.m3_at = 1;
        assert(!strcmp(RunAll3(&m, &r1, &r2, &r3), "ResetTimeout") && m.writes == 8 && !m.pulse_set);
    }
}


/* M7-10: WcnStopChip (worker) over the mock, R1-R4 through the same operations as RunAll4, and WcnStopAsk
   (Shutdown / Halt) with a substitute worker */
typedef struct {
    Mock *m;
    const WcnR4Ref *ref;
    int claimed, link, disconnected, disconnects, steps, regs, records;
    WcnStopRecord rec;
    WcnR1Result r1;
    WcnR2Result r2;
    WcnR3Result r3;
    WcnR4Result r4;
} StopMock;
static int SClaim(void *c) { return ((StopMock *)c)->claimed++ == 0; }
static int SLink(void *c) { return ((StopMock *)c)->link; }
static int SDisconnect(void *c)
{
    StopMock *s = c;
    ++s->disconnects;
    return s->disconnected;
}
static void SStep(void *c, unsigned n, WcnStopStep *out)
{
    StopMock *s = c;
    Mock *m = s->m;
    WcnR1Ops ops = {0, Read, ReadEe, WriteReg, Doorbell, QmiOff, Quiesce, Poll, Now, Wait, Data, Peek, BhiRead, BhiWrite,
                    Window, WRead, WWrite};
    WcnR1Config cfg = {WakeDb, CmdDb};
    ops.ctx = m;
    assert(n == (unsigned)++s->steps);           /* R1, R2, R3, R4 in this order, each once */
    switch (n) {
    case 1:
        out->result = WcnR1Run(&ops, &host, &cfg, &s->r1);
        out->step = s->r1.step;
        out->writes = s->r1.writes;
        break;
    case 2:
        m->pk = m->qr[0];                        /* the private cursor of R2 starts where R1 left ring 0 */
        out->result = WcnR2Run(&ops, &s->r2);
        out->step = s->r2.step;
        out->writes = s->r2.writes;
        break;
    case 3:
        out->result = WcnR3Run(&ops, &s->r3);
        out->step = s->r3.step;
        out->writes = s->r3.writes;
        break;
    default:
        m->r4_first_read = m->reads + 1;
        out->result = WcnR4Run(&ops, s->ref, &s->r4);
        out->step = s->r4.step;
        out->writes = s->r4.writes;
        break;
    }
}
static void SRegs(void *c, WcnR1Regs *g)
{
    StopMock *s = c;
    ++s->regs;
    g->read = Read(s->m, WcnR1MhiCtrl, &g->mhictrl) & Read(s->m, WcnR1MhiStatus, &g->mhistatus) & ReadEe(s->m, &g->ee);
}
static void SRecord(void *c, const WcnStopRecord *r)
{
    StopMock *s = c;
    ++s->records;
    s->rec = *r;
}
static WcnStopOps StopOps(StopMock *s)
{
    WcnStopOps o = {0, SClaim, SLink, SDisconnect, SStep, SRegs, SRecord};
    o.ctx = s;
    return o;
}
static void StopFresh(StopMock *s, Mock *m)
{
    memset(s, 0, sizeof(*s));
    Fresh(m);
    m->m3_at = 1;                                /* as RunAll4: M3 at once, RESET clears at once */
    m->reset_clear_at = 1;
    s->m = m;
    s->ref = &RefZero;
    s->link = s->disconnected = 1;
}
/* card writes in the log (Q, the host quiescing flag, is not one) */
static unsigned CardWrites(const Mock *m)
{
    unsigned n = 0;
    for (unsigned i = 0; i < m->writes; ++i) n += m->log[i].kind != 'Q';
    return n;
}

typedef struct {
    StopMock *s;
    int ready, serve, requests, waits, seals, stops, notes;
    unsigned wait_ms, writes_at_stop;
    WcnStopSource source;
    const char *note, *worker;
} AskMock;
static int ARequest(void *c, WcnStopSource source)
{
    AskMock *k = c;
    ++k->requests;
    k->source = source;
    return k->ready;
}
static int AWait(void *c, unsigned ms)
{
    AskMock *k = c;
    ++k->waits;
    k->wait_ms = ms;
    if (k->serve < 0) return -1;
    if (k->serve) {                              /* the worker answers within the wait */
        WcnStopOps o = StopOps(k->s);
        k->worker = WcnStopChip(&o, k->source, &k->s->rec);
        return 1;
    }
    k->s->m->now += ms;                          /* no answer: 30 s pass */
    return 0;
}
static void ASeal(void *c)
{
    AskMock *k = c;
    ++k->seals;
    k->s->m->sealed = 1;
}
static void AStop(void *c)
{
    AskMock *k = c;
    ++k->stops;
    k->writes_at_stop = k->s->m->writes;
}
static void ANote(void *c, WcnStopSource source, const char *result)
{
    AskMock *k = c;
    (void)source;
    ++k->notes;
    k->note = result;
}
static WcnStopCaller AskOps(AskMock *k)
{
    WcnStopCaller c = {0, ARequest, AWait, ASeal, AStop, ANote};
    c.ctx = k;
    return c;
}

static void CheckStopChip(void)
{
    Mock m;
    StopMock s;
    WcnStopOps o;
    WcnStopRecord r;
    unsigned writes;
    /* link up, disconnect done: R1 -> R4 exactly as 0.7.0.61 (17 writes in order), recorded once */
    StopFresh(&s, &m);
    o = StopOps(&s);
    assert(!strcmp(WcnStopChip(&o, WcnStopShutdown, &r), "Done") && !strcmp(r.step, "Pbl"));
    CheckR4Order(&m, 0);
    assert(s.steps == 4 && s.disconnects == 1 && s.regs == 2 && s.records == 1 && r.stage == 4);
    assert(r.source == WcnStopShutdown && r.link && r.disconnected && r.writes == 4 + 1 + 2 + 8);
    assert(r.before.read && r.before.ee == 2 && r.before.mhistatus == 0x200);
    assert(r.after.read && r.after.ee == 0 && r.after.mhistatus == 0 && r.after.mhictrl == 0);
    assert(s.rec.result == r.result && s.rec.writes == r.writes);
    /* repeat (Halt after Shutdown, a second request): nothing read, written or recorded */
    writes = m.writes;
    assert(!strcmp(WcnStopChip(&o, WcnStopHalt, &r), "Repeat") && r.source == WcnStopHalt);
    assert(m.writes == writes && s.steps == 4 && s.regs == 2 && s.records == 1 && s.disconnects == 1);
    /* SYSERR after the pulse: the 0.7.0.61 order with the MHI RESET (19 writes) */
    StopFresh(&s, &m);
    m.pulse_syserr = 1;
    m.r4_clear_at = 2;
    o = StopOps(&s);
    assert(!strcmp(WcnStopChip(&o, WcnStopHalt, &r), "Done") && r.writes == 4 + 1 + 2 + 10 && r.source == WcnStopHalt);
    CheckR4Order(&m, 1);
    /* no link: no M7Disconnect, R1 at once */
    StopFresh(&s, &m);
    s.link = 0;
    o = StopOps(&s);
    assert(!strcmp(WcnStopChip(&o, WcnStopShutdown, &r), "Done") && s.disconnects == 0 && !r.link && m.writes == 17);
    /* link up, M7Disconnect aborted or not done: no R1-R4, nothing read or written, recorded */
    StopFresh(&s, &m);
    s.disconnected = 0;
    o = StopOps(&s);
    assert(!strcmp(WcnStopChip(&o, WcnStopShutdown, &r), "NoDisconnect") && !strcmp(r.step, ""));
    assert(m.writes == 0 && m.reads == 0 && s.steps == 0 && s.regs == 0 && s.records == 1 && r.stage == 0);
    /* each R stage only after a Done one: R2 NotM0 ends it (R1's 6), R3 ResetTimeout (8), R1 SysErr (no M3) */
    StopFresh(&s, &m);
    m.regs[WcnR1MhiStatus / 4] = 0x300;
    o = StopOps(&s);
    assert(!strcmp(WcnStopChip(&o, WcnStopShutdown, &r), "NotM0") && s.steps == 2 && r.stage == 2 && m.writes == 6);
    assert(s.records == 1 && s.regs == 2);
    StopFresh(&s, &m);
    m.reset_clear_at = 0;
    o = StopOps(&s);
    assert(!strcmp(WcnStopChip(&o, WcnStopShutdown, &r), "ResetTimeout") && s.steps == 3 && m.writes == 8 && !m.pulse_set);
    StopFresh(&s, &m);
    m.status_syserr_after_qmi = 1;
    o = StopOps(&s);
    assert(strcmp(WcnStopChip(&o, WcnStopShutdown, &r), "Done") && s.steps == 1 && r.stage == 1 && !m.m3_requested);
}

static void CheckStopAsk(void)
{
    Mock m;
    StopMock s;
    AskMock k;
    WcnStopCaller c;
    /* BugCheck: nothing at all, at any IRQL */
    StopFresh(&s, &m);
    memset(&k, 0, sizeof(k));
    k.s = &s;
    k.ready = k.serve = 1;
    c = AskOps(&k);
    assert(!strcmp(WcnStopAsk(&c, WcnStopShutdown, 1, 0), "BugCheck"));
    assert(!strcmp(WcnStopAsk(&c, WcnStopShutdown, 1, 1), "BugCheck"));
    assert(!k.requests && !k.waits && !k.seals && !k.stops && !k.notes && m.writes == 0 && s.claimed == 0);
    /* above PASSIVE: no request, no wait, stopping only */
    assert(!strcmp(WcnStopAsk(&c, WcnStopShutdown, 0, 0), "NotPassive"));
    assert(!k.requests && !k.waits && !k.seals && k.stops == 1 && !k.notes && m.writes == 0 && s.claimed == 0);
    /* served: the worker runs R1-R4 within the wait (30 s), stopping only after it */
    memset(&k, 0, sizeof(k));
    k.s = &s;
    k.ready = k.serve = 1;
    c = AskOps(&k);
    assert(!strcmp(WcnStopAsk(&c, WcnStopShutdown, 0, 1), "Answered") && !strcmp(k.worker, "Done"));
    assert(k.wait_ms == WcnStopWaitMs && k.source == WcnStopShutdown && k.requests == 1 && !k.seals);
    assert(k.stops == 1 && k.writes_at_stop == 17 && k.notes == 1 && !strcmp(k.note, "Answered"));
    CheckR4Order(&m, 0);
    /* Halt after that: the worker answers Repeat, nothing written */
    k.serve = 1;
    assert(!strcmp(WcnStopAsk(&c, WcnStopHalt, 0, 1), "Answered") && !strcmp(k.worker, "Repeat") && m.writes == 17);
    /* no worker that can serve (before the window, or it ended): stopping, noted, nothing written */
    StopFresh(&s, &m);
    memset(&k, 0, sizeof(k));
    k.s = &s;
    c = AskOps(&k);
    assert(!strcmp(WcnStopAsk(&c, WcnStopHalt, 0, 1), "NoContext") && !k.waits && k.stops == 1 && m.writes == 0);
    /* no answer within 30 s: the gate is sealed before stopping; a worker that goes on writes nothing */
    StopFresh(&s, &m);
    memset(&k, 0, sizeof(k));
    k.s = &s;
    k.ready = 1;
    c = AskOps(&k);
    assert(!strcmp(WcnStopAsk(&c, WcnStopShutdown, 0, 1), "Timeout") && k.seals == 1 && k.stops == 1);
    assert(k.wait_ms == 30000 && m.now == 30000 && k.notes == 1 && !strcmp(k.note, "Timeout"));
    {
        WcnStopOps o = StopOps(&s);
        WcnStopRecord r;
        assert(strcmp(WcnStopChip(&o, WcnStopShutdown, &r), "Done") && CardWrites(&m) == 0 && m.blocked > 0);
    }
    /* the 30 s run out in the middle (here during the 100 ms pause of R4): no write from that moment on */
    for (unsigned cut = 1; cut <= 2; ++cut) {
        WcnStopOps o;
        WcnStopRecord r;
        uint64_t at;
        StopFresh(&s, &m);
        o = StopOps(&s);
        assert(!strcmp(WcnStopChip(&o, WcnStopShutdown, &r), "Done"));
        at = m.log[8].at + 40 * cut;             /* after R3's INTVEC, before the first R4 vector (+100 ms) */
        StopFresh(&s, &m);
        m.seal_at = at;
        o = StopOps(&s);
        assert(!strcmp(WcnStopChip(&o, WcnStopShutdown, &r), "Refused") && !strcmp(r.step, "Vector"));
        assert(m.writes == 9 && m.blocked == 1);
        for (unsigned i = 0; i < m.writes; ++i) assert(m.log[i].at < at);
    }
}

/* 0.7.0.63: StopOnShutdown. 0: Shutdown sets stopping only, no request, wait, seal or note, nothing read or written
   (the worker is never asked); 1 (and no value): as 0.7.0.62 */
static void CheckShutdownParam(void)
{
    Mock m;
    StopMock s;
    AskMock k;
    WcnStopCaller c;
    assert(WcnStopParam(0, 0) == 1 && WcnStopParam(0, 7) == 1);   /* no value -> 1 */
    assert(WcnStopParam(1, 0) == 0 && WcnStopParam(1, 1) == 1 && WcnStopParam(1, 2) == 1);
    for (int bugcheck = 0; bugcheck <= 1; ++bugcheck) {
        for (int passive = 0; passive <= 1; ++passive) {
            StopFresh(&s, &m);
            memset(&k, 0, sizeof(k));
            k.s = &s;
            k.ready = k.serve = 1;
            c = AskOps(&k);
            assert(!strcmp(WcnShutdownAsk(&c, 0, bugcheck, passive), "Off"));
            assert(k.stops == 1 && !k.requests && !k.waits && !k.seals && !k.notes && !k.worker);
            assert(m.writes == 0 && m.reads == 0 && s.claimed == 0 && s.steps == 0 && s.records == 0);
        }
    }
    /* 1: what WcnStopAsk gives, step for step (served: R1-R4, 17 writes; BugCheck; NotPassive; Timeout) */
    StopFresh(&s, &m);
    memset(&k, 0, sizeof(k));
    k.s = &s;
    k.ready = k.serve = 1;
    c = AskOps(&k);
    assert(!strcmp(WcnShutdownAsk(&c, 1, 0, 1), "Answered") && !strcmp(k.worker, "Done"));
    assert(k.source == WcnStopShutdown && k.requests == 1 && k.stops == 1 && k.writes_at_stop == 17 && k.notes == 1);
    CheckR4Order(&m, 0);
    StopFresh(&s, &m);
    memset(&k, 0, sizeof(k));
    k.s = &s;
    k.ready = k.serve = 1;
    c = AskOps(&k);
    assert(!strcmp(WcnShutdownAsk(&c, 1, 1, 1), "BugCheck") && !k.stops && !k.requests && m.writes == 0);
    assert(!strcmp(WcnShutdownAsk(&c, 1, 0, 0), "NotPassive") && k.stops == 1 && !k.requests && m.writes == 0);
    StopFresh(&s, &m);
    memset(&k, 0, sizeof(k));
    k.s = &s;
    k.ready = 1;
    c = AskOps(&k);
    assert(!strcmp(WcnShutdownAsk(&c, 1, 0, 1), "Timeout") && k.seals == 1 && k.stops == 1 && k.wait_ms == 30000);
}

int main(void)
{
    {
        Mock m;
        WcnR1Result r;
        StopMock s;
        AskMock k = {0};
        WcnStopCaller c;
        int errors = 0;
        Fresh(&m);
        foreign = 3;
        if (strcmp(Run(&m, &r), "StopTimeout") || r.stop[0].ms != WcnR1StopMs || r.stop[1].sent) {
            puts("FAIL foreign events past deadline");
            ++errors;
        }
        foreign = 0;
        StopFresh(&s, &m);
        k.s = &s;
        k.ready = 1;
        k.serve = -1;
        c = AskOps(&k);
        if (strcmp(WcnStopAsk(&c, WcnStopHalt, 0, 1), "NotServed")) {
            puts("FAIL NotServed classified as Answered");
            ++errors;
        }
        if (errors) return 1;
#ifndef H1_BASELINE
        for (int request = 0; request <= 1; ++request) {
            assert(WcnStopPlan(0, 0, request, 0, 0) == WcnStopUnavailable);
            assert(WcnStopPlan(1, 0, request, 0, 0) == (request ? WcnStopExecute : WcnStopUnavailable));
            assert(WcnStopPlan(1, 1, request, 0, 0) == (request ? WcnStopExecute : WcnStopPark));
            assert(WcnStopPlan(1, 1, request, 1, 0) == WcnStopDisconnect);
            assert(WcnStopPlan(1, 1, request, 1, 1) == (request ? WcnStopExecute : WcnStopPark));
            assert(WcnStopPlan(0, 1, request, 1, 0) == WcnStopUnavailable);
        }
#endif
    }
    CheckOrder();
    CheckQmi();
    CheckStops();
    CheckR2();
    CheckR3();
    CheckR4();
    CheckStopChip();   /* M7-10 */
    CheckStopAsk();
    CheckShutdownParam();   /* 0.7.0.63 */
    puts("r1: PASS");
    return 0;
}

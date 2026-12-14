#include "d5b_r1.h"
#include "boot_protocol.h"
#include <string.h>

/* M7-6, D5b R1: the order of qwz_pci_power_down (qwz-if_qwz_pci.c 2393-2399) after qwz_qmi_firmware_stop
   (qwz.c 9366-9374), without what R1 leaves out (ASPM, M3, MSI, MHI RESET). Model test: tests/r1.c. */

static const char *End(WcnR1Result *r, const char *step, const char *result)
{
    r->step = step;
    r->result = result;
    return result;
}

static const char *Check(const WcnR1Ops *o, WcnR1Result *r, WcnR1Point p, const char *step)
{
    WcnR1Regs *g = &r->regs[p];
    g->read = o->read(o->ctx, WcnR1MhiCtrl, &g->mhictrl) && o->read(o->ctx, WcnR1MhiStatus, &g->mhistatus) &&
              o->read_ee(o->ctx, &g->ee);
    if (!g->read) return End(r, step, "MmioLost");
    if (g->mhistatus & WcnR1MhiSysErr) return End(r, step, "SysErr");
    return NULL;
}

static void Other(WcnR1Result *r, unsigned ring, const WcnEvent *e, unsigned *count)
{
    unsigned n = r->other[ring] + r->drained[ring];
    if (n < WcnR1RawEvents) r->raw[ring][n] = *e;
    ++*count;
}

static const char *StopChannel(const WcnR1Ops *o, WcnHost *h, const WcnR1Config *c, WcnR1Result *r, unsigned i)
{
    WcnR1Stop *s = &r->stop[i];
    const char *step = i ? "Stop21" : "Stop20";
    uint64_t start;
    s->context = WcnIpcrChannelState(h, WcnIpcrTx + i);
    if (WcnIpcrStopCommand(h, WcnIpcrTx + i, &s->command) != WcnOk) return End(r, step, "StopNotBuilt");
    ++r->writes;
    o->doorbell(o->ctx, c->command_db, s->command + WcnMhiTreBytes);
    s->sent = 1;
    start = o->now_ms(o->ctx);
    for (;;) {
        WcnEvent e;
        WcnResult polled = o->poll(o->ctx, 0, &e);
        uint64_t now = o->now_ms(o->ctx);
        s->ms = (uint32_t)(now - start);
        if (now - start >= WcnR1StopMs) return End(r, step, "StopTimeout");
        if (polled == WcnOk) {
            if (WcnMhiControlEventIsSysErr(&e)) {
                r->sys_err = e;
                return End(r, step, "SysErr");
            }
            if (((e.control >> 16) & 0xffu) == WcnMhiCmdCompletion && e.pointer == s->command) {
                s->done = 1;
                s->completion = e;
                s->code = e.data >> 24;
                return s->code == WcnMhiCcSuccess ? NULL : End(r, step, "StopFailed");
            }
            Other(r, 0, &e, &r->other[0]);
            continue;
        }
        if (polled != WcnMissing) return End(r, step, "EventRingBad");
        o->wait_ms(o->ctx, WcnR1PollMs);
    }
}

const char *WcnR1Run(const WcnR1Ops *o, WcnHost *h, const WcnR1Config *c, WcnR1Result *r)
{
    const char *stop;
    uint64_t start;
    if (!r) return "BadInput";
    memset(r, 0, sizeof(*r));
    if (!o || !h || !c || !o->read || !o->read_ee || !o->write || !o->doorbell || !o->qmi_off || !o->quiesce ||
        !o->poll || !o->now_ms || !o->wait_ms) return End(r, "Input", "BadInput");
    if ((stop = Check(o, r, WcnR1Before, "Before")) != NULL) return stop;

    /* 1. WLAN_MODE OFF; qwz returns 0 on its timeout and goes on even when the request failed */
    start = o->now_ms(o->ctx);
    r->qmi = o->qmi_off(o->ctx, WcnR1QmiMs, &r->qmi_result, &r->qmi_error);
    r->qmi_ms = (uint32_t)(o->now_ms(o->ctx) - start);
    if (r->qmi == WcnR1QmiSysErr) return End(r, "QmiOff", "SysErr");
    if (r->qmi == WcnR1QmiRingBad) return End(r, "QmiOff", "EventRingBad");
    if ((stop = Check(o, r, WcnR1AfterQmi, "AfterQmi")) != NULL) return stop;

    /* 3. CE interrupts off: the worker is the only consumer, ISR and DPC stop queueing */
    o->quiesce(o->ctx);

    /* 4. force wake, as CeWake: device wake doorbell, 0x3004 = 1, read back, 5 ms */
    ++r->writes;
    o->doorbell(o->ctx, c->wake_db, 1);
    ++r->writes;
    if (!o->write(o->ctx, WcnR1ForceWake, 1) || !o->read(o->ctx, WcnR1ForceWake, &r->wake_readback))
        return End(r, "ForceWake", "MmioLost");
    o->wait_ms(o->ctx, WcnR1WakeMs);

    /* 5. STOP 20, STOP 21, then both event rings read out (qwz_mhi_flush_mhi_event_rings) */
    for (unsigned i = 0; i < 2; ++i)
        if ((stop = StopChannel(o, h, c, r, i)) != NULL) return stop;
    for (unsigned ring = 0; ring < 2; ++ring) {
        for (unsigned n = 0; n < WcnR1DrainMax; ++n) {
            WcnEvent e;
            WcnResult polled = o->poll(o->ctx, ring, &e);
            if (polled == WcnMissing) break;
            if (polled != WcnOk) return End(r, "Drain", "EventRingBad");
            if (ring == 0 && WcnMhiControlEventIsSysErr(&e)) {
                r->sys_err = e;
                return End(r, "Drain", "SysErr");
            }
            if (ring == 1 && o->data) o->data(o->ctx, &e);   /* M7-7: the IPCR packet behind it is logged */
            Other(r, ring, &e, &r->drained[ring]);
        }
    }
    if ((stop = Check(o, r, WcnR1AfterStop, "AfterStop")) != NULL) return stop;
    return End(r, "AfterStop", "Done");
}

/* M7-7, D5b R2: qwz_pci_power_down 2407-2422 (state read, qwz_mhi_set_state M3, 100 x 10 ms for M3). One write;
   every MHISTATUS read can end it (0xFFFFFFFF, SYSERR), and so can a SYSERR event on the control ring. */
static const char *End2(WcnR2Result *r, const char *step, const char *result)
{
    r->step = step;
    r->result = result;
    return result;
}

static const char *Regs2(const WcnR1Ops *o, WcnR1Regs *g)
{
    g->read = o->read(o->ctx, WcnR1MhiCtrl, &g->mhictrl) && o->read(o->ctx, WcnR1MhiStatus, &g->mhistatus) &&
              o->read_ee(o->ctx, &g->ee);
    if (!g->read) return "MmioLost";
    if (g->mhistatus & WcnR1MhiSysErr) return "SysErr";
    return NULL;
}

/* control events that arrived on the cursor since the last look: kept raw, SYSERR ends R2 */
static const char *Events2(const WcnR1Ops *o, WcnR2Result *r)
{
    WcnEvent e;
    for (unsigned n = 0; n < WcnMhiMaxEventSlots; ++n) {
        WcnResult peeked = o->peek(o->ctx, &e);
        if (peeked == WcnMissing) return NULL;
        if (peeked != WcnOk) return "EventRingBad";
        if (r->events < WcnR2RawEvents) r->raw[r->events] = e;
        ++r->events;
        if (WcnMhiControlEventIsSysErr(&e)) {
            r->sys_err = e;
            return "SysErr";
        }
    }
    return NULL;
}

const char *WcnR2Run(const WcnR1Ops *o, WcnR2Result *r)
{
    const char *stop;
    uint64_t start;
    if (!r) return "BadInput";
    memset(r, 0, sizeof(*r));
    if (!o || !o->read || !o->read_ee || !o->write || !o->peek || !o->now_ms || !o->wait_ms)
        return End2(r, "Input", "BadInput");
    if ((stop = Regs2(o, &r->before)) != NULL) return End2(r, "Before", stop);
    r->status_last = r->before.mhistatus;
    if ((stop = Events2(o, r)) != NULL) return End2(r, "Before", stop);
    if (((r->before.mhistatus & WcnR2StateMask) >> WcnR2StateShift) != WcnR2StateM0) return End2(r, "Before", "NotM0");

    /* qwz_mhi_set_state: the state field of MHICTRL replaced, the rest of the register kept */
    r->ctrl_written = (r->before.mhictrl & ~(uint32_t)WcnR2StateMask) |
                      (((uint32_t)WcnR2StateM3 << WcnR2StateShift) & WcnR2StateMask);
    ++r->writes;
    if (!o->write(o->ctx, WcnR1MhiCtrl, r->ctrl_written)) return End2(r, "SetM3", "MmioLost");
    start = o->now_ms(o->ctx);
    for (;;) {
        uint32_t status;
        uint64_t now;
        ++r->polls;
        if (!o->read(o->ctx, WcnR1MhiStatus, &status)) {
            r->status_last = status;
            return End2(r, "WaitM3", "MmioLost");
        }
        r->status_last = status;
        now = o->now_ms(o->ctx);
        r->ms = (uint32_t)(now - start);
        if (status & WcnR1MhiSysErr) return End2(r, "WaitM3", "SysErr");
        if ((stop = Events2(o, r)) != NULL) return End2(r, "WaitM3", stop);
        if (((status & WcnR2StateMask) >> WcnR2StateShift) == WcnR2StateM3) break;
        if (now - start >= WcnR2M3Ms) return End2(r, "WaitM3", "M3Timeout");
        o->wait_ms(o->ctx, WcnR2PollMs);
    }
    if ((stop = Regs2(o, &r->after)) != NULL) return End2(r, "AfterM3", stop);
    if ((stop = Events2(o, r)) != NULL) return End2(r, "AfterM3", stop);
    r->ee_same = r->after.ee == r->before.ee;
    return End2(r, "AfterM3", "Done");
}

/* M7-8, D5b R3: qwz_mhi_reset_device(force) after the M3 of R2 (qwz 2426 -> 2975-3011 -> 3138-3158). Two writes:
   MHICTRL = RESET (the whole register, as qwz_pcic_write32(MHI_CTRL, MHI_CTRL_RESET_MASK)), then, once the device
   has cleared the bit, BHI INTVEC = 0 (BHI base + MHI_BHI_INTVEC). Every read can end it (0xFFFFFFFF, SYSERR), so
   can a SYSERR control event; nothing is written after a stop. Register values are recorded, not predicted. */
static const char *End3(WcnR3Result *r, const char *step, const char *result)
{
    r->step = step;
    r->result = result;
    return result;
}

static const char *Regs3(const WcnR1Ops *o, WcnR3Regs *g)
{
    g->read = o->read(o->ctx, WcnR1MhiCtrl, &g->mhictrl) && o->read(o->ctx, WcnR1MhiStatus, &g->mhistatus) &&
              o->read_ee(o->ctx, &g->ee);
    if (!g->read) return "MmioLost";
    /* reviewer, after 0.7.0.59: INTVEC read 0xFFFFFFFF in M3 while MHICTRL / MHISTATUS / EE read fine - recorded, no stop */
    g->intvec_read = o->bhi_read(o->ctx, WcnBhiIntVec, &g->intvec);
    g->read = o->bhi_read(o->ctx, WcnBhiStatus, &g->bhi_status);
    if (!g->read) return "MmioLost";
    if (g->mhistatus & WcnR1MhiSysErr) return "SysErr";
    return NULL;
}

static const char *Events3(const WcnR1Ops *o, WcnR3Result *r)
{
    WcnEvent e;
    for (unsigned n = 0; n < WcnMhiMaxEventSlots; ++n) {
        WcnResult peeked = o->peek(o->ctx, &e);
        if (peeked == WcnMissing) return NULL;
        if (peeked != WcnOk) return "EventRingBad";
        if (r->events < WcnR3RawEvents) r->raw[r->events] = e;
        ++r->events;
        if (WcnMhiControlEventIsSysErr(&e)) {
            r->sys_err = e;
            return "SysErr";
        }
    }
    return NULL;
}

const char *WcnR3Run(const WcnR1Ops *o, WcnR3Result *r)
{
    const char *stop;
    uint64_t start;
    if (!r) return "BadInput";
    memset(r, 0, sizeof(*r));
    if (!o || !o->read || !o->read_ee || !o->write || !o->peek || !o->bhi_read || !o->bhi_write || !o->now_ms ||
        !o->wait_ms) return End3(r, "Input", "BadInput");
    if ((stop = Regs3(o, &r->before)) != NULL) return End3(r, "Before", stop);
    if ((stop = Events3(o, r)) != NULL) return End3(r, "Before", stop);

    ++r->writes;
    r->reset_written = 1;
    if (!o->write(o->ctx, WcnR1MhiCtrl, WcnR3MhiReset)) return End3(r, "Reset", "MmioLost");
    start = o->now_ms(o->ctx);
    for (;;) {
        uint64_t now;
        ++r->polls;
        if (!o->read(o->ctx, WcnR1MhiCtrl, &r->ctrl_last)) return End3(r, "WaitReset", "MmioLost");
        if (!o->read(o->ctx, WcnR1MhiStatus, &r->status_last)) return End3(r, "WaitReset", "MmioLost");
        now = o->now_ms(o->ctx);
        r->ms = (uint32_t)(now - start);
        if (r->status_last & WcnR1MhiSysErr) return End3(r, "WaitReset", "SysErr");
        if ((stop = Events3(o, r)) != NULL) return End3(r, "WaitReset", stop);
        if (!(r->ctrl_last & WcnR3MhiReset)) break;
        if (now - start >= WcnR3ResetMs) return End3(r, "WaitReset", "ResetTimeout");
        o->wait_ms(o->ctx, (unsigned)(WcnR3ResetMs - (now - start) < WcnR3PollMs ? WcnR3ResetMs - (now - start)
                                                                                    : WcnR3PollMs));
    }

    /* the device clears BHI INTVEC on reset: written 0 again, as qwz */
    ++r->writes;
    r->intvec_written = 1;
    if (!o->bhi_write(o->ctx, WcnBhiIntVec, 0)) return End3(r, "IntVec", "MmioLost");
    if ((stop = Regs3(o, &r->after)) != NULL) return End3(r, "AfterReset", stop);
    if ((stop = Events3(o, r)) != NULL) return End3(r, "AfterReset", stop);
    return End3(r, "AfterReset", "Done");
}

/* M7-9, D5b R4: qwz_pci_sw_reset(sc, false) (qwz 2018-2033) after the forced MHI RESET of R3, with the answers of
   the reviewer (build/m7-9-check.md): 100 ms first; BHIe base from MHI 0x2C, not 0x224 - a stop before any write;
   each vector write is read back; one window select for both WLAON registers, not restored after the pulse;
   0x3008: set = first read | V, clear = first read & ~V, the read after each of them only flushes (0xFFFFFFFF there is
   recorded, the clear is written always); the 0xFFFFFFFF rule is back with the read 10 ms after the clear;
   MHI RESET (as R3) only when MHISTATUS says SYSERR (qwz_mhi_reset_device(sc, 0)); then the PBL check of FreeBSD:
   every 10 ms for at most 1 s, EE 0, SYSERR 0, RESET 0 is Done, equal to the Open reference or not (recorded).
   Control events are recorded, not a stop (after a SoC reset a SYSERR event is expected). Any other read of
   0xFFFFFFFF, or a refused write, ends it: nothing is written after a stop. */
static const char *End4(WcnR4Result *r, const char *step, const char *result)
{
    r->step = step;
    r->result = result;
    return result;
}

static void Events4(const WcnR1Ops *o, WcnR4Result *r)
{
    WcnEvent e;
    for (unsigned n = 0; n < WcnMhiMaxEventSlots && o->peek(o->ctx, &e) == WcnOk; ++n) {
        if (r->events < WcnR4RawEvents) r->raw[r->events] = e;
        ++r->events;
    }
}

static int Regs4(const WcnR1Ops *o, WcnR1Regs *g)
{
    g->read = o->read(o->ctx, WcnR1MhiCtrl, &g->mhictrl) && o->read(o->ctx, WcnR1MhiStatus, &g->mhistatus) &&
              o->read_ee(o->ctx, &g->ee);
    return g->read;
}

static int RefSame(const WcnR4Ref *ref, const WcnR1Regs *g)
{
    return ref && ref->valid && g->mhictrl == ref->mhictrl && g->mhistatus == ref->mhistatus && g->ee == ref->ee;
}

const char *WcnR4Run(const WcnR1Ops *o, const WcnR4Ref *ref, WcnR4Result *r)
{
    static const uint32_t vectors[4] = {WcnR4TxVecDb, WcnR4TxVecStatus, WcnR4RxVecDb, WcnR4RxVecStatus};
    uint64_t start;
    if (!r) return "BadInput";
    memset(r, 0, sizeof(*r));
    if (!o || !o->read || !o->read_ee || !o->write || !o->peek || !o->bhi_write || !o->now_ms || !o->wait_ms ||
        !o->window || !o->wread || !o->wwrite) return End4(r, "Input", "BadInput");
    if (!Regs4(o, &r->before)) return End4(r, "Before", "MmioLost");
    if (r->before.mhistatus & WcnR1MhiSysErr) return End4(r, "Before", "SysErr");
    Events4(o, r);
    if (!o->read(o->ctx, WcnR4BhieOffset, &r->bhie_base)) return End4(r, "BhieBase", "MmioLost");
    if (r->bhie_base != WcnR4BhieBase) return End4(r, "BhieBase", "BhieBaseWrong");

    o->wait_ms(o->ctx, WcnR4PauseMs);                       /* qwz 2020: the pause comes first */
    for (unsigned i = 0; i < 4; ++i) {                      /* qwz_mhi_clear_vector: TX db, TX status, RX db, RX status */
        ++r->writes;
        if (!o->write(o->ctx, r->bhie_base + vectors[i], 0)) return End4(r, "Vector", "Refused");
        if (!o->read(o->ctx, r->bhie_base + vectors[i], &r->vec[i])) return End4(r, "Vector", "MmioLost");
    }

    /* qwz_pci_clear_dbg_registers; 0x1F8060C (read clears it) is not read */
    ++r->writes;
    if (!o->window(o->ctx, WcnR4WindowSelect, &r->window_readback)) return End4(r, "Window", "WindowBad");
    if (!o->wread(o->ctx, WcnR4Cookie, &r->cookie)) return End4(r, "Cookie", "MmioLost");
    if (!o->wread(o->ctx, WcnR4WarmSwEntry, &r->warm_before)) return End4(r, "WarmSw", "MmioLost");
    o->wait_ms(o->ctx, WcnR4DbgMs);
    ++r->writes;
    if (!o->wwrite(o->ctx, WcnR4WarmSwEntry, 0)) return End4(r, "WarmSw", "Refused");
    o->wait_ms(o->ctx, WcnR4DbgMs);
    if (!o->wread(o->ctx, WcnR4WarmSwEntry, &r->warm_after)) return End4(r, "WarmSw", "MmioLost");

    /* qwz_pci_soc_global_reset */
    if (!o->read(o->ctx, WcnR4SocReset, &r->soc_first)) return End4(r, "SocReset", "MmioLost");
    ++r->writes;
    if (!o->write(o->ctx, WcnR4SocReset, r->soc_first | WcnR4SocResetV)) return End4(r, "SocSet", "Refused");
    (void)o->read(o->ctx, WcnR4SocReset, &r->soc_set_flush);   /* flush only */
    o->wait_ms(o->ctx, WcnR4PulseMs);
    ++r->writes;
    if (!o->write(o->ctx, WcnR4SocReset, r->soc_first & ~(uint32_t)WcnR4SocResetV)) return End4(r, "SocClear", "Refused");
    (void)o->read(o->ctx, WcnR4SocReset, &r->soc_clear_flush);
    o->wait_ms(o->ctx, WcnR4PulseMs);
    if (!o->read(o->ctx, WcnR4SocReset, &r->soc_after)) return End4(r, "SocAfter", "MmioLost");

    /* qwz_mhi_reset_device(sc, 0): MHI RESET only on SYSERR, as R3 (24 ms), then BHI INTVEC = 0 */
    if (!o->read(o->ctx, WcnR1MhiStatus, &r->status_pulse)) return End4(r, "StatusAfterPulse", "MmioLost");
    r->syserr_pulse = (r->status_pulse & WcnR1MhiSysErr) != 0;
    if (r->syserr_pulse) {
        ++r->writes;
        r->reset_written = 1;
        if (!o->write(o->ctx, WcnR1MhiCtrl, WcnR3MhiReset)) return End4(r, "Reset", "Refused");
        start = o->now_ms(o->ctx);
        for (;;) {
            uint64_t now;
            ++r->reset_polls;
            if (!o->read(o->ctx, WcnR1MhiCtrl, &r->reset_ctrl_last)) return End4(r, "WaitReset", "MmioLost");
            if (!o->read(o->ctx, WcnR1MhiStatus, &r->reset_status_last)) return End4(r, "WaitReset", "MmioLost");
            now = o->now_ms(o->ctx);
            r->reset_ms = (uint32_t)(now - start);
            if (!(r->reset_ctrl_last & WcnR3MhiReset)) break;
            if (now - start >= WcnR3ResetMs) return End4(r, "WaitReset", "ResetTimeout");
            o->wait_ms(o->ctx, (unsigned)(WcnR3ResetMs - (now - start) < WcnR3PollMs ? WcnR3ResetMs - (now - start)
                                                                                        : WcnR3PollMs));
        }
        ++r->writes;
        r->intvec_written = 1;
        if (!o->bhi_write(o->ctx, WcnBhiIntVec, 0)) return End4(r, "IntVec", "Refused");
    }

    /* PBL (FreeBSD linuxkpi_mhi_reset_complete): EE 0, SYSERR 0, RESET 0; waits for the reference within 1 s too */
    start = o->now_ms(o->ctx);
    for (;;) {
        uint64_t now;
        int clean;
        ++r->pbl_polls;
        if (!Regs4(o, &r->pbl)) return End4(r, "Pbl", "MmioLost");
        now = o->now_ms(o->ctx);
        r->pbl_ms = (uint32_t)(now - start);
        clean = r->pbl.ee == 0 && !(r->pbl.mhistatus & WcnR1MhiSysErr) && !(r->pbl.mhictrl & WcnR3MhiReset);
        r->ref_same = RefSame(ref, &r->pbl);
        if (clean && r->ref_same) break;
        if (now - start >= WcnR4PblMs) {
            Events4(o, r);
            if (clean) return End4(r, "Pbl", "Done");      /* not the reference: recorded, not a stop */
            if (r->pbl.ee != 0) return End4(r, "Pbl", "PblTimeout");
            return End4(r, "Pbl", (r->pbl.mhistatus & WcnR1MhiSysErr) ? "SysErr" : "ResetSet");
        }
        o->wait_ms(o->ctx, WcnR4PollMs);
    }
    Events4(o, r);
    return End4(r, "Pbl", "Done");
}

const char *WcnR1QmiName(WcnR1Qmi q)
{
    static const char *const names[] = {"None", "Answered", "Timeout", "NotSent", "SysErr", "RingBad"};
    return (unsigned)q < sizeof(names) / sizeof(names[0]) ? names[q] : "?";
}

/* M7-10: one call per driver load (claim). A link that was not taken down by M7Disconnect: nothing written (as R1
   after an aborted disconnect in 0.7.0.61). R1..R4 each only after a Done one; MHI / EE read before and at the end. */
const char *WcnStopChip(const WcnStopOps *o, WcnStopSource source, WcnStopRecord *r)
{
    memset(r, 0, sizeof(*r));
    r->source = source;
    r->step = "";
    if (!o->claim(o->ctx)) return r->result = "Repeat";
    r->link = o->link(o->ctx) != 0;
    if (r->link) {
        r->disconnected = o->disconnect(o->ctx) != 0;
        if (!r->disconnected) {
            r->result = "NoDisconnect";
            o->record(o->ctx, r);
            return r->result;
        }
    }
    o->regs(o->ctx, &r->before);
    for (unsigned n = 1; n <= WcnStopSteps; ++n) {
        WcnStopStep s = {0};
        o->step(o->ctx, n, &s);
        r->stage = n;
        r->writes += s.writes;
        r->result = s.result ? s.result : "NoResult";
        r->step = s.step ? s.step : "";
        if (strcmp(r->result, "Done")) break;
    }
    o->regs(o->ctx, &r->after);
    o->record(o->ctx, r);
    return r->result;
}

/* M7-10, Shutdown (NdisShutdownPowerOff) or Halt: ask the worker, wait at most 30 s, then stopping */
/* No command before CE is usable. A MAC already returned to NDIS keeps the
   context alive even on scan failure. A request never waits for association. */
int WcnStopPlan(int usable, int mac, int requested, int linked, int disconnected)
{
    if (!usable) return WcnStopUnavailable;
    if (linked && !disconnected) return WcnStopDisconnect;
    return requested ? WcnStopExecute : mac ? WcnStopPark : WcnStopUnavailable;
}

const char *WcnStopAsk(const WcnStopCaller *c, WcnStopSource source, int bugcheck, int passive)
{
    const char *result;
    if (bugcheck) return "BugCheck";                 /* nothing at all */
    if (!passive) {
        c->stop(c->ctx);
        return "NotPassive";
    }
    if (!c->request(c->ctx, source)) {
        result = "NoContext";
    } else {
        int answer = c->wait_done(c->ctx, WcnStopWaitMs);
        if (!answer) c->seal(c->ctx);
        result = !answer ? "Timeout" : answer < 0 ? "NotServed" : "Answered";
    }
    c->stop(c->ctx);
    c->note(c->ctx, source, result);
    return result;
}

unsigned WcnStopParam(int found, uint32_t value)
{
    return found ? value != 0 : 1;
}

const char *WcnShutdownAsk(const WcnStopCaller *c, unsigned stop_on_shutdown, int bugcheck, int passive)
{
    if (!stop_on_shutdown) {
        c->stop(c->ctx);                             /* the flags of 0.7.0.53, at any IRQL */
        return "Off";
    }
    return WcnStopAsk(c, WcnStopShutdown, bugcheck, passive);
}

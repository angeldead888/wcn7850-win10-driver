#ifndef WCN_D5B_R1_H
#define WCN_D5B_R1_H
#include "mhi_host.h"
/* M7-6, D5b R1 (build/m7-d5b-plan.md, steps 1, 3-5; qwz qwz_pci_power_down up to the event ring flush):
     registers -> QMI WLAN_MODE OFF (<= 1 s, a timeout is an outcome, not an error, as qwz) -> registers ->
     CE quiescing -> force wake -> STOP 20 -> STOP 21 (each <= 5 s) -> event rings read out -> registers.
   M7-8, D5b R3 (plan step 8; qwz 2426, 2975-3011, 3138-3158): after a Done R2, MHICTRL = RESET (whole), RESET bit
   polled every 10 ms for the qwz 24 ms, then BHI INTVEC = 0; exactly two writes.
   M7-7, D5b R2 (plan step 6; qwz-if_qwz_pci.c 2401-2422): after a Done R1, when MHISTATUS says M0, MHICTRL state
   field = M3 (one write), MHISTATUS polled for M3 every 10 ms for at most 1 s; control events are read on a
   private cursor (nothing consumed, no doorbell).
   M7-9, D5b R4 (plan steps 9-12, qwz_pci_sw_reset(false) 2018-2033): after a Done R3, 100 ms, BHIe vectors = 0,
   one window select, WLAON cookie / WARM_SW_ENTRY := 0, the 0x3008 pulse, MHI RESET only on SYSERR, PBL <= 1 s.
   M7-10: WcnStopChip / WcnStopAsk (below) run R1-R4 at Shutdown / Halt.
   R1-R3: no MHI RESET, no WLAON, no 0x3008. None of R1-R4: no MSI, no Bus Master, no DMA released. The first failed step ends the
   sequence: nothing is written after it. Register and doorbell access goes through the caller's operations.
   MHI register, field and state values: audited by tools/wcn-constants.ps1 against qwz-if_qwz_pci.c. */
enum {
    WcnR1MhiCtrl = 0x38, WcnR1MhiStatus = 0x48, WcnR1MhiSysErr = 0x4, WcnR1ForceWake = 0x3004,
    WcnR1QmiMs = 1000, WcnR1StopMs = 5000, WcnR1WakeMs = 5, WcnR1PollMs = 10, WcnR1RawEvents = 4,
    WcnR1DrainMax = WcnMhiMaxEventSlots,
    WcnR2StateShift = 8, WcnR2StateMask = 0xFF00, WcnR2StateM0 = 0x2, WcnR2StateM3 = 0x5,
    WcnR2M3Ms = 1000, WcnR2PollMs = 10, WcnR2RawEvents = 4,
    /* M7-8, R3 (qwz_mhi_reset_device, qwz_mhi_await_device_reset 3138-3158): MHICTRL = RESET written whole (not OR),
       the bit polled until clear; qwz: 2 reads 12 ms apart, 24 ms in all; here every 10 ms, the last read at 24 ms */
    WcnR3MhiReset = 0x2, WcnR3ResetMs = 24, WcnR3PollMs = 10, WcnR3RawEvents = 4,
    /* M7-9, R4: BHIe base read from MHI 0x2C, must be 0x224 (reviewer 12.12); vectors = base + offset
       (qwz 0x360/0x368/0x394/0x39C with its base 0x324) */
    WcnR4BhieOffset = 0x2c,
    WcnR4BhieBase = 0x224,
    WcnR4TxVecDb = 0x3c, WcnR4TxVecStatus = 0x44, WcnR4RxVecDb = 0x70, WcnR4RxVecStatus = 0x78,
    WcnR4PauseMs = 100, WcnR4DbgMs = 10, WcnR4PulseMs = 10,
    /* one window for both WLAON registers (reviewer 13.12): enable bit | (0x1F80500 >> 19) */
    WcnR4WindowSelect = 0x4000003f,
    WcnR4Cookie = 0x1f80500,
    WcnR4WarmSwEntry = 0x1f80504,
    WcnR4SocReset = 0x3008,
    WcnR4SocResetV = 0x1,
    WcnR4PblMs = 1000, WcnR4PollMs = 10, WcnR4RawEvents = 4
};
typedef enum { WcnR1Before, WcnR1AfterQmi, WcnR1AfterStop, WcnR1Points } WcnR1Point;
typedef enum { WcnR1QmiNone, WcnR1QmiAnswered, WcnR1QmiTimeout, WcnR1QmiNotSent, WcnR1QmiSysErr, WcnR1QmiRingBad } WcnR1Qmi;
typedef struct {
    void *ctx;
    int (*read)(void *ctx, uint32_t address, uint32_t *value);   /* 0: not read, or 0xFFFFFFFF */
    int (*read_ee)(void *ctx, uint32_t *value);
    int (*write)(void *ctx, uint32_t address, uint32_t value);
    void (*doorbell)(void *ctx, uint32_t offset, uint64_t value);
    /* WLAN_MODE OFF: sent and waited for at most timeout_ms; result and error of the response */
    WcnR1Qmi (*qmi_off)(void *ctx, unsigned timeout_ms, uint16_t *result, uint16_t *error);
    void (*quiesce)(void *ctx);
    WcnResult (*poll)(void *ctx, unsigned ring, WcnEvent *event);   /* takes one event, publishes its doorbell */
    uint64_t (*now_ms)(void *ctx);
    void (*wait_ms)(void *ctx, unsigned ms);
    /* M7-7, optional: every event of ring 1 read out by R1 (the caller logs the IPCR packet behind it) */
    void (*data)(void *ctx, const WcnEvent *event);
    /* M7-7, R2: the next control event on the caller's private cursor; nothing consumed, no doorbell */
    WcnResult (*peek)(void *ctx, WcnEvent *event);
    /* M7-8, R3: BHI registers from the BHI base (offset of MHI_BHI_OFFSET); 0: not read / refused */
    int (*bhi_read)(void *ctx, uint32_t offset, uint32_t *value);
    int (*bhi_write)(void *ctx, uint32_t offset, uint32_t value);
    /* M7-9, R4: the window select (one write of selector to 0x310C, read back into *readback); reads and writes above
       0x80000 through that window, without selecting it again. 0: refused, or 0xFFFFFFFF read */
    int (*window)(void *ctx, uint32_t selector, uint32_t *readback);
    int (*wread)(void *ctx, uint32_t address, uint32_t *value);
    int (*wwrite)(void *ctx, uint32_t address, uint32_t value);
} WcnR1Ops;
typedef struct { uint32_t wake_db, command_db; } WcnR1Config;
typedef struct {
    int read;
    uint32_t mhictrl, mhistatus, ee;
} WcnR1Regs;
typedef struct {
    int sent, done;
    uint32_t context, code, ms;
    uint64_t command;
    WcnEvent completion;
} WcnR1Stop;
typedef struct {
    const char *result;                  /* "Done" or the stop */
    const char *step;                    /* the step that ended it */
    WcnR1Regs regs[WcnR1Points];
    WcnR1Qmi qmi;
    uint16_t qmi_result, qmi_error;
    uint32_t qmi_ms, wake_readback;
    WcnR1Stop stop[2];
    unsigned other[2], drained[2];       /* events on ring 0 / 1 while waiting, and read out at the end */
    WcnEvent raw[2][WcnR1RawEvents], sys_err;
    unsigned writes;                     /* register writes and doorbells of the sequence */
} WcnR1Result;
typedef struct {
    const char *result;                  /* "Done", "NotM0" (nothing written) or the stop */
    const char *step;
    WcnR1Regs before, after;             /* before the request; after M3 (or the last status read) */
    uint32_t ctrl_written;               /* the MHICTRL value written */
    uint32_t status_last, ms;            /* last MHISTATUS of the poll, time from the write to M3 */
    unsigned polls, events;              /* MHISTATUS reads, control events seen on the cursor */
    int ee_same;                         /* EE after = EE before */
    WcnEvent raw[WcnR2RawEvents], sys_err;
    unsigned writes;
} WcnR2Result;
typedef struct {
    int read;                            /* MHICTRL, MHISTATUS, EE, BHI status read */
    int intvec_read;                     /* M7-8 (0.7.0.60): INTVEC 0xFFFFFFFF is recorded, not a stop */
    uint32_t mhictrl, mhistatus, ee, intvec, bhi_status;
} WcnR3Regs;
typedef struct {
    const char *result;                  /* "Done" or the stop */
    const char *step;
    WcnR3Regs before, after;
    uint32_t ctrl_last, status_last, ms;  /* last MHICTRL / MHISTATUS of the poll, time from the write to RESET clear */
    unsigned polls, events;
    int reset_written, intvec_written;
    WcnEvent raw[WcnR3RawEvents], sys_err;
    unsigned writes;
} WcnR3Result;
/* M7-9, R4: reference = MHICTRL / MHISTATUS / EE read at Open, before the firmware (reviewer 13.12, answer 4) */
typedef struct { int valid; uint32_t mhictrl, mhistatus, ee; } WcnR4Ref;
typedef struct {
    const char *result;                  /* "Done" (EE 0, SYSERR 0, RESET 0) or the stop */
    const char *step;
    WcnR1Regs before, pbl;               /* before R4; the last PBL poll */
    uint32_t bhie_base, vec[4];          /* vectors read back after each write */
    uint32_t window_readback, cookie, warm_before, warm_after;
    uint32_t soc_first, soc_set_flush, soc_clear_flush, soc_after;   /* the two flush reads may be 0xFFFFFFFF */
    uint32_t status_pulse;               /* MHISTATUS after the pulse (step d) */
    int syserr_pulse, reset_written, intvec_written, ref_same;
    uint32_t reset_ctrl_last, reset_status_last, reset_ms, pbl_ms;
    unsigned reset_polls, pbl_polls, events;
    WcnEvent raw[WcnR4RawEvents];
    unsigned writes;
} WcnR4Result;
const char *WcnR1Run(const WcnR1Ops *, WcnHost *, const WcnR1Config *, WcnR1Result *);
const char *WcnR2Run(const WcnR1Ops *, WcnR2Result *);
const char *WcnR3Run(const WcnR1Ops *, WcnR3Result *);
const char *WcnR4Run(const WcnR1Ops *, const WcnR4Ref *, WcnR4Result *);
const char *WcnR1QmiName(WcnR1Qmi);

/* M7-10 (plan M7 p.9, build/m7-10-check.md): the chip is stopped when Windows shuts down or restarts
   (MiniportShutdownEx, NdisShutdownPowerOff) or at Halt. The worker thread keeps the context of R1-R4 after the window
   (no ring served) and runs WcnStopChip when asked: M7Disconnect when the link is up, then R1 -> R2 -> R3 -> R4, each
   only after a Done one, without the 10 s quiet windows; once per driver load. Shutdown / Halt only ask and wait
   (WcnStopAsk): BugCheck nothing at all; above PASSIVE no request, no wait; no answer within 30 s - the gate is sealed,
   no write reaches the card after that. */
typedef enum { WcnStopNone, WcnStopShutdown, WcnStopHalt } WcnStopSource;
enum { WcnStopWaitMs = 30000, WcnStopSteps = 4 };
typedef struct {
    const char *result, *step;           /* of one R stage */
    unsigned writes;
} WcnStopStep;
typedef struct {
    WcnStopSource source;
    const char *result;                  /* "Done", "Repeat" (nothing done, nothing recorded), "NoDisconnect", or the stop */
    const char *step;                    /* the step of the R stage that ended it ("" when none ran) */
    unsigned stage;                      /* the last R stage run: 0 (none), 1-4 */
    int link, disconnected;              /* secured + KeyUp; M7Disconnect done (not aborted, not skipped) */
    WcnR1Regs before, after;             /* MHICTRL / MHISTATUS / EE before R1 and at the end, reads only */
    unsigned writes;                     /* register writes and doorbells of R1-R4 */
} WcnStopRecord;
typedef struct {
    void *ctx;
    int (*claim)(void *ctx);             /* 1 the first time in the driver load, then 0 */
    int (*link)(void *ctx);
    int (*disconnect)(void *ctx);        /* 1: M7Disconnect done; 0: aborted or not done */
    void (*step)(void *ctx, unsigned n, WcnStopStep *out);   /* n = 1..4: R1..R4 */
    void (*regs)(void *ctx, WcnR1Regs *out);
    void (*record)(void *ctx, const WcnStopRecord *rec);
} WcnStopOps;
typedef struct {
    void *ctx;
    int (*request)(void *ctx, WcnStopSource source);   /* the request flag (not stopping), worker woken; 1: it can serve */
    int (*wait_done)(void *ctx, unsigned ms);          /* 1 served, -1 not served, 0 timeout */
    void (*seal)(void *ctx);                           /* no write reaches the card from here on */
    void (*stop)(void *ctx);                           /* stopping: every access refused from here on */
    void (*note)(void *ctx, WcnStopSource source, const char *result);   /* what the caller saw (PASSIVE only) */
} WcnStopCaller;
const char *WcnStopChip(const WcnStopOps *, WcnStopSource, WcnStopRecord *);
enum { WcnStopUnavailable, WcnStopDisconnect, WcnStopExecute, WcnStopPark };
int WcnStopPlan(int usable, int mac, int requested, int linked, int disconnected);
const char *WcnStopAsk(const WcnStopCaller *, WcnStopSource, int bugcheck, int passive);
/* 0.7.0.63: Services\wcn7850\Parameters\StopOnShutdown (REG_DWORD); no value -> 1, 0 -> 0, other -> 1 */
unsigned WcnStopParam(int found, uint32_t value);
/* 0.7.0.63, ShutdownEx: StopOnShutdown 0 -> stopping only, as 0.7.0.53 (no request, no wait, no note, nothing
   written), "Off"; 1 -> WcnStopAsk as 0.7.0.62 */
const char *WcnShutdownAsk(const WcnStopCaller *, unsigned stop_on_shutdown, int bugcheck, int passive);
#endif

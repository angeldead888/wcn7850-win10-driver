/* Compile the miniport callbacks themselves, replacing only the OS and frame conversion.
   tests/h2-extract.ps1 writes callbacks.inc in the private build directory. */
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <assert.h>
#include "../src/tx_m5c3.h"
typedef void *PVOID;
typedef unsigned char UCHAR;
typedef unsigned ULONG, NDIS_PORT_NUMBER;
typedef int NDIS_STATUS, BOOLEAN, KIRQL;
typedef void VOID, *NDIS_HANDLE, *PNDIS_MINIPORT_PAUSE_PARAMETERS, *PNDIS_MINIPORT_RESTART_PARAMETERS;
typedef struct Nb { ULONG len; struct Nb *next; } Nb, *PNET_BUFFER;
typedef struct List { Nb *head; NDIS_STATUS status; struct List *next; void *cancel; unsigned returns; } List, *PNET_BUFFER_LIST;
typedef struct { struct { struct { const void *InformationBuffer; ULONG InformationBufferLength, Oid,
    BytesNeeded, BytesRead; } SET_INFORMATION; } DATA; } Req, *PNDIS_OID_REQUEST;
typedef struct {
    void *thread;
    int stop_ready, launch;
    int running, tx_paused, tx_lock, oid_lock, tx_open, link_up, tx_errors, tx_discards, tx_no_slot, stopping, tx_protect;
    ULONG lookahead, filter, multicast_count;
    uint8_t multicast[192], tx_cpu[WcnTxBlockBytes];
    WcnTxQueue txq, tx_checkpoint;
    WcnTxBacklog backlog;
    int tx_run, rx_run;
} WcnAdapter;
enum { FALSE, TRUE, OID_GEN_CURRENT_PACKET_FILTER, OID_GEN_CURRENT_LOOKAHEAD, OID_802_3_MULTICAST_LIST,
    OID_PNP_SET_POWER, NdisDeviceStateD0, WcnNdisMtu=1500, WcnEthMax=1514, WcnEthHeader=14, WcnNdisFilters=7 };
enum { NDIS_STATUS_PENDING=100, NDIS_STATUS_SEND_ABORTED, NDIS_STATUS_REQUEST_ABORTED };
enum { NDIS_STATUS_SUCCESS, NDIS_STATUS_FAILURE, NDIS_STATUS_PAUSED, NDIS_STATUS_INVALID_LENGTH,
    NDIS_STATUS_INVALID_PACKET, NDIS_STATUS_RESOURCES, NDIS_STATUS_MEDIA_DISCONNECTED, NDIS_STATUS_INVALID_DATA,
    NDIS_STATUS_MULTICAST_FULL, NDIS_STATUS_NOT_SUPPORTED };
#define NET_BUFFER_LIST_FIRST_NB(n) ((n)->head)
#define NET_BUFFER_LIST_NEXT_NBL(n) ((n)->next)
#define NET_BUFFER_NEXT_NB(n) ((n)->next)
#define NET_BUFFER_LIST_STATUS(n) ((n)->status)
#define NET_BUFFER_DATA_LENGTH(b) ((b)->len)
#define UNREFERENCED_PARAMETER(x) (void)(x)
#define TraceLoggingWrite(...) ((void)0)
#define KeAcquireSpinLock(l,i) do { assert(!*(l)); *(l)=1; *(i)=0; } while(0)
#define KeReleaseSpinLock(l,i) do { assert(*(l) && !(i)); *(l)=0; } while(0)
#define KeSetEvent(...) ((void)0)
static uint64_t now;
static int dispatch;
static unsigned returned;
static PVOID cancel_on_completion;
static void CancelSend(NDIS_HANDLE ctx, PVOID id);
static PNET_BUFFER_LIST completed[WcnTxWaitMax + 32];
#define BootMilliseconds() now
#define KeGetCurrentIrql() dispatch
#define DISPATCH_LEVEL 2
#define NDIS_SEND_COMPLETE_FLAGS_DISPATCH_LEVEL 1
#define NDIS_GET_NET_BUFFER_LIST_CANCEL_ID(n) ((n)->cancel)
#define ExAcquireRundownProtection(r) (*(r) < 0 ? 0 : (++*(r), 1))
#define ExReleaseRundownProtection(r) do { assert(*(r)>0); --*(r); } while (0)
#define ExWaitForRundownProtectionRelease(r) do { assert(!*(r)); *(r)=-1; } while (0)
#define ExReInitializeRundownProtection(r) do { assert(*(r)==-1); *(r)=0; } while (0)
static void Complete(WcnAdapter *a, PNET_BUFFER_LIST list, unsigned flags)
{
    assert(!a->tx_lock && flags == (unsigned)(dispatch == DISPATCH_LEVEL));
    if (cancel_on_completion) {
        PVOID id = cancel_on_completion;
        cancel_on_completion = NULL;
        assert(a->tx_run > 0);
        CancelSend(a, id);
    }
    while (list) {
        PNET_BUFFER_LIST next = list->next;
        assert(returned < sizeof(completed) / sizeof(*completed));
        completed[returned++] = list;
        ++list->returns;
        list->next = NULL;
        list = next;
    }
}
#define NdisMSendNetBufferListsComplete(h,n,f) Complete(a,n,f)
#define InterlockedCompareExchange(p,v,c) (*(p))
#define InterlockedExchange(p,v) (*(p)=(v))
#define InterlockedIncrement64(p) (++*(p))
#define NdisGetDataBuffer(...) ((uint8_t *)buffer)
#define WcnEthToNwifi(...) ((void)frame, (size_t)n)
#define WcnEthFilter(...) 1
#define RtlCopyMemory memcpy
static int waits, closes;
#define NT_SUCCESS(s) ((s) >= 0)
#define NT_ASSERT(x) ((void)(x))
#define ObReferenceObjectByHandle(...) (-1)
#define ZwWaitForSingleObject(h,alert,limit) do { assert(a->stopping && !closes); ++waits; } while (0)
#define ZwClose(h) (++closes)
#define KeMemoryBarrier() ((void)0)
#define RtlSecureZeroMemory(p,n) memset(p,0,n)
#define QpcMicroseconds() UINT64_C(170)
#define WcnCeTxConsumed(r,t,s) ((void)(r), (t) > (s))
enum { WcnCcmpKeyBytes = 16 };
typedef struct { unsigned writeback; } WcnCeRing;
typedef struct {
    uint8_t *key_frame;
    struct { WcnCeRing rings[1]; } ce_layout;
    struct { uint8_t *cpu; } ce_mapping;
    unsigned key_ring, key_slot, key_wipes_forced, key_wipes;
    uint64_t key_sent_us, key_wipe_max_us;
} WcnM2;
#include "callbacks.inc"
static int errors;
#define CHECK(x) do { if (!(x)) { puts("FAIL " #x); ++errors; } } while(0)
/* Real miniport routines above, with deterministic interleavings. */
static void FillData(WcnAdapter *a, unsigned count)
{
    for (unsigned i = 0; i < count; ++i) {
        unsigned slot = WcnTxTake(&a->txq);
        assert(slot);
        WcnTxPut(&a->txq, slot, 100, 82, 1);
        assert(WcnTxNext(&a->txq, now) == slot);
    }
}
static void TestFifo(void)
{
    static WcnAdapter a;
    static List n[WcnTxWaitMax + 1];
    static Nb many[WcnTxDataSlots + 1];
    Nb one = {64,NULL}, two = {65,&one}, invalid = {1,NULL}, broken = {66,&invalid};
    int x, y;
    a.tx_open = a.link_up = a.running = 1;
    WcnTxQueueInit(&a.txq);
    FillData(&a, WcnTxDataSlots);
    CHECK(a.txq.free_count == WcnTxReserve);
    returned = 0;
    now = 100;
    a.backlog.head = WcnTxWaitMax - 2;
    for (unsigned i=0; i<5; ++i) {
        n[i].head = i == 0 ? &two : &one;
        n[i].next = i == 4 ? NULL : &n[i+1];
        n[i].cancel = i == 1 || i == 3 ? &x : &y;
    }
    dispatch = 2;
    Send(&a,n,0,0);
    CHECK(a.backlog.depth == 5 && !returned && !a.tx_no_slot);
    CancelSend(&a,&x);
    CancelSend(&a,&x);
    CHECK(returned == 2 && completed[0] == &n[1] && completed[1] == &n[3]);
    CHECK(n[1].status == NDIS_STATUS_SEND_ABORTED && n[3].returns == 1 && a.backlog.depth == 3);
    dispatch = 0;
    for (unsigned i=0;i<WcnTxReserve;++i) CHECK(TxTakeService(&a) == WcnTxDataSlots + i + 1);
    CHECK(!TxTakeService(&a) && a.backlog.reserve_used == WcnTxReserve);
    for (unsigned i=WcnTxDataSlots+1;i<=WcnTxSlots;++i) WcnTxGiveBack(&a.txq,i);
    CHECK(WcnTxDone(&a.txq,4,0x100000,0x100000)==1);
    TxDrain(&a);
    CHECK(!n[0].returns && !n[2].returns && a.txq.free_count == WcnTxReserve+1);
    for (unsigned i=2;i<=4;++i)
        CHECK(WcnTxDone(&a.txq,i*4,0x100000+(i-1)*WcnTxSlotBytes,0x100000)==i);
    now = 155;
    TxDrain(&a);
    CHECK(returned==5 && completed[2]==n && completed[3]==n+2 && completed[4]==n+4);
    CHECK(a.backlog.wait_max_ms==55 && a.backlog.queued==5 && !a.backlog.depth);
    CHECK(a.txq.pending_count==4 && a.txq.free_count==WcnTxReserve && !a.tx_run);
    CHECK(a.txq.bytes[WcnTxNext(&a.txq,now)]==65);
    CHECK(a.txq.bytes[WcnTxNext(&a.txq,now)]==64);
    for (unsigned i=0;i<5;++i) CHECK(n[i].returns==1);
    returned=0;
    memset(n,0,sizeof(n));
    for(unsigned i=0;i<=WcnTxWaitMax;++i) {
        n[i].head=&one;
        if(i<WcnTxWaitMax) n[i].next=&n[i+1];
    }
    Send(&a,n,0,0);
    CHECK(a.backlog.depth==WcnTxWaitMax && a.backlog.maximum==WcnTxWaitMax && a.backlog.full==1);
    CHECK(returned==1 && n[WcnTxWaitMax].status==NDIS_STATUS_RESOURCES && a.tx_discards==1);
    Pause(&a,NULL);
    CHECK(!a.backlog.depth && a.tx_run==-1);
    for(unsigned i=0;i<WcnTxWaitMax;++i) CHECK(n[i].returns==1 && n[i].status==NDIS_STATUS_PAUSED);
    TxDrain(&a);
    CancelSend(&a,NULL);
    CHECK(returned==WcnTxWaitMax+1);
    Restart(&a,NULL);
    returned=0;
    n[0].head=&one;
    Send(&a,n,0,0);
    TxClose(&a);
    TxClose(&a);
    CHECK(returned==1 && n[0].status==NDIS_STATUS_REQUEST_ABORTED && !a.backlog.depth);
    a.tx_open=TRUE;
    Send(&a,n,0,0);
    TxSuspend(&a,TRUE);
    TxSuspend(&a,TRUE);
    CHECK(returned==2 && !a.backlog.depth && n[0].status==NDIS_STATUS_REQUEST_ABORTED && !a.tx_open);
    /* A fresh adapter after Halt. An impossible head cannot block subsequent NBLs. */
    memset(&a,0,sizeof(a));
    a.tx_open=a.running=a.link_up=TRUE;
    WcnTxQueueInit(&a.txq);
    for(unsigned i=0;i<=WcnTxDataSlots;++i) {
        many[i].len=80;
        if(i<WcnTxDataSlots) many[i].next=&many[i+1];
    }
    n[0].head=many;
    n[0].next=n+1;
    n[1].head=many+1;
    Send(&a,n,0,0);
    CHECK(n[0].status==NDIS_STATUS_RESOURCES && a.backlog.oversize==1);
    CHECK(n[1].status==NDIS_STATUS_SUCCESS && a.txq.free_count==WcnTxReserve && !a.backlog.depth);
    n[0].head=&broken;
    Send(&a,n,0,0);
    CHECK(a.backlog.depth==1);
    for(unsigned i=1;i<=2;++i) {
        CHECK(WcnTxNext(&a.txq,now)==i);
        CHECK(WcnTxDone(&a.txq,i*4,0x100000+(i-1)*WcnTxSlotBytes,0x100000)==i);
    }
    TxDrain(&a);
    CHECK(n[0].status==NDIS_STATUS_INVALID_LENGTH && a.txq.pending_count==WcnTxDataSlots-2);
    CHECK(!a.backlog.depth && !a.tx_no_slot && !a.tx_run && a.txq.free_count==WcnTxReserve+2);
    /* Removal of a large head exposes a smaller list. Reentrant cancellation
       during the detached completion must not return that list twice. */
    returned = 0;
    memset(n,0,sizeof(n));
    n[0].head = many+1;
    n[0].cancel = &x;
    n[0].next = n+1;
    n[1].head = &two;
    n[1].next = n+2;
    n[1].cancel = &y;
    n[2].head = &one;
    n[2].cancel = &y;
    Send(&a,n,0,0);
    CHECK(!returned && a.backlog.depth==3);
    TxDrain(&a);
    CHECK(!returned);
    CancelSend(&a,&x);
    CHECK(returned==1 && n[0].status==NDIS_STATUS_SEND_ABORTED);
    cancel_on_completion = &y;
    TxDrain(&a);
    CHECK(returned==3 && !a.backlog.depth && !a.tx_run && !cancel_on_completion);
    CHECK(n[1].returns==1 && n[1].status==NDIS_STATUS_SUCCESS);
    CHECK(n[2].returns==1 && n[2].status==NDIS_STATUS_SEND_ABORTED);
    if (!errors) puts("M8-1 FIFO, WBM, reserve, cancel, pause, disconnect, halt: PASS");
}
int main(void)
{
    static WcnAdapter a;
    Nb bad = { 1, NULL }, good = { 64, &bad };
    List list = { &good, 0, NULL };
    Req q = {0};
    ULONG value = WcnNdisMtu + 1;
    a.tx_open = a.link_up = a.running = 1;
    WcnTxQueueInit(&a.txq);
    Send(&a, &list, 0, 0);
    CHECK(list.status == NDIS_STATUS_INVALID_LENGTH && !a.txq.pending_count && a.txq.free_count == WcnTxSlots);
    good.next = NULL;
    Pause(&a, NULL);
    Send(&a, &list, 0, 0);
    CHECK(list.status == NDIS_STATUS_PAUSED && !a.txq.pending_count);
    Restart(&a, NULL);
    Send(&a, &list, 0, 0);
    CHECK(list.status == NDIS_STATUS_SUCCESS && a.txq.pending_count == 1);
    q.DATA.SET_INFORMATION.Oid = OID_PNP_SET_POWER;
    (void)OidSet(&a, &q);
    CHECK(!a.stopping);
    q.DATA.SET_INFORMATION.Oid = OID_GEN_CURRENT_LOOKAHEAD;
    q.DATA.SET_INFORMATION.InformationBuffer = &value;
    q.DATA.SET_INFORMATION.InformationBufferLength = sizeof(value);
    CHECK(OidSet(&a, &q) != NDIS_STATUS_SUCCESS && !a.lookahead);
    value = WcnNdisMtu;
    CHECK(OidSet(&a, &q) == NDIS_STATUS_SUCCESS && a.lookahead == value);
    {
        uint8_t unicast[6] = {2};
        q.DATA.SET_INFORMATION.Oid = OID_802_3_MULTICAST_LIST;
        q.DATA.SET_INFORMATION.InformationBuffer = unicast;
        q.DATA.SET_INFORMATION.InformationBufferLength = sizeof(unicast);
        CHECK(OidSet(&a, &q) != NDIS_STATUS_SUCCESS && !a.multicast_count);
    }
    a.stopping = 0;
    CHECK(TestRef(&a) == NDIS_STATUS_RESOURCES && a.stopping && waits == 1 && closes == 1);
    {
        uint32_t tail = 0;
        uint8_t marker[WcnCcmpKeyBytes] = {1};
        WcnM2 s = {0};
        s.ce_mapping.cpu = (uint8_t *)&tail;
        s.key_frame = marker;
        s.key_sent_us = 120;
        M6KeyFrameWipe(&s, 0);
        CHECK(marker[0] && !s.key_wipes);
        tail = 1;
        M6KeyFrameWipe(&s, 0);
        CHECK(!marker[0] && !s.key_frame && s.key_wipes == 1 && s.key_wipe_max_us == 50);
        tail = 0;
        s.key_frame = marker;
        s.key_sent_us = 160;
        M6KeyFrameWipe(&s, 1);
        CHECK(!s.key_frame && s.key_wipes_forced == 1 && s.key_wipes == 1);
    }
    TestFifo();
    if (!errors) puts("h2-ndis: PASS");
    return errors != 0;
}

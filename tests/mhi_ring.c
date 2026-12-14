#include "../src/mhi_host.h"
#include <assert.h>
#include <string.h>
int main(void)
{
    uint8_t bytes[WCN_HOST_BYTES+2];
    WcnHost h;
    WcnMappedBuffer buf={bytes+1,WCN_HOST_BYTES,0x100001ull};
    WcnEvent ev;
    memset(bytes,0xa5,sizeof(bytes));
    assert(WcnHostInit(&h,buf,4,5)==WcnOk && !(h.dma&4095));
    assert(bytes[0]==0xa5 && bytes[sizeof(bytes)-1]==0xa5);
    assert(WcnChannelContext(&h)+128*44<=WcnEventContext(&h));
    assert(WcnEventContext(&h)+2*44<=WcnCommandContext(&h));
    uint8_t *cc=h.cpu+(WcnChannelContext(&h)-h.dma);
    uint8_t *ec=h.cpu+(WcnEventContext(&h)-h.dma);
    assert(cc[20*44+1]==2 && cc[20*44+4]==1 && cc[21*44+4]==2);
    assert(cc[20*44+8]==1 && cc[21*44+8]==1 && ec[8]==4 && ec[44+8]==5);
    assert(ec[44+2]==1 && !ec[2]);
    assert(WcnHostPrime(&h)==WcnOk && WcnHostPrime(&h)==WcnInvalid);
    for (unsigned r=0; r<2; ++r) {
        const unsigned n=256;
        const uint64_t base=WcnEventDoorbell(&h,r)-(n-1)*16;
        assert(!(base & 4095) && base + 4096 <= WcnChannelContext(&h));
        if (r) assert(base + 4096 <= WcnEventDoorbell(&h, 0) - (n-1)*16);
        assert(WcnTakeEvent(&h,r,base,&ev)==WcnMissing);
        for (unsigned i=0; i<2*n; ++i) {
            uint8_t *p=h.cpu+(base-h.dma)+(i%n)*16;
            p[0]=(uint8_t)i; p[12]=(uint8_t)(i+1);
            uint64_t next=base+((i+1)%n)*16;
            assert(WcnTakeEvent(&h,r,next,&ev)==WcnOk);
            assert(ev.pointer==(uint8_t)i && ev.control==(uint8_t)(i+1));
            assert(WcnEventDoorbell(&h,r)==base+(i%n)*16);
        }
        assert(WcnTakeEvent(&h,r,base-16,&ev)==WcnInvalid);
        assert(WcnTakeEvent(&h,r,base+n*16,&ev)==WcnInvalid);
        assert(WcnTakeEvent(&h,r,base+1,&ev)==WcnInvalid);
    }
    buf.capacity--;
    assert(WcnHostInit(&h,buf,0,0)==WcnInvalid);
    buf.capacity=WCN_HOST_BYTES; buf.device_address=UINT64_MAX-8;
    assert(WcnHostInit(&h,buf,0,0)==WcnInvalid);
    buf.device_address=UINT64_C(0xff000000);
    assert(WcnHostInit(&h,buf,1,2)==WcnOk);
    buf.device_address=UINT64_C(0xfffff000);
    assert(WcnHostInit(&h,buf,1,2)==WcnInvalid);
    return 0;
}

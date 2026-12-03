#include "traffic_pair.h"
#include <assert.h>
#include <stdio.h>
typedef struct { unsigned calls;uint8_t first,second; } Output;
static void write_pair(void *ctx,uint8_t first,uint8_t second) {
    Output *out=ctx;out->calls++;out->first=first;out->second=second;
}
int main(void) {
    Output a={0},b={0};TrafficPair one,two;
    assert(!TrafficPair_Configure(NULL,(TrafficPairOutput){&a,write_pair}));
    assert(!TrafficPair_Configure(&one,(TrafficPairOutput){0}));
    assert(TrafficPair_Configure(&one,(TrafficPairOutput){&a,write_pair}));
    assert(TrafficPair_Configure(&two,(TrafficPairOutput){&b,write_pair}));
    assert(!a.calls && one.road1==3 && one.road2==3);
    for(unsigned first=0;first<4;first++)for(unsigned second=0;second<4;second++) {
        bool valid=!(first==2 && second==2);unsigned before=a.calls;
        assert(TrafficPair_SetPair(&one,(uint8_t)first,(uint8_t)second)==valid);
        assert(a.calls==before+1 && a.first==(valid?first:3) && a.second==(valid?second:3));
        assert(one.road1==a.first && one.road2==a.second);
    }
    assert(!TrafficPair_SetPair(&one,255,0) && a.first==3 && a.second==3);
    assert(!TrafficPair_SetPair(&one,0,4) && a.first==3 && a.second==3);
    assert(TrafficPair_SetRoad1(&one,2));assert(!TrafficPair_SetRoad2(&one,2));
    assert(one.road1==3 && one.road2==3);
    assert(!b.calls && two.road1==3 && two.road2==3);
    assert(TrafficPair_SetPair(&two,0,1) && b.calls==1 && two.road1==0 && two.road2==1);
    assert(one.road1==3 && one.road2==3);
    printf("TrafficPair all codes/safety/fallback/one-command/two-instance tests PASS; host size=%lu\n",(unsigned long)sizeof one);
    return 0;
}

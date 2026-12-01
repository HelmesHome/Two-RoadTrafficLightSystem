#include "traffic_pair.h"
bool TrafficPair_Configure(TrafficPair *self,TrafficPairOutput output) {
    if(!self || !output.write)return false;
    *self=(TrafficPair){output,TRAFFIC_RED,TRAFFIC_RED};return true;
}
bool TrafficPair_SetPair(TrafficPair *self,uint8_t first,uint8_t second) {
    bool valid=first<=TRAFFIC_RED && second<=TRAFFIC_RED && !(first==TRAFFIC_GREEN && second==TRAFFIC_GREEN);
    if(!valid)first=second=TRAFFIC_RED;
    self->output.write(self->output.context,first,second);
    self->road1=first;self->road2=second;return valid;
}
bool TrafficPair_SetRoad1(TrafficPair *self,uint8_t code) { return TrafficPair_SetPair(self,code,self->road2); }
bool TrafficPair_SetRoad2(TrafficPair *self,uint8_t code) { return TrafficPair_SetPair(self,self->road1,code); }

#include "reusable_scheduler.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

typedef struct { uintptr_t mask; unsigned enters, exits; } Lock;
static uintptr_t enter(void *p) { Lock *l=p; uintptr_t old=l->mask; l->mask=1; l->enters++; return old; }
static void leave(void *p, uintptr_t old) { Lock *l=p; assert(l->mask==1); l->mask=old; l->exits++; }
static SchedulerCritical hooks(Lock *l) { return (SchedulerCritical){enter,leave,l}; }
static void tick(Scheduler *s, unsigned n) { while(n--) Scheduler_UpdateISR(s); }
static unsigned log_items[100], log_count;
typedef struct { Scheduler *s; Lock *lock; unsigned tag, calls; uint32_t id; } Job;
static void record(void *p) {
    Job *j=p; assert(!j->lock->mask); j->calls++;
    assert(log_count<100); log_items[log_count++]=j->tag;
}
static void spawn(void *p) {
    Job *j=p; record(p);
    assert(Scheduler_AddTask(j->s,record,j,0,0));
    assert(Scheduler_Dispatch(j->s)==SCHEDULER_DISPATCH_BUSY);
}
static void cancel_self(void *p) { Job *j=p; record(p); assert(Scheduler_DeleteTask(j->s,j->id)); }
static void slow(void *p) { Job *j=p; record(p); tick(j->s,2); }

static void functional(void) {
    Scheduler s; SchedulerTask tasks[5]; Lock l={0};
    assert(!Scheduler_Init(NULL,tasks,5,hooks(&l)));
    assert(!Scheduler_Init(&s,NULL,5,hooks(&l)));
    assert(!Scheduler_Init(&s,tasks,0,hooks(&l)));
    assert(!Scheduler_Init(&s,tasks,65536,hooks(&l)));
    assert(!Scheduler_Init(&s,tasks,5,(SchedulerCritical){0}));
    assert(!Scheduler_Init(&s,tasks,5,(SchedulerCritical){enter,NULL,&l}));
    assert(Scheduler_Init(&s,tasks,5,hooks(&l)) && !s.count && s.ticks==0);
    unsigned char snapshot[sizeof s];memcpy(snapshot,&s,sizeof s);
    assert(!Scheduler_Init(&s,tasks,0,hooks(&l)));
    assert(!memcmp(snapshot,&s,sizeof s));
    l.mask=1;assert(Scheduler_Init(&s,tasks,5,hooks(&l)));assert(l.mask==1);l.mask=0;
    Job a={&s,&l,1,0,0}, b={&s,&l,2,0,0}, c={&s,&l,3,0,0};
    uint32_t tail=Scheduler_AddTask(&s,record,&c,9,0);
    uint32_t head=Scheduler_AddTask(&s,record,&a,3,0);
    uint32_t mid=Scheduler_AddTask(&s,record,&b,6,0);
    assert(tasks[0].id==head && tasks[1].id==mid && tasks[2].id==tail);
    assert(tasks[0].delay==3 && tasks[1].delay==3 && tasks[2].delay==3);
    tick(&s,9); log_count=0; assert(Scheduler_Dispatch(&s)==SCHEDULER_OK);
    assert(log_count==3 && log_items[0]==1 && log_items[1]==2 && log_items[2]==3);
    Scheduler_Dispatch(&s); assert(log_count==3);
    for(unsigned pos=0;pos<3;pos++) {
        Scheduler_Init(&s,tasks,5,hooks(&l));
        uint32_t ids[]={Scheduler_AddTask(&s,record,&a,3,0),Scheduler_AddTask(&s,record,&b,6,0),Scheduler_AddTask(&s,record,&c,9,0)};
        assert(Scheduler_DeleteTask(&s,ids[pos]));
        tick(&s,9);log_count=0;Scheduler_Dispatch(&s);assert(log_count==2);
        unsigned at=0;for(unsigned i=0;i<3;i++) if(i!=pos) assert(log_items[at++]==i+1);
    }
    Scheduler_Init(&s,tasks,5,hooks(&l));log_count=0;
    Scheduler_AddTask(&s,record,&a,0,0);Scheduler_AddTask(&s,record,&b,0,0);Scheduler_AddTask(&s,record,&c,0,0);
    Scheduler_Dispatch(&s);assert(log_count==3 && log_items[0]==1 && log_items[1]==2 && log_items[2]==3);
    Scheduler_Init(&s,tasks,5,hooks(&l));log_count=0;
    uint32_t id=Scheduler_AddTask(&s,record,&a,0,3);Scheduler_Dispatch(&s);
    tick(&s,8);Scheduler_Dispatch(&s);assert(log_count==2 && tasks[0].id==id && tasks[0].delay==1);
    tick(&s,1);Scheduler_Dispatch(&s);assert(log_count==3);
    Scheduler_Init(&s,tasks,5,hooks(&l));
    for(unsigned i=0;i<5;i++) assert(Scheduler_AddTask(&s,record,&a,100,0));
    assert(!Scheduler_AddTask(&s,record,&a,0,0) && Scheduler_GetOverflowCount(&s)==1);
    assert(!Scheduler_AddTask(&s,NULL,NULL,0,0));
    assert(!Scheduler_AddTask(&s,record,&a,UINT32_MAX,0));
    assert(!Scheduler_AddTask(&s,record,&a,0,UINT32_MAX));
    assert(!Scheduler_DeleteTask(&s,0) && !Scheduler_DeleteTask(&s,500));
    assert(Scheduler_GetOverflowCount(&s)==1); /* Invalid is not overflow. */
    Scheduler_Init(&s,tasks,5,hooks(&l));s.ticks=s.accounted_ticks=UINT32_MAX-2;log_count=0;
    Scheduler_AddTask(&s,record,&a,5,2);tick(&s,5);Scheduler_Dispatch(&s);assert(log_count==1);
    tick(&s,2);Scheduler_Dispatch(&s);assert(log_count==2);
    Scheduler_Init(&s,tasks,5,hooks(&l));log_count=0;
    Scheduler_AddTask(&s,spawn,&a,0,0);Scheduler_Dispatch(&s);assert(log_count==2);
    Scheduler_Init(&s,tasks,5,hooks(&l));log_count=0;
    a.id=Scheduler_AddTask(&s,cancel_self,&a,0,2);Scheduler_Dispatch(&s);tick(&s,20);Scheduler_Dispatch(&s);assert(log_count==1 && !s.count);
    l.mask=1;assert(Scheduler_AddTask(&s,record,&a,1,0));assert(l.mask==1);
    uintptr_t old=enter(&l);Scheduler_GetOverflowCount(&s);assert(l.mask==1);leave(&l,old);assert(l.mask==1);l.mask=0;
    assert(l.enters==l.exits);
    Scheduler_Init(&s,tasks,5,hooks(&l));log_count=0;
    Scheduler_AddTask(&s,slow,&a,0,5);Scheduler_Dispatch(&s);tick(&s,2);Scheduler_Dispatch(&s);assert(log_count==1);
    tick(&s,1);Scheduler_Dispatch(&s);assert(log_count==2);
    Scheduler_Init(&s,tasks,5,hooks(&l));
    assert(Scheduler_AddTask(&s,record,&a,100,0)==1);s.next_id=UINT32_MAX;
    assert(Scheduler_AddTask(&s,record,&a,100,0)==UINT32_MAX);
    assert(Scheduler_AddTask(&s,record,&a,100,0)==2);
    /* Inject broken internal state to prove failure is reported, not hidden. */
    Scheduler_Init(&s,tasks,5,hooks(&l));Scheduler_AddTask(&s,record,&a,0,1);
    tasks[0].callback=NULL;assert(Scheduler_Dispatch(&s)==SCHEDULER_INVARIANT_ERROR);
    assert(!s.dispatching);
    puts("SCH-R01..18 PASS (also callback-time grid, recursive-dispatch guard, ID wrap)");
}
static void independent(void) {
    Scheduler a,b;SchedulerTask ta[1],tb[3];Lock l={0};
    Scheduler_Init(&a,ta,1,hooks(&l));Scheduler_Init(&b,tb,3,hooks(&l));
    Job ja={&a,&l,1,0,0},jb={&b,&l,2,0,0};log_count=0;
    uint32_t ia=Scheduler_AddTask(&a,record,&ja,1,0),ib=Scheduler_AddTask(&b,record,&jb,1,0);
    assert(ia==1 && ib==1);assert(!Scheduler_AddTask(&a,record,&ja,0,0));
    assert(Scheduler_GetOverflowCount(&a)==1 && Scheduler_GetOverflowCount(&b)==0);
    tick(&a,1);Scheduler_Dispatch(&a);Scheduler_Dispatch(&b);assert(ja.calls==1 && jb.calls==0 && b.ticks==0);
    assert(Scheduler_AddTask(&a,record,&ja,3,0));
    assert(Scheduler_DeleteTask(&b,ib));assert(a.count==1 && b.count==0);
    Scheduler_AddTask(&b,record,&jb,0,0);Scheduler_Dispatch(&b);assert(jb.calls==1);
    /* ISR work may change only the tick, not list/foreground accounting. */
    SchedulerTask before[1];memcpy(before,ta,sizeof ta);uint32_t accounted=a.accounted_ticks;
    Scheduler_UpdateISR(&a);assert(a.accounted_ticks==accounted && !memcmp(before,ta,sizeof ta));
    SchedulerTask large[256];Scheduler big;
    assert(Scheduler_Init(&big,large,256,hooks(&l)));
    for(unsigned i=0;i<256;i++) assert(Scheduler_AddTask(&big,record,&ja,100,0));
    assert(big.count==256 && !Scheduler_AddTask(&big,record,&ja,100,0));
    puts("SCH-R19..25 PASS (independent contexts/capacities/ticks/IDs/stats; HAL-free build)");
}

#define CAP 7
#define POOL 8
typedef struct { bool live; uint32_t id, period; uint64_t due, order; unsigned index; } Model;
static unsigned observed[CAP], observed_count;
static void observe(void *p) { Model *m=p;assert(observed_count<CAP);observed[observed_count++]=m->index; }
static uint32_t random_next(uint32_t *seed) { *seed=*seed*1664525U+1013904223U;return *seed >> 8; }
static int earliest(Model *m) {
    int best=-1;
    for(int i=0;i<POOL;i++) if(m[i].live && (best<0 || m[i].due<m[best].due ||
        (m[i].due==m[best].due && m[i].order<m[best].order))) best=i;
    return best;
}
static void randomized(void) {
    struct { uint32_t before;SchedulerTask tasks[CAP];uint32_t after; } guarded;
    guarded.before=0x13579BDF;guarded.after=0x2468ACE0;
    Scheduler s;Lock l={0};Scheduler_Init(&s,guarded.tasks,CAP,hooks(&l));
    Model m[POOL]={0};uint32_t seed=0xC03009;uint64_t now=0,sequence=0;unsigned failures=0,actions[4]={0},executions=0;
    for(unsigned round=0;round<20000;round++) {
        unsigned action=random_next(&seed)%4;actions[action]++;
        if(action==0) {
            int slot=0;while(slot<POOL && m[slot].live) slot++;
            assert(slot<POOL);
            unsigned live=0;for(unsigned i=0;i<POOL;i++) live+=m[i].live;
            uint32_t delay=random_next(&seed)%20,period=(random_next(&seed)%3==0)?1+random_next(&seed)%11:0;
            uint32_t id=Scheduler_AddTask(&s,observe,&m[slot],delay,period);
            if(live==CAP) {assert(!id);failures++;}
            else {assert(id);m[slot]=(Model){true,id,period,now+delay,sequence++,(unsigned)slot};}
        } else if(action==1) {
            unsigned slot=random_next(&seed)%POOL;
            bool live=m[slot].live;assert(Scheduler_DeleteTask(&s,live?m[slot].id:UINT32_MAX)==live);m[slot].live=false;
        } else if(action==2) {
            unsigned elapsed=random_next(&seed)%9;tick(&s,elapsed);now+=elapsed;
        } else {
            /* Independent absolute-deadline oracle; no delta-list arithmetic. */
            unsigned expected[CAP],count=0;
            while(count<CAP) {
                int slot=earliest(m);if(slot<0 || m[slot].due>now) break;
                expected[count++]=(unsigned)slot;
                if(m[slot].period) {m[slot].due+=((now-m[slot].due)/m[slot].period+1)*m[slot].period;m[slot].order=sequence++;}
                else m[slot].live=false;
            }
            observed_count=0;assert(Scheduler_Dispatch(&s)==SCHEDULER_OK);
            assert(observed_count==count);executions+=count;for(unsigned i=0;i<count;i++) assert(observed[i]==expected[i]);
        }
        /* Force elapsed accounting without changing registrations. */
        assert(!Scheduler_DeleteTask(&s,UINT32_MAX));
        Model copy[POOL];memcpy(copy,m,sizeof copy);uint32_t sum=0,count=0;
        for(int slot=earliest(copy);slot>=0;slot=earliest(copy)) {
            assert(count<s.count);sum+=s.tasks[count].delay;
            assert(s.tasks[count].id==copy[slot].id);
            assert(sum==(copy[slot].due>now ? copy[slot].due-now : 0));
            copy[slot].live=false;count++;
        }
        assert(count==s.count && Scheduler_GetOverflowCount(&s)==failures);
        assert(guarded.before==0x13579BDF && guarded.after==0x2468ACE0);
    }
    assert(failures>0 && executions>1000);
    for(unsigned i=0;i<4;i++) assert(actions[i]>1000);
    puts("20000 deterministic mixed operations: absolute-deadline order/delta invariant/canaries PASS");
}
int main(void) {
    functional();independent();randomized();
    printf("Host sizes: Scheduler=%u SchedulerTask=%u (not ARM sizes)\n",(unsigned)sizeof(Scheduler),(unsigned)sizeof(SchedulerTask));
    return 0;
}

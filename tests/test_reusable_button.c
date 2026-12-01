#include "reusable_button.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

typedef struct { bool level; unsigned reads; } Input;
static bool read_input(void *p) { Input *input=p;input->reads++;return input->level; }
static ButtonConfig config(Input *input, bool active_low, uint16_t debounce,
                           uint32_t hold, uint32_t repeat, bool enabled) {
    return (ButtonConfig){{input,read_input},hold,repeat,debounce,active_low,enabled};
}
static void polls(Button *b, unsigned n) { while(n--) Button_Update(b); }
static uint8_t events(Button *b) { return Button_ConsumeEvent(b,0xFF); }
static void initialization(void) {
    Input input={true,0};Button b;
    ButtonConfig c=config(&input,true,3,4,2,true);
    assert(!Button_Init(NULL,&c));assert(!Button_Init(&b,NULL));
    ButtonConfig invalid=c;invalid.input.read=NULL;assert(!Button_Init(&b,&invalid));
    invalid=c;invalid.debounce_samples=0;assert(!Button_Init(&b,&invalid));
    invalid=c;invalid.hold_samples=0;assert(!Button_Init(&b,&invalid));
    invalid=c;invalid.repeat_samples=0;assert(!Button_Init(&b,&invalid));
    assert(Button_Init(&b,&c));assert(input.reads==0 && !Button_IsPressed(&b) && !events(&b));
    unsigned char snapshot[sizeof b];memcpy(snapshot,&b,sizeof b);
    assert(!Button_Init(&b,&invalid) && !memcmp(snapshot,&b,sizeof b));
    polls(&b,10);assert(!Button_IsPressed(&b) && !events(&b));
    input.level=false;assert(Button_Init(&b,&c));polls(&b,2);assert(!Button_IsPressed(&b));
    polls(&b,1);assert(Button_IsPressed(&b) && events(&b)==BUTTON_EVENT_PRESS);
    input.level=true;c=config(&input,false,1,0,0,false);assert(Button_Init(&b,&c));
    Button_Update(&b);assert(Button_IsPressed(&b) && events(&b)==BUTTON_EVENT_PRESS);
    polls(&b,100);assert(!events(&b)); /* Disabled hold/repeat, zero parameters. */
    puts("BTN-R01..06 PASS (initial state, polarity, invalid/zero configurations)");
}
static void debounce(void) {
    Input input={true,0};Button b;ButtonConfig c=config(&input,true,3,0,0,false);
    Button_Init(&b,&c);
    for(unsigned i=0;i<20;i++) {input.level=!input.level;Button_Update(&b);assert(!Button_IsPressed(&b) && !events(&b));}
    input.level=false;polls(&b,3);assert(Button_IsPressed(&b) && events(&b)==BUTTON_EVENT_PRESS);
    polls(&b,20);assert(!events(&b));
    input.level=true;polls(&b,1);input.level=false;polls(&b,3);
    assert(Button_IsPressed(&b) && !events(&b));
    input.level=true;polls(&b,2);assert(Button_IsPressed(&b));polls(&b,1);
    assert(!Button_IsPressed(&b) && events(&b)==BUTTON_EVENT_RELEASE);
    polls(&b,10);assert(!events(&b));
    for(uint16_t n=1;n<=7;n++) {
        input.level=false;c=config(&input,true,n,0,0,false);Button_Init(&b,&c);
        polls(&b,n-1);assert(!events(&b));polls(&b,1);assert(events(&b)==BUTTON_EVENT_PRESS);
    }
    c=config(&input,true,UINT16_MAX,UINT32_MAX,UINT32_MAX,true);
    Button_Init(&b,&c);input.level=false;polls(&b,UINT16_MAX);
    assert(Button_ConsumeEvent(&b,BUTTON_EVENT_PRESS));
    b.held_samples=UINT32_MAX-1;Button_Update(&b);
    assert(events(&b)==BUTTON_EVENT_HOLD && b.held_samples==0);
    puts("BTN-R07..12 PASS (bounce, stable release, configurable sample counts)");
}
static void hold_and_events(void) {
    Input input={false,0};Button b;ButtonConfig c=config(&input,true,1,3,2,true);
    Button_Init(&b,&c);Button_Update(&b);assert(events(&b)==BUTTON_EVENT_PRESS);
    polls(&b,2);assert(!events(&b));Button_Update(&b);assert(events(&b)==BUTTON_EVENT_HOLD);
    Button_Update(&b);assert(!events(&b));Button_Update(&b);assert(events(&b)==BUTTON_EVENT_REPEAT);
    input.level=true;Button_Update(&b);assert(events(&b)==BUTTON_EVENT_RELEASE);polls(&b,100);assert(!events(&b));
    c.repeat_enabled=false;c.repeat_samples=0;Button_Init(&b,&c);input.level=false;Button_Update(&b);events(&b);
    polls(&b,3);assert(events(&b)==BUTTON_EVENT_HOLD);polls(&b,100);assert(!events(&b));
    /* No timestamp argument: a delayed invocation counts as ONE sample. */
    c.repeat_enabled=true;c.repeat_samples=2;Button_Init(&b,&c);Button_Update(&b);events(&b);
    Button_Update(&b);assert(!events(&b));Button_ClearEvents(&b);
    assert(Button_IsPressed(&b));polls(&b,2);assert(events(&b)==BUTTON_EVENT_HOLD);
    Button_ClearEvents(&b);polls(&b,10);assert(events(&b)==BUTTON_EVENT_REPEAT);assert(!events(&b));
    /* Releasing cancels pending HOLD and REPEAT while retaining PRESS. */
    Button_Init(&b,&c);Button_Update(&b);polls(&b,5);input.level=true;Button_Update(&b);
    assert(events(&b)==(BUTTON_EVENT_PRESS|BUTTON_EVENT_RELEASE));
    puts("BTN-R13..17 PASS; BTN-R18 N/A (no timestamp policy, no wrap arithmetic)");
    input.level=false;Button_Init(&b,&c);Button_Update(&b);Button_ClearEvents(&b);
    assert(Button_IsPressed(&b) && !events(&b));
    Button_BlockUntilRelease(&b);polls(&b,100);assert(Button_IsPressed(&b) && !events(&b));
    input.level=true;Button_Update(&b);assert(!Button_IsPressed(&b) && !b.blocked && !events(&b));
    input.level=false;Button_Update(&b);assert(events(&b)==BUTTON_EVENT_PRESS);
    Button_Init(&b,&c);Button_Update(&b);polls(&b,30);
    assert(Button_ConsumeEvent(&b,BUTTON_EVENT_PRESS)==BUTTON_EVENT_PRESS);
    assert(Button_ConsumeEvent(&b,BUTTON_EVENT_HOLD|BUTTON_EVENT_REPEAT)==(BUTTON_EVENT_HOLD|BUTTON_EVENT_REPEAT));
    assert(!events(&b));
    /* Debounce history continues during block; two release samples not enough. */
    c.debounce_samples=3;Button_Init(&b,&c);polls(&b,3);Button_BlockUntilRelease(&b);
    input.level=true;polls(&b,2);assert(b.blocked);input.level=false;polls(&b,3);assert(b.blocked);
    input.level=true;polls(&b,3);assert(!b.blocked && !events(&b));
    puts("BTN-R19..24 PASS (coalescing, selective consumption, clear, block/repress)");
}
static void independent(void) {
    Input a={false,0},b={false,0};Button first,second;
    ButtonConfig ca=config(&a,true,1,2,2,true),cb=config(&b,false,3,4,1,true);
    Button_Init(&first,&ca);Button_Init(&second,&cb);Button_Update(&first);Button_Update(&second);
    assert(Button_IsPressed(&first) && !Button_IsPressed(&second));events(&first);
    Button_BlockUntilRelease(&first);b.level=true;polls(&second,3);
    assert(events(&second)==BUTTON_EVENT_PRESS && !events(&first));
    polls(&second,3);assert(!events(&second));Button_Update(&second);assert(events(&second)==BUTTON_EVENT_HOLD);
    Button_Update(&second);assert(events(&second)==BUTTON_EVENT_REPEAT);
    assert(a.reads==1 && b.reads==9);
    printf("Host sizes: Button=%u ButtonConfig=%u DigitalInput=%u (not ARM)\n",(unsigned)sizeof(Button),(unsigned)sizeof(ButtonConfig),(unsigned)sizeof(DigitalInput));
    puts("BTN-R25..30 PASS (independent contexts/configs/blocking, HAL-free C99)");
}
int main(void) { initialization();debounce();hold_and_events();independent();return 0; }

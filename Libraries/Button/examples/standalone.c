#include "reusable_button.h"
#include <assert.h>
#include <stdio.h>
static bool read_level(void *p) { return *(bool *)p; }
static void update_both(Button *first,Button *second,unsigned n) { while(n--){Button_Update(first);Button_Update(second);} }
int main(void) {
    bool low=false,high=false;Button first,second;
    ButtonConfig a={{&low,read_level},3,2,2,true,true};
    ButtonConfig b={{&high,read_level},4,3,3,false,true};
    assert(Button_Init(&first,&a) && Button_Init(&second,&b));
    update_both(&first,&second,2);assert(Button_ConsumeEvent(&first,BUTTON_EVENT_PRESS));
    high=true;update_both(&first,&second,3);assert(Button_ConsumeEvent(&second,BUTTON_EVENT_PRESS));
    assert(Button_ConsumeEvent(&first,BUTTON_EVENT_HOLD));
    update_both(&first,&second,4);assert(Button_ConsumeEvent(&first,BUTTON_EVENT_REPEAT));
    assert(Button_ConsumeEvent(&second,BUTTON_EVENT_HOLD));
    Button_BlockUntilRelease(&first);update_both(&first,&second,10);
    assert(!Button_ConsumeEvent(&first,0xFF) && Button_ConsumeEvent(&second,BUTTON_EVENT_REPEAT));
    low=true;high=false;update_both(&first,&second,3);
    assert(!Button_IsPressed(&first) && Button_ConsumeEvent(&second,BUTTON_EVENT_RELEASE));
    low=false;update_both(&first,&second,2);assert(Button_ConsumeEvent(&first,BUTTON_EVENT_PRESS));
    puts("Standalone two-button active-low/high debounce/hold/repeat/block demo PASS");return 0;
}

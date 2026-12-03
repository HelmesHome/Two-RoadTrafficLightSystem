"""Compare M4 observable traffic traces with committed M3; artifacts stay in build/."""
from pathlib import Path
import argparse, hashlib, io, subprocess, tarfile
root=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--cc',default='gcc');args=p.parse_args()
work=root/'build/m4-mode-comparison';work.mkdir(parents=True,exist_ok=True)
base=work/'m3';base.mkdir(exist_ok=True)
revision='4a93541f37951ce05d6fea56a636fe8bcf6b44ba'
archive=subprocess.check_output(['git','archive',revision,'Core','Libraries','tests/test_system.c','tests/mocks'],cwd=root)
with tarfile.open(fileobj=io.BytesIO(archive)) as tar:
 for member in tar.getmembers():
  target=(base/member.name).resolve()
  if not target.is_relative_to(base.resolve()): raise RuntimeError('Archive escaped test workspace')
  if member.isdir(): target.mkdir(parents=True,exist_ok=True)
  elif member.isfile():
   target.parent.mkdir(parents=True,exist_ok=True);target.write_bytes(tar.extractfile(member).read())
  else: raise RuntimeError('Unexpected non-regular baseline member')
trace=r'''
#define main original_regression_main
#include "TEST_SYSTEM_PATH"
#undef main
static unsigned trace_index;
static void trace_dump(void) {
    assert(!(road1==2 && road2==2));
    printf("%u %lu %u %u%u %d,%d,%d %d,%d,%d,%d %d,%u,%u,%u %d,%d,%d,%d %d,%d %u,%u ",
        trace_index++,(unsigned long)now_ms,system_mode,road1,road2,
        red_duration,green_duration,amber_duration,draft_red,draft_green,draft_amber,edit_val,
        (int)tune_substate,led_toggle,err_return_mode,err_can_auto_fix,pending_red,pending_green,pending_amber,
        (int)night_submode,get_auto_state(),get_manual_state(),blink_on,manual_notice);
    for(unsigned i=0;i<MAX_SW_TIMERS;i++) printf("%lu/%lu/%u/%u;",(unsigned long)sw_timers[i].remaining_ms,(unsigned long)sw_timers[i].sampled_ms,sw_timers[i].active,sw_timers[i].expired);
    for(unsigned i=0;i<4;i++) printf("%u/%u/%lu;",app_buttons[i].events,app_buttons[i].blocked,(unsigned long)app_buttons[i].held_samples);
    printf("[%s][%s]\n",desired_rows[0],desired_rows[1]);
}
static void trace_step(unsigned ms,unsigned buttons) {
    now_ms+=ms;timer_run();button_reading();
    for(unsigned i=0;i<4;i++) if(buttons&(1U<<i)) app_buttons[i].events|=BUTTON_EVENT_PRESS;
    fsm_global_run();
    if(!((system_mode>=3 && system_mode<=5) && fsm_tuning_is_error_wait())) LCD_Update_Environment();
    LCD_Service();trace_dump();
}
static void trace_adjust(int value) {
    for(unsigned n=0;edit_val!=value;n++) {assert(n<100);trace_step(10,edit_val<value?2:4);}
}
int main(void) {
    defaults();now_ms=100;timer_init();button_init();
    mock_a.ODR=mock_b.ODR=mock_c.ODR=0xFFFF;
#ifdef TRACE_M4
    mode_fsm=(FSM)FSM_INITIALIZER;fsm_global_init();
#else
    system_mode=1;fsm_automatic_init(0);
#endif
    LCD_Update_Environment();trace_dump();
    trace_step(2999,0);trace_step(1,0);trace_step(10,1); /* inherit RED_AMBER */
    for(unsigned i=0;i<4;i++)trace_step(10,2);
    trace_step(10,1); /* fresh Red */
    trace_step(10,8);trace_step(10,1);trace_step(10,8);trace_step(10,1);
    trace_adjust(6);trace_step(10,8);trace_step(9999,0);trace_step(1,0); /* Red correction */
    trace_step(10,1);trace_step(499,0);trace_step(1,0);trace_step(10,2);trace_step(10,2);trace_step(10,1);
    trace_step(10,1);trace_step(10,1); /* Manual -> fresh Red */
    trace_adjust(99);trace_step(10,8);trace_step(10,1);
    trace_adjust(30);trace_step(10,8);trace_step(10,1);
    trace_adjust(80);trace_step(10,8);trace_step(10000,0); /* impossible rollback */
    trace_adjust(3);trace_step(10,8);trace_step(10,1);
    trace_adjust(5);trace_step(10,8);trace_step(10000,9); /* manual retry wins timeout */
    trace_adjust(10);trace_step(10,8);trace_step(10,1);
    trace_adjust(2);trace_step(10,8);trace_step(10,1);
    trace_adjust(3);trace_step(10,8);trace_step(10000,0); /* Green correction */
    trace_step(10,1);trace_step(10,1);
    uint32_t seed=0xC030094;
    for(unsigned i=0;i<6000;i++) {
        seed=seed*1664525U+1013904223U;unsigned value=seed>>8;
        unsigned buttons=value%17==0?1U<<(value%4):0;
        if(value%251==0)buttons=9;
        if(value%257==0)buttons=6;
        trace_step(value%101==0?1307:10,buttons);
    }
    return 0;
}
'''
outputs=[]
for label,source_root,m4 in [('m3',base,False),('m4',root,True)]:
 harness=work/(label+'_trace.c')
 harness.write_text(trace.replace('TEST_SYSTEM_PATH',(source_root/'tests/test_system.c').as_posix()))
 includes=['tests/mocks','Core/Inc','Libraries/SoftwareTimer/Inc','Libraries/Scheduler/Inc','Libraries/Button/Inc','Libraries/DigitalInput/Inc']
 if (source_root/'tests/legacy/Core/Inc').exists():includes+=['tests/legacy/Core/Inc']
 sources=['Libraries/SoftwareTimer/Src/sw_timer.c','Libraries/Scheduler/Src/reusable_scheduler.c','Core/Src/scheduler_platform.c','Libraries/Button/Src/reusable_button.c','Core/Src/digital_input_stm32.c']
 if m4:includes+=['Libraries/FSM/Inc'];sources+=['Libraries/FSM/Src/reusable_fsm.c']
 if (source_root/'Libraries/DHT20/Src/reusable_dht20.c').exists():
  includes+=['Libraries/DeviceIO/Inc','Libraries/DHT20/Inc'];sources+=['Libraries/DHT20/Src/reusable_dht20.c','Core/Src/device_io_stm32.c']
 if (source_root/'Libraries/LCD1602/Src/reusable_lcd1602.c').exists():
  includes+=['Libraries/LCD1602/Inc'];sources+=['Libraries/LCD1602/Src/reusable_lcd1602.c']
 if (source_root/'Libraries/TrafficPair/Src/traffic_pair.c').exists():
  includes+=['Libraries/TrafficPair/Inc'];sources+=['Libraries/TrafficPair/Src/traffic_pair.c']
 cmd=[args.cc,'-std=c11','-Wall','-Wextra','-Werror','-Wno-misleading-indentation']
 if m4:cmd+=['-DTRACE_M4']
 for inc in includes:cmd+=['-I'+str(source_root/inc)]
 exe=work/(label+'_trace.exe')
 subprocess.run([*cmd,str(harness),*[str(source_root/src) for src in sources],'-o',str(exe)],cwd=root,check=True)
 output=subprocess.check_output([str(exe)],cwd=root);(work/(label+'.txt')).write_bytes(output);outputs.append(output.splitlines())
if outputs[0]!=outputs[1]:
 for i,(left,right) in enumerate(zip(outputs[0],outputs[1])):
  if left!=right:raise AssertionError(f'M3/M4 trace mismatch at {i}:\nM3 {left!r}\nM4 {right!r}')
 raise AssertionError('M3/M4 trace lengths differ')
print(f'M3/M5 historical observable trace PASS: {len(outputs[0])} snapshots, SHA256 {hashlib.sha256(b"\n".join(outputs[0])).hexdigest()}')

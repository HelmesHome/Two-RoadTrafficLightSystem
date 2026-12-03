"""Compare committed M5 and composed M6 normalized observations, never layouts."""
from pathlib import Path
import argparse,ast,hashlib,io,subprocess,tarfile
root=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--cc',default='gcc');args=p.parse_args()
work=root/'build/m6-differential';base=work/'m5';base.mkdir(parents=True,exist_ok=True)
revision='a77f2f5309cf5195d208c9305084c3693c2c8837'
archive=subprocess.check_output(['git','archive',revision,'Core','Libraries','tests/test_system.c','tests/mocks'],cwd=root)
with tarfile.open(fileobj=io.BytesIO(archive)) as tar:
 for member in tar.getmembers():
  target=(base/member.name).resolve()
  if not target.is_relative_to(base.resolve()):raise RuntimeError('Archive path escaped test workspace')
  if member.isdir():target.mkdir(parents=True,exist_ok=True)
  elif member.isfile():target.parent.mkdir(parents=True,exist_ok=True);target.write_bytes(tar.extractfile(member).read())
  else:raise RuntimeError('Unexpected archive member')
# Instrument only mocked transport timing/faults; production baseline is intact.
f=base/'tests/test_system.c';s=f.read_text()
s=s.replace('static int bus_fail;','static int bus_fail;\nstatic unsigned fault_tx_nth;\nstatic uint32_t fault_latency_ms;')
s=s.replace('tx_calls++; return bus_fail ? HAL_ERROR : HAL_OK;', 'tx_calls++; now_ms+=fault_latency_ms; return bus_fail || (fault_tx_nth && tx_calls==fault_tx_nth) ? HAL_ERROR : HAL_OK;')
s=s.replace('(void)h;(void)a;(void)t; if(bus_fail)', '(void)h;(void)a;(void)t; now_ms+=fault_latency_ms; if(bus_fail)')
f.write_text(s)
module=ast.parse((root/'tests/run_mode_differential.py').read_text())
trace=next(ast.literal_eval(node.value) for node in module.body if isinstance(node,ast.Assign) and any(isinstance(t,ast.Name) and t.id=='trace' for t in node.targets))
extra=r'''
static void device_dump(void) {
#ifdef TRACE_COMPOSED
    DHT20Device *sensor=&controller.sensor;LCD1602Device *panel=&controller.display;Scheduler *scheduler=&trace_scheduler;
#else
    DHT20Device *sensor=&application_sensor;LCD1602Device *panel=&application_display;Scheduler *scheduler=&legacy_scheduler;
#endif
    printf("D %u %u %u %ld %ld %u %lu %u %lu [%s][%s] ",sensor->pending,sensor->measurement.valid,sensor->measurement.error_count,
        (long)(sensor->measurement.Temperature*1000),(long)(sensor->measurement.Humidity*1000),
        panel->backoff,(unsigned long)panel->backoff_until_ms,scheduler->count,(unsigned long)scheduler->overflow_count,panel->confirmed[0],panel->confirmed[1]);
    for(unsigned i=0;i<scheduler->count;i++)printf("%lu/%lu/%lu/%u;",(unsigned long)scheduler->tasks[i].delay,(unsigned long)scheduler->tasks[i].period,(unsigned long)scheduler->tasks[i].deadline,scheduler->tasks[i].ready);
    puts("");trace_dump();
}
static void physical_inputs_trace(void) {
    for(unsigned i=0;system_mode!=1;i++) { assert(i<12);trace_step(10,1); }
    mock_a.ODR&=~(1U<<8);for(unsigned i=0;i<120;i++)trace_step(10,0);
    mock_a.ODR|=1U<<8;for(unsigned i=0;i<3;i++)trace_step(10,0);
    mock_a.ODR&=~(1U<<8);for(unsigned i=0;i<3;i++)trace_step(10,0);
    mock_a.ODR|=1U<<8;for(unsigned i=0;i<3;i++)trace_step(10,0);
    mock_a.ODR&=~(1U<<9);for(unsigned i=0;i<206;i++)trace_step(10,0);
    mock_a.ODR|=1U<<9;for(unsigned i=0;i<3;i++)trace_step(10,0);
    mock_a.ODR&=~(1U<<9);mock_c.ODR&=~(1U<<7);for(unsigned i=0;i<110;i++)trace_step(10,0);
    mock_a.ODR|=1U<<9;mock_c.ODR|=1U<<7;for(unsigned i=0;i<3;i++)trace_step(10,0);
    mock_a.ODR&=~(1U<<8);mock_b.ODR&=~(1U<<6);for(unsigned i=0;i<3;i++)trace_step(10,0);
    mock_a.ODR|=1U<<8;mock_b.ODR|=1U<<6;for(unsigned i=0;i<3;i++)trace_step(10,0);
    trace_step(10,1);trace_step(10,1); /* Amber -> Green -> Night */
    trace_step(10,2);trace_step(10,2); /* Warning / blink */
    now_ms=UINT32_MAX-300;for(unsigned i=0;i<80;i++)trace_step(10,0);
}
static void device_fault_trace(void) {
    reset_sch();bus_fail=mock_bus_busy=0;
    const uint8_t frame[]={0x18,0x80,0,0x06,0,0,0x23};memcpy(sensor_frame,frame,7);
    Task_DHT20_Trigger();device_dump();ticks(9);SCH_Dispatch_Tasks();device_dump();ticks(1);SCH_Dispatch_Tasks();device_dump();
    sensor_frame[6]^=1;Task_DHT20_Trigger();ticks(10);SCH_Dispatch_Tasks();device_dump();
    Task_DHT20_Trigger();ticks(10);SCH_Dispatch_Tasks();device_dump();
    sensor_frame[6]^=1;Task_DHT20_Trigger();ticks(10);SCH_Dispatch_Tasks();device_dump();
    mock_bus_busy=1;Task_DHT20_Trigger();device_dump();mock_bus_busy=0;
    bus_fail=1;Task_DHT20_Trigger();device_dump();bus_fail=0;
    for(unsigned i=0;i<SCH_MAX_TASKS;i++)assert(SCH_Add_Task(a,1000,0));
    Task_DHT20_Trigger();device_dump();reset_sch();Task_DHT20_Trigger();ticks(10);SCH_Dispatch_Tasks();device_dump();
    lcd_write_row_padded(0,"fault row zero");lcd_write_row_padded(1,"fault row one");
    for(unsigned i=0;i<32;i++)LCD_Service();device_dump();
    now_ms=UINT32_MAX-100;fault_latency_ms=3;bus_fail=1;lcd_write_row_padded(0,"cursor failed");LCD_Service();device_dump();
    bus_fail=0;now_ms+=499;LCD_Service();device_dump();now_ms++;LCD_Service();device_dump();
    now_ms+=500;for(unsigned i=0;i<32;i++)LCD_Service();
    lcd_write_row_padded(0,"data failed");fault_tx_nth=tx_calls+2;LCD_Service();device_dump();
    fault_tx_nth=0;now_ms+=500;LCD_Service();device_dump();fault_latency_ms=0;
}
'''
outputs=[]
for label,source_root,composed in [('m5',base,False),('m6',root,True)]:
 text=trace.replace('TEST_SYSTEM_PATH',(root/'tests/controller_trace_fixture.h' if composed else source_root/'tests/test_system.c').as_posix())
 if composed:text=text.replace('    now_ms+=ms;timer_run();button_reading();','    if(!buttons) { now_ms+=ms;assert(TrafficController_Update(&controller)==TC_OK);trace_dump();return; }\n    now_ms+=ms;timer_run();button_reading();')
 text=text.replace('int main(void) {',extra+'\nint main(void) {').replace('    return 0;\n}', '    physical_inputs_trace();\n    device_fault_trace();\n    return 0;\n}')
 harness=work/(label+'_trace.c');harness.write_text(text)
 incs=['Core/Inc']+[str(p.relative_to(source_root)) for p in (source_root/'Libraries').glob('*/Inc')]
 sources=sorted(source_root.glob('Libraries/*/Src/*.c'))
 if composed:incs+=['Application/Inc'];sources+=sorted(root.glob('Application/Src/*.c'))
 else:incs+=['tests/mocks'];sources+=[source_root/f'Core/Src/{name}.c' for name in ['scheduler_platform','digital_input_stm32','device_io_stm32']]
 exe=work/(label+'_trace.exe')
 subprocess.run([args.cc,'-std=c99','-Wall','-Wextra','-Werror','-Wno-misleading-indentation','-DTRACE_M4',*(['-DTRACE_COMPOSED'] if composed else []),*['-I'+str(source_root/inc) for inc in incs],str(harness),*map(str,sources),'-o',str(exe)],cwd=root,check=True)
 result=subprocess.check_output([str(exe)],cwd=root);(work/(label+'.txt')).write_bytes(result);outputs.append(result.splitlines())
if outputs[0]!=outputs[1]:
 for i,(left,right) in enumerate(zip(outputs[0],outputs[1])):
  if left!=right:raise AssertionError(f'M5/M6 mismatch at line {i}:\nM5 {left!r}\nM6 {right!r}')
 raise AssertionError('Different trace lengths')
print(f'M5/M6 differential PASS: 6259 original snapshots + physical hold/repeat/simultaneous/wrap inputs + sensor/scheduler/LCD fault observations, {len(outputs[0])} matching lines')
assert hashlib.sha256(b"\n".join(outputs[1][:6259])).hexdigest()=='1b7cae6b0d856721d2f8cd72a6b8ff59fa84f28822a79be027f452dca283a22d'
print('M3/M5/M6 original 6259-snapshot observation hash preserved')

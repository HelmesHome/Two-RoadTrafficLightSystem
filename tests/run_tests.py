"""Run from repository root: python tests/run_tests.py [--cc gcc]."""
from pathlib import Path
import argparse, subprocess, sys
import xml.etree.ElementTree as ET
root=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--cc',default='gcc');p.add_argument('--sanitize',action='store_true',help='Use ASan/UBSan for standalone Scheduler/Button/FSM tests (requires runtimes)');args=p.parse_args()
out=root/'build/host';out.mkdir(parents=True,exist_ok=True)
library_inc='-ILibraries/SoftwareTimer/Inc'
library_src='Libraries/SoftwareTimer/Src/sw_timer.c'
# Portable executables have no Core, HAL mock or CMSIS include path at all.
for source, name in [('tests/test_sw_timer.c','test_sw_timer'),
                     ('Libraries/SoftwareTimer/examples/standalone.c','timer_example')]:
 subprocess.run([args.cc,'-std=c99','-pedantic','-Wall','-Wextra','-Werror',library_inc,source,library_src,'-o',str(out/(name+'.exe'))],cwd=root,check=True)
 subprocess.run([str(out/(name+'.exe'))],cwd=root,check=True)
subprocess.run([args.cc,'-std=c11','-Wall','-Wextra','-Werror','-Itests/mocks','-Itests/legacy/Core/Inc','-ICore/Inc',library_inc,'tests/test_timer_adapter.c','tests/legacy/Core/Src/software_timer.c',library_src,'-o',str(out/'test_timer_adapter.exe')],cwd=root,check=True)
subprocess.run([str(out/'test_timer_adapter.exe')],cwd=root,check=True)
subprocess.run([args.cc,'-std=c11','-Wall','-Wextra','-Werror','-Wno-misleading-indentation','-g','-Itests/mocks','-Itests/legacy/Core/Inc','-ICore/Inc',library_inc,'tests/test_system.c',library_src,'-ILibraries/Scheduler/Inc','Libraries/Scheduler/Src/reusable_scheduler.c','Core/Src/scheduler_platform.c','-ILibraries/Button/Inc','-ILibraries/DigitalInput/Inc','Libraries/Button/Src/reusable_button.c','Core/Src/digital_input_stm32.c','-ILibraries/FSM/Inc','Libraries/FSM/Src/reusable_fsm.c','-ILibraries/DeviceIO/Inc','-ILibraries/DHT20/Inc','Libraries/DHT20/Src/reusable_dht20.c','Core/Src/device_io_stm32.c','-ILibraries/LCD1602/Inc','Libraries/LCD1602/Src/reusable_lcd1602.c','-ILibraries/TrafficPair/Inc','Libraries/TrafficPair/Src/traffic_pair.c','-o',str(out/'test_system.exe')],cwd=root,check=True)
subprocess.run([str(out/'test_system.exe')],cwd=root,check=True)
# Scheduler executables intentionally have no platform or mock include paths.
scheduler_checks=['-fsanitize=address,undefined','-fno-omit-frame-pointer','-g'] if args.sanitize else []
for source, name in [('tests/test_reusable_scheduler.c','test_reusable_scheduler'),
                     ('Libraries/Scheduler/examples/standalone.c','scheduler_example')]:
 subprocess.run([args.cc,'-std=c99','-pedantic','-Wall','-Wextra','-Werror',*scheduler_checks,'-ILibraries/Scheduler/Inc',source,'Libraries/Scheduler/Src/reusable_scheduler.c','-o',str(out/(name+'.exe'))],cwd=root,check=True)
 subprocess.run([str(out/(name+'.exe'))],cwd=root,check=True)
subprocess.run([args.cc,'-std=c11','-Wall','-Wextra','-Werror','-Wno-misleading-indentation','-Itests/mocks','-Itests/legacy/Core/Inc','-ICore/Inc','-ILibraries/Scheduler/Inc','tests/test_scheduler_adapter.c','tests/legacy/Core/Src/scheduler.c','Core/Src/scheduler_platform.c','Libraries/Scheduler/Src/reusable_scheduler.c','-o',str(out/'test_scheduler_adapter.exe')],cwd=root,check=True)
subprocess.run([str(out/'test_scheduler_adapter.exe')],cwd=root,check=True)
print('SCH-R26 legacy application compatibility: PASS (existing system assertions retained)')
# Button executables do not need HAL, CMSIS, a clock, or a Scheduler.
for source, name in [('tests/test_reusable_button.c','test_reusable_button'),
                     ('Libraries/Button/examples/standalone.c','button_example')]:
 subprocess.run([args.cc,'-std=c99','-pedantic','-Wall','-Wextra','-Werror',*scheduler_checks,'-ILibraries/Button/Inc','-ILibraries/DigitalInput/Inc',source,'Libraries/Button/Src/reusable_button.c','-o',str(out/(name+'.exe'))],cwd=root,check=True)
 subprocess.run([str(out/(name+'.exe'))],cwd=root,check=True)
subprocess.run([args.cc,'-std=c11','-Wall','-Wextra','-Werror','-Itests/mocks','-Itests/legacy/Core/Inc','-ICore/Inc','-ILibraries/Button/Inc','-ILibraries/DigitalInput/Inc','tests/test_button_adapter.c','tests/legacy/Core/Src/button.c','Core/Src/digital_input_stm32.c','Libraries/Button/Src/reusable_button.c','-o',str(out/'test_button_adapter.exe')],cwd=root,check=True)
subprocess.run([str(out/'test_button_adapter.exe')],cwd=root,check=True)
subprocess.run([args.cc,'-std=c99','-pedantic','-Wall','-Wextra','-Werror','-ILibraries/Button/Inc','-ILibraries/DigitalInput/Inc','-ILibraries/Scheduler/Inc','Libraries/Button/examples/scheduler_poll.c','Libraries/Button/Src/reusable_button.c','Libraries/Scheduler/Src/reusable_scheduler.c','-o',str(out/'button_scheduler_example.exe')],cwd=root,check=True)
subprocess.run([str(out/'button_scheduler_example.exe')],cwd=root,check=True)
for source, name in [('tests/test_reusable_fsm.c','test_reusable_fsm'),
                     ('Libraries/FSM/examples/standalone.c','fsm_example')]:
 subprocess.run([args.cc,'-std=c99','-pedantic','-Wall','-Wextra','-Werror',*scheduler_checks,'-ILibraries/FSM/Inc',source,'Libraries/FSM/Src/reusable_fsm.c','-o',str(out/(name+'.exe'))],cwd=root,check=True)
 subprocess.run([str(out/(name+'.exe'))],cwd=root,check=True)
subprocess.run([sys.executable,str(root/'tests/run_mode_differential.py'),'--cc',args.cc],cwd=root,check=True)
probe=out/'mode_projection_must_be_read_only.c'
probe.write_text('#include "global.h"\nvoid forbidden(void) { system_mode = 2; }\n')
rejected=subprocess.run([args.cc,'-std=c11','-fsyntax-only','-Itests/mocks','-Itests/legacy/Core/Inc','-ICore/Inc',str(probe)],cwd=root,text=True,capture_output=True)
assert rejected.returncode != 0 and 'lvalue' in rejected.stderr
print('Read-only mode projection compile rejection: PASS')
probe=out/'sensor_view_must_be_read_only.c'
probe.write_text('#include "dht20.h"\nvoid forbidden(void) { DHT20_Data.valid = 1; }\n')
rejected=subprocess.run([args.cc,'-std=c11','-fsyntax-only','-Itests/mocks','-Itests/legacy/Core/Inc','-ICore/Inc','-ILibraries/DeviceIO/Inc','-ILibraries/DHT20/Inc',str(probe)],cwd=root,text=True,capture_output=True)
assert rejected.returncode != 0 and 'read-only' in rejected.stderr
print('Read-only sensor view compile rejection: PASS')
subprocess.run([args.cc,'-std=c99','-pedantic','-Wall','-Wextra','-Werror','-Wno-misleading-indentation','-ILibraries/DeviceIO/Inc','-ILibraries/DHT20/Inc','-Itests','tests/test_reusable_dht20.c','Libraries/DHT20/Src/reusable_dht20.c','-o',str(out/'test_reusable_dht20.exe')],cwd=root,check=True)
subprocess.run([str(out/'test_reusable_dht20.exe')],cwd=root,check=True)
subprocess.run([args.cc,'-std=c99','-pedantic','-Wall','-Wextra','-Werror','-ILibraries/DeviceIO/Inc','-ILibraries/LCD1602/Inc','-Itests','tests/test_reusable_lcd1602.c','Libraries/LCD1602/Src/reusable_lcd1602.c','-o',str(out/'test_reusable_lcd1602.exe')],cwd=root,check=True)
subprocess.run([str(out/'test_reusable_lcd1602.exe')],cwd=root,check=True)
subprocess.run([args.cc,'-std=c99','-pedantic','-Wall','-Wextra','-Werror','-ILibraries/DeviceIO/Inc','-ILibraries/TrafficPair/Inc','tests/test_traffic_pair.c','Libraries/TrafficPair/Src/traffic_pair.c','-o',str(out/'test_traffic_pair.exe')],cwd=root,check=True)
subprocess.run([str(out/'test_traffic_pair.exe')],cwd=root,check=True)
subprocess.run([args.cc,'-std=c11','-Wall','-Wextra','-Werror','-Itests/mocks','-Itests/legacy/Core/Inc','-ICore/Inc','-ILibraries/DeviceIO/Inc','tests/test_device_io_stm32.c','Core/Src/device_io_stm32.c','-o',str(out/'test_device_io.exe')],cwd=root,check=True)
subprocess.run([str(out/'test_device_io.exe')],cwd=root,check=True)
subprocess.run([args.cc,'-std=c99','-pedantic','-Wall','-Wextra','-Werror','-ILibraries/DeviceIO/Inc','-ILibraries/DHT20/Inc','-ILibraries/LCD1602/Inc','Libraries/DeviceIO/examples/environment_display.c','Libraries/DHT20/Src/reusable_dht20.c','Libraries/LCD1602/Src/reusable_lcd1602.c','-o',str(out/'environment_display.exe')],cwd=root,check=True)
subprocess.run([str(out/'environment_display.exe')],cwd=root,check=True)
s=(root/'Core/Src/main.c').read_text()
assert 'TrafficController_Init(&traffic_controller,&config)' in s
assert 'Scheduler_UpdateISR(&runtime_scheduler)' in s
assert s.index('board_all_red();',s.index('static void MX_GPIO_Init(void)\n{')) < s.index('HAL_GPIO_Init(GPIOB')
assert 'HAL_I2C_' not in ''.join(p.read_text() for p in root.glob('Application/Src/*.c'))
t=(root/'Core/Src/device_io_stm32.c').read_text();assert t.count('->BSRR =')==1
print('M6 composition / startup all-red / portable application / single BSRR site: PASS')
subprocess.run([sys.executable,str(root/'tests/run_controller_tests.py'),args.cc],cwd=root,check=True)
subprocess.run([sys.executable,str(root/'tests/run_controller_differential.py'),'--cc',args.cc],cwd=root,check=True)

# Both managed configurations must discover the library, not its example main.
for config in ET.parse(root/'.cproject').getroot().findall('.//cconfiguration'):
 entries={entry.get('name') for entry in config.findall('.//sourceEntries/entry')}
 includes={value.get('value') for value in config.findall('.//listOptionValue')}
 assert 'Application/Src' in entries
 assert '../Application/Inc' in includes
 assert not any(entry and 'legacy' in entry for entry in entries)
 assert 'Libraries/SoftwareTimer/Src' in entries
 assert '../Libraries/SoftwareTimer/Inc' in includes
 assert 'Libraries/Scheduler/Src' in entries
 assert '../Libraries/Scheduler/Inc' in includes
 assert 'Libraries/Button/Src' in entries
 assert 'Libraries/FSM/Src' in entries
 assert '../Libraries/FSM/Inc' in includes
 assert '../Libraries/DeviceIO/Inc' in includes
 assert '../Libraries/DHT20/Inc' in includes
 assert 'Libraries/DHT20/Src' in entries
 assert '../Libraries/LCD1602/Inc' in includes
 assert 'Libraries/LCD1602/Src' in entries
 assert '../Libraries/TrafficPair/Inc' in includes
 assert 'Libraries/TrafficPair/Src' in entries
 assert '../Libraries/Button/Inc' in includes
 assert '../Libraries/DigitalInput/Inc' in includes
 assert not any(entry and 'examples' in entry for entry in entries)
print('CubeIDE Debug/Release M1-M6 include/source entries: PASS')

subprocess.run([sys.executable,str(root/'examples/environment_monitor/run.py'),'--cc',args.cc],cwd=root,check=True)

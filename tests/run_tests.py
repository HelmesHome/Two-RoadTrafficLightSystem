"""Run from repository root: python tests/run_tests.py [--cc gcc]."""
from pathlib import Path
import argparse, subprocess
import xml.etree.ElementTree as ET
root=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--cc',default='gcc');args=p.parse_args()
out=root/'build/host';out.mkdir(parents=True,exist_ok=True)
library_inc='-ILibraries/SoftwareTimer/Inc'
library_src='Libraries/SoftwareTimer/Src/sw_timer.c'
# Portable executables have no Core, HAL mock or CMSIS include path at all.
for source, name in [('tests/test_sw_timer.c','test_sw_timer'),
                     ('Libraries/SoftwareTimer/examples/standalone.c','timer_example')]:
 subprocess.run([args.cc,'-std=c99','-pedantic','-Wall','-Wextra','-Werror',library_inc,source,library_src,'-o',str(out/(name+'.exe'))],cwd=root,check=True)
 subprocess.run([str(out/(name+'.exe'))],cwd=root,check=True)
subprocess.run([args.cc,'-std=c11','-Wall','-Wextra','-Werror','-Itests/mocks','-ICore/Inc',library_inc,'tests/test_timer_adapter.c','Core/Src/software_timer.c',library_src,'-o',str(out/'test_timer_adapter.exe')],cwd=root,check=True)
subprocess.run([str(out/'test_timer_adapter.exe')],cwd=root,check=True)
subprocess.run([args.cc,'-std=c11','-Wall','-Wextra','-Werror','-Wno-misleading-indentation','-g','-Itests/mocks','-ICore/Inc',library_inc,'tests/test_system.c',library_src,'-o',str(out/'test_system.exe')],cwd=root,check=True)
subprocess.run([str(out/'test_system.exe')],cwd=root,check=True)
s=(root/'Core/Src/main.c').read_text()
assert s.index('traffic_set_pair(TL_PAIR_ALL_RED);',s.index('static void MX_GPIO_Init(void)\n{')) < s.index('HAL_GPIO_Init(GPIOB')
assert 'if (!((system_mode >= 3 && system_mode <= 5) && fsm_tuning_is_error_wait()))' in s
for f in root.glob('Core/Src/fsm_*.c'):
 assert 'HAL_GPIO_' not in f.read_text() and 'HAL_I2C_' not in f.read_text()
t=(root/'Core/Src/traffic_light.c').read_text();assert t.count('->BSRR =')==1 and 'HAL_GPIO_WritePin' not in t
print('Static startup / environment guard / FSM driver boundaries / single BSRR site: PASS')

# Both managed configurations must discover the library, not its example main.
for config in ET.parse(root/'.cproject').getroot().findall('.//cconfiguration'):
 entries={entry.get('name') for entry in config.findall('.//sourceEntries/entry')}
 includes={value.get('value') for value in config.findall('.//listOptionValue')}
 assert 'Libraries/SoftwareTimer/Src' in entries
 assert '../Libraries/SoftwareTimer/Inc' in includes
 assert not any(entry and 'examples' in entry for entry in entries)
print('CubeIDE Debug/Release SoftwareTimer include/source entries: PASS')

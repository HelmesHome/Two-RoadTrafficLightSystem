"""Run from repository root: python tests/run_tests.py [--cc gcc]."""
from pathlib import Path
import argparse, subprocess
root=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--cc',default='gcc');args=p.parse_args()
out=root/'build/host';out.mkdir(parents=True,exist_ok=True)
subprocess.run([args.cc,'-std=c11','-Wall','-Wextra','-Werror','-Wno-misleading-indentation','-g','-Itests/mocks','-ICore/Inc','tests/test_system.c','-o',str(out/'test_system.exe')],cwd=root,check=True)
subprocess.run([str(out/'test_system.exe')],cwd=root,check=True)
s=(root/'Core/Src/main.c').read_text()
assert s.index('traffic_set_pair(TL_PAIR_ALL_RED);',s.index('static void MX_GPIO_Init(void)\n{')) < s.index('HAL_GPIO_Init(GPIOB')
assert 'if (!((system_mode >= 3 && system_mode <= 5) && fsm_tuning_is_error_wait()))' in s
for f in root.glob('Core/Src/fsm_*.c'):
 assert 'HAL_GPIO_' not in f.read_text() and 'HAL_I2C_' not in f.read_text()
t=(root/'Core/Src/traffic_light.c').read_text();assert t.count('->BSRR =')==1 and 'HAL_GPIO_WritePin' not in t
print('Static startup / environment guard / FSM driver boundaries / single BSRR site: PASS')

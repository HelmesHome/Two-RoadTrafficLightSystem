"""Build/run the portable example without Core/Application/HAL/CMSIS paths."""
from pathlib import Path
import argparse,subprocess
root=Path(__file__).resolve().parents[2]
p=argparse.ArgumentParser();p.add_argument('--cc',default='gcc');args=p.parse_args()
names=['SoftwareTimer','Scheduler','Button','FSM','DHT20','LCD1602']
includes=[root/'Libraries'/name/'Inc' for name in names+['DeviceIO','DigitalInput']]
sources=[str(p) for name in names for p in (root/'Libraries'/name/'Src').glob('*.c')]
out=root/'build/examples/environment_monitor';out.mkdir(parents=True,exist_ok=True)
exe=out/'environment_monitor.exe'
subprocess.run([args.cc,'-std=c99','-pedantic','-Wall','-Wextra','-Werror',*['-I'+str(p) for p in includes],str(Path(__file__).with_name('main.c')),*sources,'-o',str(exe)],cwd=root,check=True)
subprocess.run([str(exe)],cwd=root,check=True)

"""Portable composed application: no STM32/mock HAL include directory."""
from pathlib import Path
import subprocess,sys
root=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(root/'tools'))
cc=sys.argv[1] if len(sys.argv)>1 else 'gcc'
incs=['Application/Inc','Core/Inc','tests']+[str(p.relative_to(root)) for p in (root/'Libraries').glob('*/Inc')]
sources=sorted(root.glob('Application/Src/*.c'))+sorted(root.glob('Libraries/*/Src/*.c'))
exe=root/'build/host/test_traffic_controller.exe';exe.parent.mkdir(parents=True,exist_ok=True)
subprocess.run([cc,'-std=c99','-pedantic','-Wall','-Wextra','-Werror',*['-I'+i for i in incs],'tests/test_traffic_controller.c',*map(str,sources),'-o',str(exe)],cwd=root,check=True)
subprocess.run([str(exe)],cwd=root,check=True)

exe=root/'build/host/test_controller_lifecycle.exe'
subprocess.run([cc,'-std=c99','-pedantic','-Wall','-Wextra','-Werror',*['-I'+i for i in incs],'tests/test_controller_lifecycle.c',*map(str,sources),'-o',str(exe)],cwd=root,check=True)
subprocess.run([str(exe)],cwd=root,check=True)

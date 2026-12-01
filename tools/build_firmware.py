"""Isolated STM32 build. Does not modify CubeIDE Debug/ or generated makefiles.
Usage: python tools/build_firmware.py --cc C:/.../bin/arm-none-eabi-gcc.exe
"""
from pathlib import Path
import argparse, json, shutil, subprocess
default_root=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--cc',default='arm-none-eabi-gcc');p.add_argument('--source-root',type=Path,default=default_root);args=p.parse_args()
root=args.source_root.resolve()
cc=shutil.which(args.cc) or args.cc
out=root/'build/firmware';out.mkdir(parents=True,exist_ok=True)
flags=['-mcpu=cortex-m3','-mthumb','-mfloat-abi=soft','-std=gnu11','-g3','-O0','-DDEBUG','-DUSE_HAL_DRIVER','-DSTM32F103xB','-ffunction-sections','-fdata-sections','-Wall','-Wextra','--specs=nano.specs']
for inc in ['Core/Inc','Application/Inc','Libraries/SoftwareTimer/Inc','Libraries/Scheduler/Inc','Libraries/Button/Inc','Libraries/FSM/Inc','Libraries/DeviceIO/Inc','Libraries/DHT20/Inc','Libraries/LCD1602/Inc','Libraries/TrafficPair/Inc','Libraries/DigitalInput/Inc','Drivers/STM32F1xx_HAL_Driver/Inc','Drivers/STM32F1xx_HAL_Driver/Inc/Legacy','Drivers/CMSIS/Device/ST/STM32F1xx/Include','Drivers/CMSIS/Include']:
 flags+=['-I'+str(root/inc)]
names=['hal','hal_cortex','hal_dma','hal_exti','hal_flash','hal_flash_ex','hal_gpio','hal_gpio_ex','hal_i2c','hal_pwr','hal_rcc','hal_rcc_ex','hal_tim','hal_tim_ex','hal_uart']
sources=sorted(root.glob('Core/Src/*.c'))+sorted(root.glob('Application/Src/*.c'))+sorted(root.glob('Libraries/SoftwareTimer/Src/*.c'))+sorted(root.glob('Libraries/Scheduler/Src/*.c'))+sorted(root.glob('Libraries/Button/Src/*.c'))+sorted(root.glob('Libraries/FSM/Src/*.c'))+sorted(root.glob('Libraries/DHT20/Src/*.c'))+sorted(root.glob('Libraries/LCD1602/Src/*.c'))+sorted(root.glob('Libraries/TrafficPair/Src/*.c'))+[root/f'Drivers/STM32F1xx_HAL_Driver/Src/stm32f1xx_{n}.c' for n in names]+[root/'Core/Startup/startup_stm32f103rbtx.s']
assert len(sources)==len(set(sources)), 'Duplicate production source'
assert len(sources)==len({source.stem for source in sources}), 'Duplicate object basename'
objects=[]
commands=[]
with (out/'build.log').open('w') as log:
 def run(cmd):
  commands.append(list(map(str,cmd)))
  r=subprocess.run(list(map(str,cmd)),cwd=root,text=True,stdout=subprocess.PIPE,stderr=subprocess.STDOUT)
  log.write(r.stdout);log.flush()
  if r.stdout: print(r.stdout,end='')
  r.check_returncode()
 run([cc,'--version'])
 for src in sources:
  obj=out/(src.stem+'.o');objects.append(obj)
  run([cc,*flags,'-c',src,'-o',obj])
 elf=out/'traffic_light.elf'
 run([cc,*objects,'-mcpu=cortex-m3','-mthumb','-mfloat-abi=soft','-T'+str(root/'STM32F103RBTX_FLASH.ld'),'--specs=nosys.specs','--specs=nano.specs','-Wl,--gc-sections','-Wl,-Map='+str(out/'traffic_light.map'),'-static','-u','_printf_float','-Wl,--start-group','-lc','-lm','-Wl,--end-group','-o',elf])
 run([str(Path(cc).with_name('arm-none-eabi-size.exe' if str(cc).endswith('.exe') else 'arm-none-eabi-size')),elf])
 run([str(Path(cc).with_name('arm-none-eabi-objcopy.exe' if str(cc).endswith('.exe') else 'arm-none-eabi-objcopy')),'-O','binary',elf,out/'traffic_light.bin'])
 (out/'commands.json').write_text(json.dumps({'sources':[src.relative_to(root).as_posix() for src in sources],'commands':commands},indent=2))
 print(f'BUILD PASS: {len(sources)} translation units; {elf}')

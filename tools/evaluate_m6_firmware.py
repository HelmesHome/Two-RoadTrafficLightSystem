"""Target-only section/symbol/sizeof/stack estimates; artifacts remain in build/."""
from pathlib import Path
import argparse,json,re,shutil,subprocess
root=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--cc',required=True);p.add_argument('--baseline',default='build/m6-baseline/traffic_light.elf');args=p.parse_args()
cc=Path(shutil.which(args.cc) or args.cc);suffix='.exe' if cc.suffix=='.exe' else ''
def run(tool,*arguments):return subprocess.check_output([str(cc.with_name('arm-none-eabi-'+tool+suffix)),*map(str,arguments)],cwd=root,text=True)
out=root/'build/m6-resource';out.mkdir(parents=True,exist_ok=True)
def symbols(path):
 text=run('nm','-S','--size-sort',path)
 return {m[4]:{'address':m[1],'bytes':int(m[2],16),'kind':m[3]} for line in text.splitlines() if (m:=re.fullmatch(r'([0-9a-fA-F]+)\s+([0-9a-fA-F]+)\s+(\w)\s+(\S+)',line))}
def sections(path):
 text=run('size','-A',path);result={}
 for line in text.splitlines():
  if m:=re.fullmatch(r'(\.\S+)\s+(\d+)\s+\d+',line):result[m[1]]=int(m[2])
 aggregate=run('size',path).splitlines()[1].split()
 return {'gnu':list(map(int,aggregate[:3])),'sections':result}
final=root/'build/firmware/traffic_light.elf';before=symbols(args.baseline);after=symbols(final)
for name in ['legacy_callbacks','legacy_scheduler','legacy_tasks','sw_timers','app_buttons','application_sensor','application_display','application_traffic','application_i2c','mode_fsm','mode_context','system_mode','red_duration','green_duration','amber_duration','sensor_configured','display_configured','traffic_configured']:
 assert name not in after,f'Obsolete production singleton linked: {name}'
types=['TrafficController','TrafficControllerConfig','TrafficTiming','AutomaticContext','ManualContext','TuningContext','NightContext','TrafficPresenter','ModeContext','Scheduler','SchedulerTask','STM32I2CBus','STM32TrafficOutput','STM32DigitalInput']
probe=out/'sizes.c';probe.write_text('#include "traffic_controller.h"\n#include "device_io_stm32.h"\n#include "digital_input_stm32.h"\n'+''.join(f'char size_{name}[sizeof({name})];\n' for name in types))
includes=['Application/Inc','Core/Inc',*[str(p.relative_to(root)) for p in (root/'Libraries').glob('*/Inc')],'Drivers/STM32F1xx_HAL_Driver/Inc','Drivers/CMSIS/Device/ST/STM32F1xx/Include','Drivers/CMSIS/Include']
flags=['-mcpu=cortex-m3','-mthumb','-mfloat-abi=soft','-std=gnu11','-O0','-g3','-DDEBUG','-DSTM32F103xB','-DUSE_HAL_DRIVER','-ffunction-sections','-fdata-sections','--specs=nano.specs',*['-I'+str(root/i) for i in includes]]
subprocess.run([str(cc),*flags,'-c',str(probe),'-o',str(out/'sizes.o')],cwd=root,check=True)
sizes={key.removeprefix('size_'):v['bytes'] for key,v in symbols(out/'sizes.o').items()}
for source in [*root.glob('Application/Src/*.c'),root/'Core/Src/main.c']:
 subprocess.run([str(cc),*flags,'-fstack-usage','-c',str(source),'-o',str(out/(source.stem+'.o'))],cwd=root,check=True)
stack=[]
for file in out.glob('*.su'):
 for line in file.read_text().splitlines():
  info,size,kind=line.split('\t');stack.append({'function':info.rsplit(':',1)[-1],'bytes':int(size),'kind':kind})
stack.sort(key=lambda row:row['bytes'],reverse=True)
report={'baseline':sections(args.baseline),'final':sections(final),'sizeof':sizes,'storage':{name:after[name] for name in ['traffic_controller','runtime_scheduler','runtime_tasks','board_i2c','board_outputs','board_inputs','mode_states','hi2c1','htim2','huart2']},'removed_bridge_bytes':before['legacy_callbacks']['bytes'],'stack_frames':stack}
(out/'report.json').write_text(json.dumps(report,indent=2))
print(json.dumps(report,indent=2))
print('M6 target obsolete-storage rejection / named ownership / sizeof PASS; stack frames are compiler estimates, not measured peak usage')

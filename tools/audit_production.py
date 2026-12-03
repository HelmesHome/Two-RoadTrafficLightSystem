"""Production source/config/target evidence; no electrical verification."""
from pathlib import Path
import argparse,json,re,subprocess,xml.etree.ElementTree as ET
root=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--cc',required=True);p.add_argument('--build-dir',type=Path,default=root/'build/firmware');args=p.parse_args()
build=args.build_dir.resolve();manifest=json.loads((build/'commands.json').read_text());sources=[name.replace('\\','/') for name in manifest['sources']]
assert len(sources)==40 and len(sources)==len(set(sources))==len({Path(s).stem for s in sources})
assert all(s.startswith(('Core/','Application/','Libraries/','Drivers/')) for s in sources)
assert not any('legacy' in s or 'examples' in s for s in sources)
required={'Core','Drivers','Application/Src',*[str(p.relative_to(root)).replace('\\','/') for p in (root/'Libraries').glob('*/Src')]}
for config in ET.parse(root/'.cproject').getroot().findall('.//cconfiguration'):
 entries={e.get('name') for e in config.findall('.//sourceEntries/entry')}
 includes={e.get('value') for e in config.findall('.//listOptionValue')}
 assert entries==required,(entries,required)
 assert all('../'+str(p.relative_to(root)).replace('\\','/') in includes for p in (root/'Libraries').glob('*/Inc'))
 assert '../Application/Inc' in includes
for file in (root/'Libraries').rglob('*'):
 if file.suffix in ['.c','.h'] and 'examples' not in file.parts:
  text=re.sub(r'/\*[\s\S]*?\*/|//[^\n]*','',file.read_text())
  assert not re.search(r'\b(malloc|calloc|realloc|free|uart_log|HAL_\w+|hi2c1)\s*\(',text),file
  assert not re.search(r'#include\s+"(?:traffic_controller|global|main|uart_log)\.h"',text),file
for file in (root/'Application/Src').glob('*.c'):
 text=re.sub(r'/\*[\s\S]*?\*/|//[^\n]*','',file.read_text())
 assert not re.search(r'^static (?!const)(?!inline)[^\n(]+[=;]',text,re.M),file
 assert not re.search(r'\b(system_mode|current_controller|HAL_\w+)\b',text),file
mode=(root/'Application/Src/traffic_modes.c').read_text();assert 'static const FSMState mode_states[6]' in mode
platform=(root/'Core/Src/device_io_stm32.c').read_text();assert platform.count('->BSRR =')==1
main=(root/'Core/Src/main.c').read_text();assert 'Scheduler_UpdateISR(&runtime_scheduler)' in main
for scope in ['Drivers',':(glob)Libraries/**/Src/*.c',':(glob)Libraries/**/Inc/*.h',':(glob)**/*.ioc','Core/Src/main.c']:
 assert not subprocess.check_output(['git','diff','544c573','--',scope],cwd=root),scope
cc=Path(args.cc);tool=lambda name:cc.with_name('arm-none-eabi-'+name+cc.suffix)
nm=subprocess.check_output([str(tool('nm')),'-S',str(build/'traffic_light.elf')],text=True)
for symbol in ['legacy_callbacks','legacy_scheduler','legacy_tasks','app_buttons','sw_timers','application_sensor','application_display','application_traffic','current_controller','system_mode']:
 assert not re.search(r'\b'+symbol+r'$',nm,re.M),symbol
assembly=subprocess.check_output([str(tool('objdump')),'-d','--disassemble=Scheduler_UpdateISR',str(build/'traffic_light.elf')],text=True)
assert '<Scheduler_UpdateISR>' in assembly
assert not re.search(r'\bblx?\b|\bb(?:eq|ne|hi|ls|cc|cs|pl|mi|gt|ge|lt|le|)\.?(?:n|w)?\s+[0-9a-f]',assembly),assembly
report={'translation_units':len(sources),'managed_configs':'Debug and Release checked','old_storage':'absent','immutable_modes':6,'generic_boundaries':'checked','single_bsrr_source_site':True,'isr_disassembly':assembly,'limitations':'source/build/mock evidence only; no waveform/timing/readback claims'}
(root/'build/production-audit.json').write_text(json.dumps(report,indent=2))
print('Production audit PASS: native ownership/boundaries, both configs, 40 unique units, no legacy/example mains, constant-work ISR disassembly and one BSRR source site')

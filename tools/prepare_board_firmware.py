"""Freeze two immutable Git snapshots without checkout/branch switching.
Usage: python tools/prepare_board_firmware.py --cc <gcc> --framework-ref <hash> --verify-repeat
Artifacts are ignored under build/board-test. SOURCE_DATE_EPOCH and archive file
mtimes derive from each commit. Repeated builds use the same source paths.
"""
from pathlib import Path
import argparse,hashlib,io,json,os,shutil,subprocess,tarfile
root=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--cc',required=True);p.add_argument('--framework-ref',default='HEAD');p.add_argument('--stable-ref',default='3d948b23d4ccdc6a4b7c5af7f0f20fc82918609b');p.add_argument('--verify-repeat',action='store_true');args=p.parse_args()
cc=Path(shutil.which(args.cc) or args.cc).resolve();out=root/'build/board-test';out.mkdir(parents=True,exist_ok=True)
def git(*cmd):return subprocess.check_output(['git',*cmd],cwd=root)
def digest(path):return hashlib.sha256(path.read_bytes()).hexdigest()
recipe=root/'tools/build_firmware.py'
framework=git('rev-parse',args.framework_ref+'^{commit}').decode().strip()
assert git('show',framework+':tools/build_firmware.py')==recipe.read_bytes().replace(b'\r\n',b'\n'),'Build recipe differs from frozen source revision'
manifest={'framework_branch':'refactor/framework-development','recipe_commit':framework,'compiler':subprocess.check_output([str(cc),'--version'],text=True).splitlines()[0],'artifacts':{}}
for label,ref in [('framework',framework),('stable',args.stable_ref)]:
 sha=git('rev-parse',ref+'^{commit}').decode().strip();epoch=int(git('show','-s','--format=%ct',sha))
 snapshot=out/'sources'/label/sha;snapshot.mkdir(parents=True,exist_ok=True)
 payload=git('archive','--format=tar',sha);expected=set()
 with tarfile.open(fileobj=io.BytesIO(payload)) as archive:
  members=archive.getmembers()
  for member in members:
   target=(snapshot/member.name).resolve()
   assert target.is_relative_to(snapshot.resolve()),'Archive path escaped snapshot'
   if member.isfile():expected.add(member.name)
   elif not member.isdir():raise RuntimeError('Unsupported non-regular archive entry')
  for file in snapshot.rglob('*'):
   if file.is_file() and file.relative_to(snapshot).parts[0]!='build':
    assert file.relative_to(snapshot).as_posix() in expected,f'Unexpected snapshot file: {file}'
  for member in members:
   target=snapshot/member.name
   if member.isdir():target.mkdir(parents=True,exist_ok=True)
   else:
    target.parent.mkdir(parents=True,exist_ok=True);target.write_bytes(archive.extractfile(member).read());os.utime(target,(epoch,epoch))
 destination=out/'artifacts'/label/sha;destination.mkdir(parents=True,exist_ok=True)
 hashes=None
 for attempt in range(2 if args.verify_repeat else 1):
  env=os.environ.copy();env['SOURCE_DATE_EPOCH']=str(epoch)
  result=subprocess.run([os.sys.executable,str(recipe),'--cc',str(cc),'--source-root',str(snapshot)],cwd=root,env=env,text=True,stdout=subprocess.PIPE,stderr=subprocess.STDOUT)
  (destination/f'console-{attempt+1}.txt').write_text(result.stdout)
  if result.returncode:print(result.stdout);raise RuntimeError(f'{label} build failed')
  built=snapshot/'build/firmware';current={ext:digest(built/('traffic_light.'+ext)) for ext in ['elf','bin']}
  if hashes is not None:assert hashes==current,f'{label} repeat build differs'
  hashes=current
 for name in ['traffic_light.elf','traffic_light.bin','traffic_light.map','build.log','commands.json']:shutil.copyfile(built/name,destination/name)
 binpath=cc.with_name('arm-none-eabi-size'+cc.suffix)
 size=subprocess.check_output([str(binpath),str(destination/'traffic_light.elf')],text=True).splitlines()[1].split()
 files={name:{'path':str((destination/('traffic_light.'+name)).relative_to(root)),'sha256':hashes[name]} for name in ['elf','bin']}
 commands=json.loads((destination/'commands.json').read_text());warnings=[line for line in (destination/'build.log').read_text().splitlines() if 'warning:' in line]
 assert len(commands['sources'])==len(set(commands['sources']))
 assert all(not name.startswith(('tests/','examples/')) for name in commands['sources'])
 manifest['artifacts'][label]={'commit':sha,'source_date_epoch':epoch,'gnu_size':list(map(int,size[:3])),'translation_units':len(commands['sources']),'warnings':len(warnings),'repeat_identical':args.verify_repeat,'files':files}
 print(label,sha,current,'size',size[:3])
(out/'manifest.json').write_text(json.dumps(manifest,indent=2))
print('Frozen artifact manifest:',out/'manifest.json')

"""Prove both resize and real game execution without a D3D9 fallback."""
import os,subprocess,re,json
from pathlib import Path
root=Path(__file__).resolve().parents[1]

def execute(folder,profile,program,*args):
    path=root/'.runtime'/folder/program
    p=subprocess.run([root/'throttle','run',profile,path,*args], env=dict(os.environ,THROTTLE_DEBUG='+loaddll'),
                     stdout=subprocess.PIPE,stderr=subprocess.STDOUT,timeout=90)
    log=p.stdout.decode(errors='replace')
    (root/'.runtime'/f'{folder}-{program}.log').write_text(log)
    return p.returncode,log

code,stock=execute('game','verify','rotation.exe')
if code!=1 or 'SetRotation: not implemented' not in stock:
    raise RuntimeError('Stock renderer behavior changed, review the rotation workaround')
code,resize=execute('game11','verify','rotation.exe')
if code or not all('PASS direct3d11 '+size in resize for size in ('640x360','800x450')):
    raise RuntimeError(resize[-700:])
code,log=execute('game11','freedoom11','chocolate-doom.exe','-nogui','-nomouse','-nosound','-timedemo','demo1')
match=re.search(r'timed 2664 gametics in (\d+) realtics',log)
before=log[:match.start()] if match else log
loads=re.findall(r'build_module Loaded .*?([a-z0-9]+)\.dll"',before,re.I)
modules={name.lower() for name in loads}
if (not match or code not in (0,1,255) or 'd3d9' in modules or
    not {'d3d11','winemetal'}<=modules or re.search(r'Unloaded module .*d3d11\.dll',before,re.I)):
    raise RuntimeError(f'Expected D3D11 throughout timedemo. Check .runtime/game11-chocolate-doom.exe.log, exit {code}')
result=dict(stock_rotation_failed=True,patched_sizes=['640x360','800x450'],
            renderer='direct3d11',wine_metal=True,d3d9_loaded=False,ticks=2664,realtics=int(match[1]))
(root/'bench/rotation.json').write_text(json.dumps(result,indent=2)+'\n')
print(result)

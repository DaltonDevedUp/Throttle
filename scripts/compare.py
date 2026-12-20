"""Compare a Windows timedemo using an independent temporary CrossOver bottle."""
import os, json, re, statistics, subprocess, uuid
from pathlib import Path

root = Path(__file__).resolve().parents[1]
game = root/'.runtime/game'
cx = Path('/Applications/CrossOver.app/Contents/SharedSupport/CrossOver/bin')
bottle = ['--bottle', 'Throttle-Test-'+str(uuid.uuid4())]
args = [str(game/'chocolate-doom.exe'), '-iwad', 'freedoom-0.13.0/freedoom2.wad',
        '-window','-width','960','-height','720','-nograbmouse','-nomouse',
        '-nogui','-nosound','-timedemo','demo1']
commands = {'Throttle':[root/'throttle','run','verify'],
            'CrossOver':[cx/'wine',*bottle,'--workdir',str(game),'--wait']}
def run(runtime, pair):
    env = dict(os.environ, SDL_RENDER_DRIVER='direct3d')
    if pair==0:
        env.update(THROTTLE_DEBUG='+loaddll', WINEDEBUG='+loaddll')
    p = subprocess.run(commands[runtime]+args, cwd=game, env=env, stdout=subprocess.PIPE,
                       stderr=subprocess.STDOUT, timeout=90)
    log = p.stdout.decode(errors='replace')
    (root/'.runtime'/f'{runtime}-{pair}.log').write_text(log)
    # Chocolate Doom emits timedemo results via I_Error and may exit 255.
    match = re.search(r'timed (\d+) gametics in (\d+) realtics \(([\d.]+) fps\)',log)
    if p.returncode not in (0,1,255) or not match or int(match[1]) != 2664:
        raise RuntimeError(f'{runtime} failed: {p.returncode} {log[-700:]}')
    row = dict(runtime=runtime, pair=pair, ticks=int(match[1]), realtics=int(match[2]),
               fps=float(match[3]), exit=p.returncode)
    print(row,flush=True)
    return row

if __name__=='__main__':
    subprocess.run([cx/'cxbottle',*bottle,'--create','--template','win10_64',
                    '--param','EnvironmentVariables:CX_GRAPHICS_BACKEND=dxmt'],check=True)
    rows=[]
    try:
        for i in range(4):
            for name in list(commands)[::1 if i%2==0 else -1]:
                rows.append(run(name,i))
    finally:
        subprocess.run([cx/'cxbottle',*bottle,'--delete','--force'],check=True)
    for name in commands:
        print(name,statistics.median(r['fps'] for r in rows if r['runtime']==name and r['pair']))
    (root/'bench/game.jsonl').write_text(''.join(json.dumps(r)+'\n' for r in rows))

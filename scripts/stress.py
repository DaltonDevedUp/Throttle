"""Run the same native Windows workload on Throttle and CrossOver DXMT."""
import sys,json,math,os,statistics,subprocess,uuid
from pathlib import Path
root=Path(__file__).resolve().parents[1]
cx=Path('/Applications/CrossOver.app/Contents/SharedSupport/CrossOver/bin')
bottle=['--bottle','Throttle-Stress-'+str(uuid.uuid4())]
out=root/'bench/stress.jsonl'
modes=['Throttle-off','Throttle-on']
compare = '--crossover' in sys.argv
if compare:
    modes.append('CrossOver')
    out=root/'bench/stress-cross.jsonl'
def trial(name,pair):
    args=([cx/'wine',*bottle,'--no-gui','--workdir',str(root/'bench'),'--wait'] if name=='CrossOver' else [root/'throttle','run','verify'])
    args+=[root/'bench/scene.exe','lazy','180','stress']
    env=dict(os.environ,THROTTLE_HLSL_CACHE=str(int(name=='Throttle-on')))
    path=root/'.runtime'/f'stress-{name}-{pair}.log'
    with path.open('wb') as f:
        p=subprocess.run(args,env=env,cwd=root/'bench',stdout=f,stderr=subprocess.STDOUT,timeout=60)
    log=path.read_text(errors='replace')
    if p.returncode: raise RuntimeError(f'{name} failed: {p.returncode}, {log[-600:]}')
    r=json.loads(next(l for l in log.splitlines() if l.startswith('{"workload"')))
    ms=r['intervals_ms']
    if r['workload']!='stress' or len(ms)!=180 or not all(x>0 and math.isfinite(x) for x in ms):
        raise RuntimeError('Invalid frame data')
    r.update(runtime=name,pair=pair,p99=sorted(ms)[math.ceil(.99*len(ms))-1],fps=1000/statistics.mean(ms))
    print(name,pair,r['image'],round(r['shader_setup_ms'],2),round(r['fps'],1),round(r['p99'],2),flush=True)
    return r
def report(rows):
    if len(rows)!=6*len(modes): raise ValueError('Incomplete measurements')
    for runtime in modes:
        measured=[r for r in rows if r['runtime']==runtime and r['pair']]
        print(runtime,{k:round(statistics.median(r[k] for r in measured),3) for k in ['shader_setup_ms','startup_ms','fps','p99']})
    if len(set(r['image'] for r in rows))!=1: raise RuntimeError('Image mismatch, do not compare speeds')
if __name__=='__main__':
    rows=[]
    if compare: subprocess.run([cx/'cxbottle',*bottle,'--create','--template','win10_64',
                    '--param','EnvironmentVariables:CX_GRAPHICS_BACKEND=dxmt'],check=True)
    try:
        for i in range(6):
            for name in modes[i%len(modes):]+modes[:i%len(modes)]:
                rows.append(trial(name,i))
    finally:
        if compare: subprocess.run([cx/'cxbottle',*bottle,'--delete','--force'],check=True,timeout=45)
    report(rows)
    out.write_text(''.join(json.dumps(r)+'\n' for r in rows))

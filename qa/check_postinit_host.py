"""Host acceptance for the test-only translated x64 motion callback in an ARM64 Win32 PE."""
import json, os, secrets, select, struct, subprocess, tempfile, time
from pathlib import Path
from host_observer import observe

ROOT=Path(__file__).resolve().parents[1]
MASK=(1<<64)-1
def read_exact(fd, n, timeout=15):
    out=bytearray()
    end=time.monotonic()+timeout
    while len(out)<n:
        ready,_,_=select.select([fd],[],[],max(0,end-time.monotonic()))
        if not ready: raise RuntimeError("fixture output timeout")
        b=os.read(fd,n-len(out))
        if not b: raise RuntimeError("fixture closed output early")
        out.extend(b)
    return bytes(out)

def run():
    env={k:v for k,v in os.environ.items() if not k.startswith(('WINE','CX_'))}
    inputs=[(0,0,0,0),(0,1,1,1),(MASK,MASK,MASK,16),(1<<63,1,1,0)]
    inputs.extend((secrets.randbits(64),secrets.randbits(64),secrets.randbits(64),i%17) for i in range(1024))
    results=bytearray()
    with tempfile.TemporaryFile() as err, subprocess.Popen(['/bin/bash','scripts/postinit.sh','run'],cwd=ROOT,env=env,stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=err,bufsize=0) as p:
        try:
            if read_exact(p.stdout.fileno(),6)!=b'READY\n': raise RuntimeError("Win32 process didn't announce post-init readiness")
            for i,(pos,vel,acc,ticks) in enumerate(inputs):
                p.stdin.write(struct.pack('<QQQQ',pos,vel,acc,ticks))
                raw=read_exact(p.stdout.fileno(),8)
                expected=(pos+ticks*vel+acc*ticks*(ticks+1)//2)&MASK
                if struct.unpack('<Q',raw)[0]!=expected:raise RuntimeError(f"Incorrect response at {i}")
                results.extend(raw)
                if i==99:
                    ev=observe(p,'throttle-postinit.exe')
                    mapped=any('throttlepost.so' in x for x in ev['throttle_mappings'])
                    if not mapped:raise RuntimeError(f"Could not confirm translator bridge mapping in same running host PID: {ev}")
            p.stdin.close();p.wait(timeout=10)
            if p.returncode!=73 or p.stdout.read(): raise RuntimeError("wrong EOF exit status or extra response bytes")
            negative=subprocess.run(['/bin/bash','scripts/postinit.sh','without-module'],cwd=ROOT,env=env,
                input=struct.pack('<QQQQ',1,2,3,4), capture_output=True, timeout=10)
            if negative.returncode!=81 or negative.stdout: raise RuntimeError('disabled-bridge control unexpectedly succeeded or emitted data')
            nojit=subprocess.run(['/bin/bash','scripts/postinit.sh','without-translator'],cwd=ROOT,env=env,
                input=struct.pack('<QQQQ',1,2,3,4), capture_output=True, timeout=10)
            if nojit.returncode!=83 or nojit.stdout: raise RuntimeError('missing translator control unexpectedly succeeded or emitted data')
            ev.update(missing_translator_exit=nojit.returncode,missing_translator_output_bytes=len(nojit.stdout))
            ev.update(disabled_bridge_exit=negative.returncode,disabled_bridge_output_bytes=len(negative.stdout))
            ev.update(test="test-owned-ARM64-Win32-process-calls-custom-x64-motion-translator",
                checks=len(inputs), randomized=len(inputs)-4, exit=p.returncode,
                observation_after_verified_result=100, output_bytes=len(results),
                first_random_challenge=[hex(n) for n in inputs[4]],
                first_random_response=results[32:40].hex(),
                scope="Single built-in x64 motion workload. Not an x64 Windows PE loader or arbitrary application support.")
            (ROOT/'qa/postinit-host-evidence.json').write_text(json.dumps(ev,indent=2)+'\n')
            print(json.dumps(ev,indent=2))
        finally:
            if p.poll() is None: p.kill();p.wait()
            err.seek(0); errors=err.read(1024*1024)
            if errors: (ROOT/'qa/postinit-host-stderr.log').write_bytes(errors)
if __name__=='__main__': run()

"""Baseline only: verify native Windows ARM64 IO on the actual macOS child; not a JIT test."""
from pathlib import Path
import json, os, secrets, struct, subprocess, sys, time
from host_observer import observe

root=Path(__file__).resolve().parents[1]
workdirs=list((root/".runtime/armwine").glob("pe-*/smoke.exe"))
if len(workdirs)!=1: sys.exit("Need exactly one ARM smoke build, use make cpu-pe before this test")
image=workdirs[0]; work=image.parent
env={k:v for k,v in os.environ.items() if not k.startswith(('WINE','CX_'))}
env.update(WINEPREFIX=str(work/'prefix'),WINEDEBUG='-all')
with subprocess.Popen([str(work/'build/loader/wine'),str(image)],cwd=work,env=env,stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=subprocess.DEVNULL) as p:
 try:
    deadline=time.monotonic()+5
    while time.monotonic()<deadline:
        val=subprocess.run(['/bin/ps','-o','comm=','-p',str(p.pid)],text=True,capture_output=True).stdout.strip()
        if Path(val).name.casefold()==image.name.casefold(): break
        time.sleep(.05)
    evidence=observe(p,image.name)
    nonce=secrets.randbits(64)
    output,_=p.communicate(struct.pack('<Q',nonce),timeout=5)
    assert output==struct.pack('<Q', ((nonce^0x5448524f54544c45)*37+11)%(1<<64)) and p.returncode==73
    evidence.update(test='native-arm64-win32-baseline-not-x64-translation',input_hex=hex(nonce),output_le_hex=output.hex(),exit=p.returncode)
    (root/'qa/native-baseline.json').write_text(json.dumps(evidence,indent=2)+'\n')
    print(json.dumps(evidence))
 finally:
    if p.poll() is None:p.kill()

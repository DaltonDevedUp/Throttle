"""Exact-output oracle for ONE unchanged owned x64 PE, not a general launcher.

Pass a fresh isolated, pre-initialized Wine prefix exclusively owned by this test.
Use a separate prefix prepared without the translator for the negative control.
Passing output alone does not prove any particular translator ran.
"""
import argparse, hashlib, json, os, secrets, struct, subprocess, time
from pathlib import Path
from host_observer import observe

ROOT = Path(__file__).resolve().parents[1]
FIXTURE = ROOT / '.runtime/cpu/x64-standard.exe'
EXPECTED = '4eb49bce4c89a75aa25beadba3b15ba51e0f0cd218eb3b9758789d2dcdc36951'

def digest(p):
    return hashlib.sha256(p.read_bytes()).hexdigest()

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('loader',type=Path)
    p.add_argument('prefix',type=Path)
    p.add_argument('--negative',action='store_true')
    p.add_argument('--observe',action='store_true',help='require macOS observation of the native direct child, including Win32 read')
    a=p.parse_args()
    loader=a.loader.resolve(strict=True); prefix=a.prefix.resolve(strict=True)
    if not (prefix/'drive_c').is_dir(): p.error('prefix must be initialized')
    if digest(FIXTURE)!=EXPECTED: p.error('fixture changed')
    arch=subprocess.check_output(['/usr/bin/lipo','-archs',loader],text=True).strip()
    if arch!='arm64': p.error('expected arm64-only Mach-O Wine loader')
    env=os.environ.copy()
    env.update(WINEPREFIX=str(prefix),WINEDEBUG='-all,err+all')
    v=secrets.randbits(64)
    proc=subprocess.Popen([loader,FIXTURE],env=env,stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=subprocess.PIPE)
    host=None; observation_error=None
    try:
        if a.observe:
            end=time.monotonic()+12
            while proc.poll() is None and time.monotonic()<end:
                name=subprocess.run(['/bin/ps','-p',str(proc.pid),'-o','comm='],capture_output=True,text=True).stdout.strip()
                if Path(name).name.lower()==FIXTURE.name.lower():
                    try: host=observe(proc,FIXTURE.name)
                    except (RuntimeError,OSError,subprocess.SubprocessError) as exc: observation_error=str(exc)
                    if host and host['waiting_in_win32_read']: break
                time.sleep(.1)
        out,err=proc.communicate(input=struct.pack('<Q',v),timeout=45)
    finally:
        if proc.poll() is None: proc.kill();proc.wait()
    result=subprocess.CompletedProcess(proc.args,proc.returncode,out,err)
    expected=struct.pack('<Q',((v ^ 0x5448524f54544c45)*37 + 11) % (1<<64))
    positive=result.returncode==73 and result.stdout==expected
    negative=result.returncode not in (0,73) and result.stdout==b''
    passed=(negative if a.negative else positive) and digest(FIXTURE)==EXPECTED and (not a.observe or bool(host and host['waiting_in_win32_read']))
    print(json.dumps(dict(mode='no-module' if a.negative else 'with-module',oracle_pass=passed,
        loader=str(loader),loader_sha256=digest(loader),loader_arch=arch,prefix=str(prefix),fixture_sha256=EXPECTED,
        host_observation=host,observation_error=observation_error,input_hex=struct.pack('<Q',v).hex(),expected_hex=expected.hex(),observed_hex=result.stdout.hex(),
        exit=result.returncode,stderr=result.stderr.decode(errors='replace')[-6000:],
        scope='Functional I/O control only. Match PID and confirm translator execution independently.'),indent=2))
    return 0 if passed else 1

if __name__=='__main__':raise SystemExit(main())

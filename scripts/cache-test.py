from pathlib import Path
import os,subprocess
root=Path(__file__).resolve().parents[1]
def test():
    p=subprocess.run([root/'throttle','run','verify',root/'bench/cache.exe'],
        env=dict(os.environ,THROTTLE_DEBUG='+d3dcompiler'),capture_output=True,timeout=60,check=True)
    if p.stderr.count(b'Throttle HLSL hit')<2:
        raise RuntimeError('No shader reuse observed')
    print(p.stdout.decode().strip())
test()

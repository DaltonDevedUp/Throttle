"""Microbenchmark the same linked x64 function, the custom JIT, and native Clang."""
import json,statistics,subprocess
from pathlib import Path
root=Path(__file__).resolve().parents[1]
def rows(args):
    output=subprocess.check_output(args,cwd=root,text=True,timeout=60)
    return [line.split() for line in output.splitlines()]
local=rows(['./throttle-cpu','--bench'])
windows=rows(['./throttle','run','verify','.runtime/cpu/oracle.exe','--bench'])
if len(local)!=7 or len(windows)!=7 or len({r[-1] for r in local+windows})!=1:
    raise RuntimeError("Incomplete or mismatched results")
data={'clang_arm64':[float(r[0]) for r in local],
      'throttle_arm64_jit':[float(r[1]) for r in local],
      'wine_rosetta_x64':[float(r[0]) for r in windows]}
summary={k:statistics.median(v) for k,v in data.items()}
report=dict(elements=64,calls_per_trial=100000,checksum=local[0][-1],ns_per_call=data,median_ns=summary)
(root/'bench/cpu.json').write_text(json.dumps(report,indent=2)+'\n')
print(summary)

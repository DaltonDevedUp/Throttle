"""Run the scene and summarize the separate, non-presenting D3D11 query pass."""
from pathlib import Path
import subprocess
import json
import statistics
import math
root = Path(__file__).resolve().parents[1]
data = json.loads(subprocess.check_output([root/'throttle','gpu'],timeout=90))
times = data['offscreen_gpu_ms']
valid = sorted(v for v in times if v is not None and math.isfinite(v) and v>0)
print(f'{len(valid)}/90 usable timestamp pairs. Non-increasing pairs are recorded as null.')
if len(times)!=90 or len(valid)<86 or len(data['intervals_ms'])!=90 or not data['frequency_hz']:
    raise ValueError('Incomplete query data or more than 5% unusable timestamps')
print('DXMT offscreen timestamp intervals in ms, median %.4f, p95 %.4f, max %.4f' %
      (statistics.median(valid),valid[math.ceil(.95*len(valid))-1],max(valid)))
(root/'bench/gpu.json').write_text(json.dumps(data)+'\n')

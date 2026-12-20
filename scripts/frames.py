"""Alternate trial order and compare QPC intervals including the initial present."""
import json
import math
import statistics
import subprocess
import sys
from pathlib import Path

root = Path(__file__).resolve().parents[1]
results = root / "bench/frames.jsonl"

def run():
    rows = []
    for pair in range(5):
        modes = ["lazy", "prewarm"]
        if pair % 2:
            modes.reverse()
        for mode in modes:
            print(f"Pair {pair+1}/5  {mode}", flush=True)
            out = subprocess.check_output([root/"throttle","run","verify",
                                           root/"bench/scene.exe",mode,"180"], timeout=90)
            row = json.loads(out)
            assert row["mode"] == mode and len(row["intervals_ms"]) == 180
            rows.append(row)
    return rows

def report(rows):
    if len(rows)!=10 or len({r["image"] for r in rows})!=1:
        raise ValueError("Incomplete trials or different validation frames")
    print("Mode       Startup   First present   p50    p99   >25ms   Shader setup   CreatePS")
    for mode in ("lazy","prewarm"):
        values=[]
        for r in rows:
            if r["mode"] != mode:
                continue
            ms=r["intervals_ms"]
            values.append([r["startup_ms"],r["startup_ms"]+ms[0],statistics.median(ms),
                           sorted(ms)[math.ceil(.99*len(ms))-1],sum(x>25 for x in ms),
                           r["shader_setup_ms"],r["create_ps_ms"]])
        if len(values)!=5:
            raise ValueError("Expected five trials per mode")
        print(f"{mode:9}", " ".join(f"{statistics.median(v):8.3f}" for v in zip(*values)))

if __name__=="__main__":
    if sys.argv[1:]==["--run"]:
        rows=run()
        report(rows)
        results.write_text("".join(json.dumps(r)+"\n" for r in rows))
    else:
        report([json.loads(s) for s in results.read_text().splitlines()])

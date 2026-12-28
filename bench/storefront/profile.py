"""Measure complete CLI calls. Each sample includes process startup."""
import argparse
import hashlib
import json
import math
import os
from pathlib import Path
import platform
import statistics
import subprocess
import time

ROOT = Path(__file__).resolve().parents[2]
CLI = ROOT / ('cordlang.exe' if os.name == 'nt' else 'cordlang')
SHOP = Path(__file__).resolve().parent / 'cord'
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--runs', type=int, default=25)
args = parser.parse_args()
if args.runs < 1:
    parser.error('positive sample count required')


def sample(cmd):
    times = []
    for i in range(args.runs + 3):
        start = time.perf_counter_ns()
        data = subprocess.check_output([CLI, *cmd], cwd=SHOP)
        elapsed = (time.perf_counter_ns() - start) / 1e6
        if i >= 3 and data != previous:
            raise RuntimeError('Non-deterministic result')
        previous = data
        times.append(elapsed)
    measured = sorted(times[3:])
    return dict(p50_ms=statistics.median(measured), p95_ms=measured[math.ceil(.95*len(measured))-1],
                output_bytes=len(data), output_sha256=hashlib.sha256(data).hexdigest())


tasks = {'check': ['check','--json'], 'inspect':['ai','inspect','Shop']}
for backend in ('react','svelte','vue','esm'):
    tasks[backend] = ['compile','src/app.cord','--backend',backend]
print(json.dumps(dict(platform=platform.platform(), runs=args.runs, warmups=3,
                      cli_sha256=hashlib.sha256(CLI.read_bytes()).hexdigest(),
                      measurements={k:sample(cmd) for k,cmd in tasks.items()}), indent=2))

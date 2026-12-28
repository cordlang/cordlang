"""Verify the judge before spending any API tokens."""
from pathlib import Path
import subprocess
import sys

from run import DOCKER

for target in ('react','cord'):
    with (Path(sys.argv[1]) / (target+'.json')).open('rb') as stream:
        subprocess.run([*DOCKER, target],stdin=stream,timeout=135,check=True)

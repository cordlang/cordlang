"""Sample compiler process RSS after each phase for the development corpus."""
import json
import os
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
CLI = Path(os.getenv('CORDLANG_TEST_CLI', ROOT / ('cordlang.exe' if os.name == 'nt' else 'cordlang'))).resolve()
PHASES = ['project', 'config', 'lower', 'passes', 'emit']


def sample(entry, target):
    result = subprocess.run([CLI, 'compile', entry, '--backend', target], cwd=ROOT,
                            env=dict(os.environ, CORDLANG_PROFILE='1'),
                            check=True, capture_output=True, timeout=30)
    record, = [json.loads(line) for line in result.stderr.splitlines() if line.startswith(b'{"profile_version"')]
    rss = record['rss_bytes']
    if list(rss) != PHASES or (sys.platform in ('linux', 'darwin', 'win32') and
                               not all(isinstance(n, int) and n > 0 for n in rss.values())):
        raise ValueError(record)
    parts = [record[f'ir_{field}_bytes'] for field in ('program', 'pool', 'child', 'string', 'expression')]
    if min(parts) <= 0 or sum(parts) != record['ir_total_bytes']:
        raise ValueError(record)
    return record


def main():
    manifest = json.loads(Path(__file__).with_name('cases.json').read_text())
    for case in manifest['cases']:
        entry = next(i['component'][0] for i in case['implementations'] if i['id'].startswith('cord-'))
        for target in ['react', 'svelte', 'vue', 'esm']:
            print(json.dumps(dict(case=case['id'], target=target, **sample(entry, target))))


if __name__ == '__main__':
    main()

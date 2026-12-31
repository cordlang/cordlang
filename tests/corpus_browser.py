"""Run every additional development reference and retain per-target evidence."""
import json
from pathlib import Path
import subprocess
import sys

root = Path(__file__).resolve().parents[1]


def git(*args):
    return subprocess.check_output(['git', *args], cwd=root, text=True).strip()


def run(command, expected):
    result = subprocess.run(command, cwd=root, stdout=subprocess.PIPE, text=True)
    print(result.stdout, flush=True)
    result.check_returncode()
    passed = [line[5:] for line in result.stdout.splitlines() if line.startswith('PASS ')]
    if sorted(passed) != sorted(expected):
        raise RuntimeError(f'Unexpected passes: {passed}, expected {expected}')
    return passed


def main(path):
    sha = git('rev-parse', 'HEAD')
    cases = {}
    for case, end in [('counter', 4179), ('catalog', 4178)]:
        cases[case] = run(['bash', 'tests/run_counter_browser.sh', case],
                          [f'http://127.0.0.1:{port}' for port in range(4173, end)])
    cases['loma'] = run([sys.executable, 'bench/storefront/check.py'],
                        [f'{target} {width}' for target in ('esm', 'react', 'svelte', 'vue', 'manual')
                         for width in (1280, 768, 390)])
    if git('rev-parse', 'HEAD') != sha or git('status', '--porcelain'):
        raise RuntimeError('Checkout changed during corpus run')
    with path.open('x', encoding='utf8') as out:
        json.dump(dict(schema=1, commit=sha, cases=cases), out, indent=2)


if __name__ == '__main__':
    main(Path(sys.argv[1]))

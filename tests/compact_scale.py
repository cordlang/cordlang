"""Exercise module resolution, large symbol tables and compact UI lowering."""
import os
import subprocess
import tempfile
from pathlib import Path

CLI = Path(__file__).resolve().parents[1] / ('cordlang.exe' if os.name == 'nt' else 'cordlang')
CLI = Path(os.getenv("CORDLANG_TEST_CLI", CLI)).resolve()


def run(source, *args, error=None):
    entry.write_text(source, encoding='utf8')
    result = subprocess.run([CLI, *args, entry.name], cwd=root, capture_output=True,
                            encoding='utf8', timeout=30)
    if error:
        assert result.returncode and error in result.stderr + result.stdout, result
    else:
        assert not result.returncode, result
    return result.stdout


with tempfile.TemporaryDirectory() as folder:
    root = Path(folder)
    entry = root / 'app.cord'
    for size in (255, 256, 257, 300, 1000):
        defs = ''.join(f'def Item{i}\n  p "OK"\n' for i in range(size))
        run(defs + f'def App\n  Item{size-1}\n', 'check')
        run(defs + 'def Item1\n  p "dup"\n', 'check', error='duplicate component')
    modules = root / 'parts'
    modules.mkdir()
    for i in range(1000):
        (modules / f'Card{i}.cord').write_text(f'def Card{i}\n  p "OK"\n')
    for size in (128,129,1000):
        uses = ''.join(f'use parts/Card{i}\n' for i in range(size))
        run(uses + f'use parts/Card{size-1}\ndef App\n  Card{size-1}\n', 'check')
    run(''.join(f'route /p{i} => App\n' for i in range(130)) +
        'route /missing => Missing\ndef App\n  p "OK"\n', 'check', error='Missing')
    shell = 'def App\n  state mail="",bad=0\n  form\n'
    short = shell + '    @field mail "Correo" email required\n    @alert bad "Invalid"\n'
    full = shell + ('    label "Correo"\n      input email bind=mail required\n'
                    '    if bad\n      p "Invalid" role=alert\n')
    for target in ('react','svelte','vue','esm'):
        args = ('compile','--backend',target)
        a, b = run(short,*args), run(full,*args)
        assert a and a == b, (target, a, b)
    run(shell + '    @field x "Y" typo\n', 'check', error='Unexpected UI')
    run(shell + '    @status a.b "Y"\n', 'check', error='simple state')
    print('PASS scale, duplicate detection and compact UI parity')

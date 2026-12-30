"""Exercise validated edits in a disposable project."""
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile

script = Path(__file__).resolve().parents[1] / 'scripts/cord_edit.py'
with tempfile.TemporaryDirectory() as tmp:
    root = Path(tmp)
    app = root / 'src/app.cord'
    app.parent.mkdir()
    app.write_text('def App\n  p "Hello"\ndef Other\n  p "Hello"\n')
    cmd = [sys.executable, str(script), tmp, 'App']
    revision = subprocess.check_output(cmd, text=True).splitlines()[0]
    req = root / 'patch.json'
    cmd.extend(['--patch', str(req)])
    def change(after):
        req.write_text(json.dumps(dict(revision=revision, before='p "Hello"', after=after)))
    change('Unknown')
    assert subprocess.run(cmd + ['--apply'], capture_output=True).returncode
    change('p "Updated"')
    subprocess.run(cmd, check=True)
    assert 'Updated' not in app.read_text()
    subprocess.run(cmd + ['--apply'], check=True)
    assert app.read_text() == 'def App\n  p "Updated"\ndef Other\n  p "Hello"\n'
    assert 'Stale' in subprocess.run(cmd, capture_output=True, text=True).stderr
    print('PASS validated edit, rollback, dry run, revision conflict')
    other = root/'src/Extra.cord'
    other.write_text('def Extra\n  state count=0\n  p=count\n')
    app.write_text('use Extra\ndef App\n  p "Before"\n  Extra\n')
    revision = subprocess.check_output(cmd[:-2],text=True).splitlines()[0]
    edits = [dict(before='Before',after='After'),
             dict(kind='state',component='Extra',state='count',before=0,after=3)]
    req.write_text(json.dumps(dict(revision=revision,edits=edits)))
    subprocess.run(cmd+['--apply'],check=True)
    assert 'After' in app.read_text() and 'count=3' in other.read_text()
    print('PASS multi-file state edit')
    inspect = [sys.executable,'-B',str(script.with_name('cord_context.py')),tmp,'App']
    page = json.loads(subprocess.check_output(inspect+['--feature','forms','--bytes','42']))
    assert page['next'] and page['revision'] != revision
    # JSON sent to a pipe must remain UTF-8 on Windows legacy code pages.
    legacy_env = {**os.environ, 'PYTHONIOENCODING': 'cp1252'}
    context = json.loads(subprocess.check_output(inspect+['--feature','forms'],env=legacy_env))
    assert any('\u2014' in row for row in context['rows']), context
    assert subprocess.run(inspect+['--revision',revision],capture_output=True).returncode
    app.write_text('def App\n  MissingComponent\n')
    previous = root/'prior.json'
    previous.write_bytes(subprocess.check_output(inspect+['--diagnostics']))
    assert json.loads(previous.read_text())['added']
    app.write_text('def App\n  p "OK"\n')
    delta = json.loads(subprocess.check_output(inspect+['--previous',str(previous)]))
    assert delta['resolved'] and not delta['added']
    print('PASS context pagination, diagnostics delta and stale revision')

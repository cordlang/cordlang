"""Exercise validated edits in a disposable project."""
import json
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

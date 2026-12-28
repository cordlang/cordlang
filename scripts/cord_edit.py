"""Inspect or patch a single named component in a conventional src/ project."""
import argparse
import difflib
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile

CLI = Path(__file__).resolve().parents[1] / ('cordlang.exe' if os.name == 'nt' else 'cordlang')


def snapshot(root):
    files = {}
    for path in sorted((root / 'src').rglob('*.cord')):
        if path.resolve() != path or not path.is_file():
            raise ValueError('Expected regular source files')
        files[path.relative_to(root)] = path.read_bytes()
    config = root / 'cordlang.json'
    if config.exists():
        if config.resolve() != config:
            raise ValueError('Expected a regular config')
        files[Path('cordlang.json')] = config.read_bytes()
    sha = hashlib.sha256()
    for name, data in files.items():
        sha.update(json.dumps([name.as_posix(), len(data)]).encode())
        sha.update(data)
    return sha.hexdigest(), files


def component(files, name):
    matches = []
    for path, data in files.items():
        if path.suffix != '.cord':
            continue
        text = data.decode()
        for m in re.finditer(r'^def[ \t]+' + re.escape(name) + r'(?=[ \t\r\n]|$)', text, re.M):
            end = re.compile(r'^\S', re.M).search(text, m.end())
            stop = end.start() if end else len(text)
            matches.append((path, text, m.start(), stop))
    if len(matches) != 1:
        raise ValueError('Expected exactly one top-level definition')
    return matches[0]


def patch(root, rev, files, name, op, apply):
    if not rev == op['revision']:
        raise ValueError('Stale project revision')
    path, original, start, stop = component(files, name)
    block = original[start:stop]
    old, new = op['before'], op['after']
    if not old or block.count(old) != 1:
        raise ValueError('Expected one exact match inside the component')
    edited = original[:start] + block.replace(old, new, 1) + original[stop:]
    updated = {**files, path: edited.encode()}
    component(updated, name)
    with tempfile.TemporaryDirectory() as folder:
        for file, data in updated.items():
            dest = Path(folder) / file
            dest.parent.mkdir(parents=True, exist_ok=True)
            dest.write_bytes(data)
        validate(folder)
    print(''.join(difflib.unified_diff(original.splitlines(True), edited.splitlines(True),
                                       str(path), str(path), n=1)))
    if apply:
        target = root / path
        with tempfile.NamedTemporaryFile(dir=target.parent, delete=False) as stream:
            temp = Path(stream.name)
            stream.write(updated[path])
        try:
            shutil.copymode(target, temp)
            if snapshot(root)[0] != rev:
                raise ValueError('Project changed during validation')
            os.replace(temp, target)
        finally:
            temp.unlink(missing_ok=True)


def validate(folder):
    result = subprocess.run([CLI, 'check', '--json'], cwd=folder, capture_output=True, text=True)
    if result.returncode:
        raise ValueError((result.stdout + result.stderr)[:1600])


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('root', type=Path)
    parser.add_argument('name')
    parser.add_argument('--patch', type=Path, help='JSON with revision, before, after')
    parser.add_argument('--apply', action='store_true', help='Commit the validated edit to disk')
    args = parser.parse_args()
    root = args.root.resolve()
    try:
        revision, files = snapshot(root)
        if args.patch:
            patch(root, revision, files, args.name, json.loads(args.patch.read_text(encoding='utf8')), args.apply)
        else:
            component(files, args.name)
            print(revision, flush=True)
            subprocess.run([CLI, 'ai', 'inspect', args.name, str(root)], check=True)
    except (ValueError, OSError, KeyError, subprocess.CalledProcessError) as exc:
        parser.error(str(exc))

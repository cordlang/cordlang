"""Inspect or patch named components in a conventional src/ project."""
import argparse
import sys
from cord_diff import unified
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile

CLI = Path(os.getenv('CORDLANG_TEST_CLI', Path(__file__).resolve().parents[1] /
                     ('cordlang.exe' if os.name == 'nt' else 'cordlang'))).resolve()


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


def edit(files, name, op):
    path, original, start, stop = component(files, name)
    block = original[start:stop]
    kind = op.get('kind', 'replace')
    if kind == 'state':
        key = op['state']
        if not re.fullmatch(r'[A-Za-z_]\w*', key, re.ASCII):
            raise ValueError('Invalid state name')
        def literal(value):
            if type(value) not in (bool, int, str) or (type(value) is int and value < 0):
                raise ValueError('Expected a string, boolean or nonnegative integer')
            if isinstance(value, str) and any(c in value for c in '"\\\r\n'):
                raise ValueError('Escaped state values need an explicit edit')
            return json.dumps(value, ensure_ascii=False)
        pattern = re.compile(r'^(\s*state[ \t]+)' + key + '=' +
                             re.escape(literal(op['before'])) + r'(?=[ \t]*\r?$)', re.M)
        block, count = pattern.subn(lambda m:m[1]+key+'='+literal(op['after']),block)
        if count != 1:
            raise ValueError('Expected one standalone state declaration')
    elif kind == 'replace':
        old, new = op['before'], op['after']
        if not isinstance(old,str) or not isinstance(new,str) or not old or block.count(old) != 1:
            raise ValueError('Expected one exact match inside the component')
        block = block.replace(old,new,1)
    else:
        raise ValueError('Unknown edit kind')
    updated = {**files,path:(original[:start]+block+original[stop:]).encode()}
    _, _, first, last = component(updated, name)
    if first != start or last != start+len(block):
        raise ValueError('Edit crosses a component boundary')
    return updated


def replace(path, data):
    with tempfile.NamedTemporaryFile(dir=path.parent, delete=False) as stream:
        tmp = Path(stream.name)
        stream.write(data)
    try:
        shutil.copymode(path,tmp)
        os.replace(tmp,path)
    finally:
        tmp.unlink(missing_ok=True)


def patch(root, rev, files, name, op, apply):
    if rev != op['revision']:
        raise ValueError('Stale project revision')
    ops = op.get('edits',[op])
    if not isinstance(ops,list) or not ops or not all(isinstance(e,dict) for e in ops):
        raise ValueError('Expected nonempty edits array')
    updated = files
    for item in ops:
        updated = edit(updated,item.get('component',name),item)
    result = validate_changes(root, rev, files, updated, apply)
    sys.stdout.buffer.write(result.encode('utf8'))


def validate_changes(root, rev, files, updated, apply):
    """Stage and validate before replacing any project file."""
    with tempfile.TemporaryDirectory() as folder:
        for file, data in updated.items():
            dest = Path(folder) / file
            dest.parent.mkdir(parents=True, exist_ok=True)
            dest.write_bytes(data)
        validate(folder)
    changed = [p for p in files if files[p] != updated[p]]
    result = ''.join(unified(path, files[path].decode(), updated[path].decode()) for path in changed)
    if snapshot(root)[0] != rev:
        raise ValueError('Project changed during validation')
    if not apply:
        return result
    written = []
    try:
        for path in changed:
            if (root/path).read_bytes() != files[path]:
                raise ValueError('Concurrent source edit')
            replace(root/path,updated[path])
            written.append(path)
    except BaseException:
        for path in reversed(written):
            if (root/path).read_bytes() == updated[path]:
                replace(root/path,files[path])
        raise
    return result


def validate(folder):
    result = subprocess.run([CLI, 'check', '--json'], cwd=folder, capture_output=True, text=True, encoding="utf8")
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

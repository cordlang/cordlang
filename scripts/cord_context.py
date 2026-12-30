"""Emit revision-bound, paged component context with optional diagnostic deltas."""
import argparse
import json
from pathlib import Path
import subprocess
import sys

from cord_edit import CLI, component, snapshot

SCHEMA = Path(__file__).resolve().parents[1]/'docs/schema/semantic.json'


def diagnostics(root):
    p = subprocess.run([CLI,'check','--json'],cwd=root,capture_output=True,text=True,encoding="utf8")
    if p.returncode not in (0,1):
        raise ValueError('Could not run project diagnostics')
    items = json.loads(p.stdout)
    if not isinstance(items,list) or (p.returncode and not items):
        raise ValueError('No structured diagnostics available')
    return {json.dumps(d,sort_keys=True,ensure_ascii=False) for d in items}


def context(args):
    root = args.root.resolve()
    rev, files = snapshot(root)
    component(files,args.name)
    if args.revision and args.revision != rev:
        raise ValueError('Stale project revision')
    result = subprocess.run([CLI,'ai','inspect',args.name,'.'],cwd=root,
                            capture_output=True,text=True,encoding="utf8",check=True)
    rows = result.stdout.splitlines()
    data = json.loads(SCHEMA.read_text(encoding='utf8'))
    for feature in args.feature:
        rows.extend(data[feature])
    report = dict(revision=rev,schema=data['version'],component=args.name,offset=args.offset)
    if args.diagnostics or args.previous:
        current = diagnostics(root)
        before = set()
        if args.previous:
            old = json.loads(args.previous.read_text(encoding='utf8'))
            if old['component'] != args.name or 'diagnostics' not in old:
                raise ValueError('Expected a diagnostic snapshot of this component')
            before = {json.dumps(d,sort_keys=True,ensure_ascii=False) for d in old['diagnostics']}
        report.update(diagnostics=[json.loads(d) for d in sorted(current)],
                      added=[json.loads(d) for d in sorted(current-before)],
                      resolved=[json.loads(d) for d in sorted(before-current)])
    if snapshot(root)[0] != rev:
        raise ValueError('Project changed during inspection')
    page = []
    used = 0
    for row in rows[args.offset:]:
        size = len(row.encode())+1
        if used+size > args.bytes:
            if not page:
                raise ValueError('Increase --bytes to fit the next row')
            break
        used += size
        page.append(row)
    end = args.offset+len(page)
    report.update(rows=page,next=end if end < len(rows) else None)
    return report


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('root',type=Path)
    p.add_argument('name')
    p.add_argument('--feature',action='append',choices=['design','state','forms','collections'],default=[])
    p.add_argument('--revision')
    p.add_argument('--offset',type=int,default=0)
    p.add_argument('--bytes',type=int,default=1024,help='UTF-8 row budget excluding envelope and diagnostics')
    p.add_argument('--diagnostics',action='store_true')
    p.add_argument('--previous',type=Path)
    a = p.parse_args()
    if a.offset < 0 or a.bytes < 1:
        p.error('Invalid page bounds')
    try:
        # JSON is a UTF-8 machine-readable interface even when Windows pipes
        # default to the active legacy code page (e.g. cp1252).
        payload = json.dumps(context(a),ensure_ascii=False,separators=(',',':'))+'\n'
        sys.stdout.buffer.write(payload.encode('utf8'))
    except (ValueError, KeyError, OSError, subprocess.CalledProcessError) as e:
        p.error(str(e))

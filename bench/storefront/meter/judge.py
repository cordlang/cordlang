"""Container entrypoint. Accept fixed slots only, run the same React browser tests."""
import json
import os
import re
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

import check
from playwright.sync_api import sync_playwright

BASE = Path(__file__).resolve().parent


def run(cmd, cwd):
    result = subprocess.run(cmd, cwd=cwd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                            text=True, errors='replace', timeout=45)
    if result.returncode:
        raise ValueError(result.stdout[-900:])


def require_components(data):
    for slot, name in [('page','Shop'),('component','Coffee')]:
        if not re.search(r'^def[ \t]+' + name + r'[ \t]*\r?\n(?:[ \t]*\r?\n)*[ \t]+\S', data[slot], re.M):
            raise ValueError('Expected a complete definition with an indented body for ' + name)


def judge(target, data, work):
    # The image contains an empty scaffold, shared public assets and no solutions.
    project = work / 'project'
    shutil.copytree(BASE / 'seed', project)
    react = project / 'dist/react'
    shutil.copytree(BASE / 'node_modules', react / 'node_modules', symlinks=True)
    if target == 'cord':
        require_components(data)
        for slot, file in [('entry','app.cord'), ('page','pages/Shop.cord'),
                           ('component','components/Coffee.cord')]:
            dest = project / 'src' / file
            dest.parent.mkdir(parents=True, exist_ok=True)
            dest.write_text(data[slot], encoding='utf8')
        run([BASE / 'cordlang','check','--json'], project)
        run([BASE / 'cordlang','run','react','--check'], project)
    elif target == 'react':
        (react / 'src/App.jsx').write_text(data['app'], encoding='utf8')
        run(['npm','run','build'], react)
    else:
        raise ValueError('Unexpected language')
    with sync_playwright() as pw, check.serve(react / 'dist') as url:
        browser = pw.chromium.launch(executable_path=os.getenv('CHROMIUM_PATH'))
        try:
            for width in (1280,768,390):
                check.exercise(browser, target, url, width)
        finally:
            browser.close()


if __name__ == '__main__':
    try:
        with tempfile.TemporaryDirectory() as folder:
            judge(sys.argv[1], json.load(sys.stdin), Path(folder))
    except Exception as error:
        print(type(error).__name__, str(error)[:1000], file=sys.stderr)
        sys.exit(1)

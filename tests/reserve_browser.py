"""Standalone compilation and isolated interactions for the frozen small-app set."""
from contextlib import ExitStack
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import textwrap
from playwright.sync_api import sync_playwright, expect

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'bench/storefront'))
from check import CLI, TARGETS, serve


def cases():
    corpus = (ROOT / 'bench/reserve/apps.txt').read_text(encoding='utf8')
    for block in corpus.strip().split('\n\n'):
        header, source = block.split('\n', 1)
        name, *steps, expected = header.removeprefix('## ').split(' | ')
        assert name.isalpha() and steps and expected, header
        yield name, f'def {name}Page\n' + textwrap.indent(source, '  ') + '\n', steps, expected


def build(project, apps):
    pages = project / 'src/pages'
    pages.mkdir(parents=True)
    (project / 'cordlang.json').write_text('{"name":"reserve","entry":"src/app.cord"}')
    routes = ['route / => pages/IndexPage']
    links = ['h1 "Samples"']
    for name, source, _, _ in apps:
        page = pages / (name + 'Page.cord')
        page.write_text(source, encoding='utf8')
        subprocess.run([CLI, 'check', page], cwd=project, check=True, stdout=subprocess.DEVNULL)
        for target in ['esm', *TARGETS]:
            subprocess.run([CLI, 'compile', page, '--backend', target], cwd=project,
                           check=True, stdout=subprocess.DEVNULL)
        routes.append(f'route /demo{name} => pages/{name}Page')
        links.append(f'link "{name}" to=/demo{name}')
    (pages / 'IndexPage.cord').write_text('\n'.join(links)+'\n')
    (project / 'src/app.cord').write_text('\n'.join(routes)+'\n')
    subprocess.run([CLI, 'check'], cwd=project, check=True)
    for target in TARGETS:
        subprocess.run([CLI, 'run', target, '--check'], cwd=project, check=True)


def exercise(browser, url, name, steps, expected):
    page = browser.new_page()
    errors = []
    page.set_default_timeout(4500)
    page.on('pageerror', lambda e: errors.append(str(e)))
    try:
        page.goto(url)
        page.get_by_role('link', name=name, exact=True).click()
        for step in steps:
            if '=' in step:
                label, value = step.split('=', 1)
                page.get_by_label(label, exact=True).fill(value)
            else:
                page.get_by_role('button', name=step, exact=True).click()
        expect(page.get_by_text(expected, exact=True)).to_be_visible(timeout=3000)
        assert not errors, errors
    finally:
        page.close()


def main():
    apps = list(cases())
    assert len(apps) == len({a[0] for a in apps}) == len({a[1] for a in apps}) == 60
    failures = []
    with ExitStack() as stack:
        path = Path(stack.enter_context(tempfile.TemporaryDirectory()))
        build(path, apps)
        pw = stack.enter_context(sync_playwright())
        browser = pw.chromium.launch(executable_path=os.getenv('CHROMIUM_PATH'))
        subprocess.run([CLI, 'build', 'esm'], cwd=path, check=True)
        urls = {t: stack.enter_context(serve(path / 'dist' / t / 'dist')) for t in TARGETS}
        urls['esm'] = stack.enter_context(serve(path / 'dist/esm'))
        for target, url in urls.items():
            for name, source, steps, expected in apps:
                record = dict(target=target, name=name, sha256=hashlib.sha256(source.encode()).hexdigest())
                try:
                    exercise(browser, url, name, steps, expected)
                except Exception as exc:
                    failures.append((target, name))
                    record['error'] = str(exc)[:600]
                print(json.dumps(record), flush=True)
        browser.close()
    if failures:
        raise SystemExit(str(failures))


if __name__ == '__main__':
    main()

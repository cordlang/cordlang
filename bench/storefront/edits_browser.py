"""Compare each independent Shop edit in native ESM and handwritten React."""
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
from playwright.sync_api import sync_playwright, expect

from check import serve, SHOP, CLI, HERE
from edits import CASES, snapshot, edit


def exercise(browser, url, case, new):
    page = browser.new_page()
    errors = []
    page.on('pageerror', lambda error: errors.append(str(error)))
    page.set_default_timeout(5000)
    held = []
    try:
        if case == 'pending':
            page.route('**/beans.json', lambda r: held.append(r))
        if case == 'network':
            page.route('**/beans.json', lambda r: r.fulfill(status=503, body='offline'))
        page.goto(url, wait_until='domcontentloaded')
        text = lambda s: page.get_by_text(s, exact=True)
        if case in ('network', 'pending'):
            expect(page.get_by_text(new)).to_be_visible()
            if case == 'pending':
                assert held
                held.pop().fulfill(path=SHOP / 'public/beans.json')
                expect(page.locator('.coffee')).to_have_count(6)
            return
        cards = page.locator('.coffee')
        expect(cards).to_have_count(6)
        query = page.get_by_role('searchbox')
        if case == 'search':
            expect(query).to_have_attribute('placeholder', new)
        elif case == 'accessible-name':
            expect(query).to_have_accessible_name(new)
        elif case in ('empty', 'remove-notes'):
            query.fill('Durazno' if case == 'remove-notes' else 'xyz123')
            expect(cards).to_have_count(0)
            expect(text('Sin resultados' if case == 'remove-notes' else new)).to_be_visible()
        elif case == 'hide-details':
            expect(cards.locator('p')).to_have_count(0)
            expect(cards.first.locator('h3')).to_have_text('Bruma')
        elif case in ('title', 'subtitle', 'collection', 'cart'):
            expect(text(('Seis cafés de origen. ' if case == 'subtitle' else '') + new)).to_be_visible()
        else:
            cards.first.get_by_role('button').click()
            submit = page.locator('form button')
            if case == 'address':
                expect(page.get_by_label(new)).to_be_visible()
            elif case == 'remove':
                text(new).click()
                expect(page.locator('form')).to_have_count(0)
            elif case == 'submit':
                expect(submit).to_have_text(new)
            else:
                name = page.get_by_label('Nombre')
                address = page.get_by_label('Dirección')
                page.get_by_label('Correo').fill('ana@example.com')
                name.fill('A' if case == 'name-error' else 'Ana' if case == 'min-name' else 'Anna')
                address.fill('x' if case == 'address-error' else 'Calle 12' if case == 'min-address' else 'Calle 1234')
                submit.click()
                if case in ('min-name', 'min-address'):
                    expect(text('Escribe tu nombre completo' if case == 'min-name' else
                                'Completa tu dirección')).to_be_visible()
                    name.fill('Anna')
                    address.fill('Calle 1234')
                    submit.click()
                    expect(text('Pedido de prueba confirmado')).to_be_visible()
                else:
                    assert case in ('success', 'restart', 'name-error', 'address-error')
                    expect(text(new)).to_be_visible()
    finally:
        page.close()
        assert not errors, errors


def main():
    _, files = snapshot(SHOP)
    jsx = (HERE / 'react/App.jsx').read_text(encoding='utf8')
    modules = SHOP / 'dist/react/node_modules'
    esbuild = modules / '.bin' / ('esbuild.cmd' if os.name == 'nt' else 'esbuild')
    with tempfile.TemporaryDirectory() as tmp, sync_playwright() as pw:
        root = Path(tmp)
        shutil.copytree(SHOP / 'public', root / 'public')
        browser = pw.chromium.launch(executable_path=os.getenv('CHROMIUM_PATH'))
        for case, old, new, *react in CASES:
            left, right = react or (old, new)
            assert jsx.count(left) == 1
            for rel, content in edit(files, 'Shop', dict(before=old, after=new)).items():
                dest = root / rel
                dest.parent.mkdir(parents=True, exist_ok=True)
                dest.write_bytes(content)
            subprocess.run([CLI, 'build', 'esm'], cwd=root, check=True)
            dist = root / 'dist/esm'
            source = jsx.replace(left, right) + """
import {createRoot} from 'react-dom/client';
createRoot(document.getElementById('root')).render(<Shop/>);
"""
            subprocess.run([esbuild, '--jsx=automatic', '--loader=jsx', '--bundle',
                            '--outfile=dist/esm/reference.js', '--log-level=error'], cwd=root,
                           env=dict(os.environ, NODE_PATH=str(modules)), input=source.encode(), check=True)
            (dist / 'reference.html').write_text('<meta charset="utf-8"><div id="root"></div><script src="reference.js"></script>')
            with serve(dist) as url:
                for path in ('', 'reference.html'):
                    print(case, path or 'esm', flush=True)
                    exercise(browser, url + path, case, new)
        browser.close()


if __name__ == '__main__':
    main()

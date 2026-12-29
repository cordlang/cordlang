"""From repo root after make, run python3 bench/storefront/check.py [--built]."""
import contextlib
import functools
import http.server
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import threading
import time
import traceback

from playwright.sync_api import sync_playwright, expect

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
SHOP = HERE / 'cord'
CLI = ROOT / ('cordlang.exe' if os.name == 'nt' else 'cordlang')
TARGETS = ['react', 'svelte', 'vue']


def build():
    subprocess.run([CLI, 'check', '--json'], cwd=SHOP, check=True)
    for target in TARGETS:
        subprocess.run([CLI, 'run', target, '--check'], cwd=SHOP, check=True)
    react = SHOP / 'dist/react'
    app = react / 'src/App.jsx'
    saved = app.read_bytes()
    try:
        shutil.copyfile(HERE / 'react/App.jsx', app)
        subprocess.run(['npm.cmd' if os.name == 'nt' else 'npm', 'run', 'build',
                        '--', '--outDir', 'baseline'], cwd=react, check=True)
    finally:
        app.write_bytes(saved)


class Quiet(http.server.SimpleHTTPRequestHandler):
    def log_message(self, *args):
        pass


@contextlib.contextmanager
def serve(folder):
    handler = functools.partial(Quiet, directory=str(folder))
    with http.server.ThreadingHTTPServer(('127.0.0.1', 0), handler) as server:
        thread = threading.Thread(target=server.serve_forever, daemon=True)
        thread.start()
        try:
            yield f'http://127.0.0.1:{server.server_port}/'
        finally:
            server.shutdown()
            thread.join()


def wasm(browser):
    page = browser.new_page()
    files = {'/' + p.relative_to(SHOP).as_posix(): p.read_text(encoding='utf8')
             for p in (SHOP / 'src').rglob('*.cord')}
    with serve(ROOT / 'playground') as url:
        page.goto(url + 'cordlang.js')
        page.on('console',lambda msg: print(msg.text) if msg.text.startswith('SESSION ') else None)
        results = page.evaluate("""async files => {
          const mod = await (await import('/cordlang.js')).default();
          const compile = mod.cwrap('cordlang_compile_project','number',['string','string','string']);
          const targets = ['react','vue','svelte','esm'];
          const render = target => {
            const ptr = compile('/src/app.cord', JSON.stringify(files), target);
            try { return mod.UTF8ToString(ptr); }
            finally { mod._cordlang_free(ptr); }
          };
          const cold = targets.map(render);
          const key = '/src/components/Coffee.cord';
          const original = files[key];
          const variants = [original, original.replace('loma.', 'LOMA.'), original+'  @field 1\\n'];
          const reference = variants.map(source => {
            files[key] = source;
            return targets.map(render);
          });
          if (reference[1].some((v,i)=>v===cold[i]) ||
              reference[2].some(v=>JSON.parse(v).ok)) throw Error('Invalid edit fixture');
          mod._cordlang_session(1);
          let seed = 42;
          for (let i=0; i<500; ++i) {
            seed = (Math.imul(seed,1664525)+1013904223)>>>0;
            const n = seed%3, target = i%4;
            files[key] = variants[n];
            if (render(targets[target]) !== reference[n][target])
              throw Error('Stale WASM response at edit '+i);
          }
          if (mod._cordlang_session_hits() < 500) throw Error('Cache never warmed');
          mod._cordlang_session(0);
          if (mod._cordlang_session_hits()) throw Error('Session reset failed');
          // Alternate imports, delete/restore files and exceed the 16-entry pool.
          // An independent WASM instance stays cold for the entire comparison.
          const oracle = await (await import('/cordlang.js')).default();
          const baseline = oracle.cwrap('cordlang_compile_project','number',['string','string','string']);
          const shopPath = '/src/pages/Shop.cord';
          const shop = files[shopPath];
          const alt = '/src/components/Alternate.cord';
          let failures = 0;
          const elapsed = [];
          mod._cordlang_session(1);
          for (let i=0; i<500; ++i) {
            seed = (Math.imul(seed,1664525)+1013904223)>>>0;
            const choice = (seed>>>8)%8, target = targets[i%4];
            const label = String(i).padStart(4,'0');
            files[shopPath] = choice<3 ? shop.replace('components/Coffee','components/Alternate') : shop;
            files[key] = original.replace('loma.',label+'.');
            files[alt] = original.replace('loma.', 'alt'+label);
            if (choice===0) delete files[alt];
            if (choice===3) delete files[key];
            if (choice===4) files[key]+='  @step missing 1 "Invalid"\\n';
            if (choice===5) files[shopPath]=shop.replace('Tu bolsa','Bag '+label);
            const ptr = baseline('/src/app.cord',JSON.stringify(files),target);
            let expected;
            try { expected=oracle.UTF8ToString(ptr); }
            finally { oracle._cordlang_free(ptr); }
            const started=performance.now();
            const actual=render(target);
            elapsed.push(performance.now()-started);
            if (actual!==expected) throw Error('Stale project at '+i);
            if (!JSON.parse(actual).ok) failures++;
          }
          if (!failures || failures===500) throw Error('Expected both errors and successful edits');
          console.log('SESSION '+JSON.stringify({edits:500,failures,hits:mod._cordlang_session_hits(),
            p95Ms:elapsed.sort((a,b)=>a-b)[474]}));
          mod._cordlang_session(0);
          return cold.map((raw,i) => {
            const r = JSON.parse(raw);
            return [targets[i], r.ok, r.code?.length, r.diagnostics];
          });
        }""", files)
        print('WASM', results)
        assert all(ok and length for _, ok, length, _ in results)
    page.close()


def exercise(browser, target, url, width):
    page = browser.new_page(viewport={'width': width, 'height': 900}, reduced_motion='reduce')
    errors, calls = [], []
    page.on('pageerror', lambda exc: errors.append(str(exc)))
    page.on('request', lambda r: calls.append(r.url) if r.url.endswith('/beans.json') else None)
    page.set_default_timeout(3500)
    try:
        page.goto(url)
        cards = page.locator('.coffee')
        expect(cards).to_have_count(6)
        assert page.evaluate("document.documentElement.scrollWidth<=innerWidth")
        columns = page.locator('.catalog').evaluate("e=>getComputedStyle(e).gridTemplateColumns.split(' ').length")
        assert columns == (1 if width < 560 else 2 if width < 1120 else 3), columns
        assert page.locator('html').get_attribute('lang') == 'es'
        expect(cards.first.locator('p')).to_have_text('Durazno y miel')
        expect(page.locator('header a')).to_have_attribute('href', '#bolsa')
        assert cards.first.evaluate("e=>getComputedStyle(e).animationName") == 'none'
        if os.getenv('CAPTURE') and target == 'react':
            page.screenshot(path=f"{os.environ['CAPTURE']}/loma-{width}.png", full_page=True)
        page.reload()
        expect(cards).to_have_count(6)
        # Native preview intentionally sends no-store, unlike the static builds.
        assert len(calls) == (2 if target == 'esm' else 1), calls
        if target == 'esm':
            page.route('**/beans.json', lambda r: r.fulfill(
                path=SHOP / 'public/beans.json', headers={'cache-control': 'public'}))
            page.reload()
            expect(cards).to_have_count(6)
            page.reload()
            expect(cards).to_have_count(6)
            assert len(calls) == 3, calls
            page.unroute('**/beans.json')
        search = page.get_by_role('searchbox', name='Buscar café')
        search.fill('CAcAo')
        expect(cards).to_have_count(2)
        search.fill('xxxxx')
        expect(page.get_by_text('Sin resultados')).to_be_visible()
        search.fill('')
        expect(cards).to_have_count(6)
        search.press('Tab')
        first = cards.first.get_by_role('button')
        expect(first).to_be_focused()
        first.press('Enter')
        expect(first).to_have_text(re.compile(r'Añadir\s*\(\s*1\s*\)'))
        first.click()
        cards.nth(1).get_by_role('button').click()
        total = page.locator('aside strong')
        expect(total).to_contain_text('123000')
        page.get_by_role('button', name='Quitar').first.click()
        expect(total).to_contain_text('81000')
        expect(first).to_have_text(re.compile(r'Añadir\s*\(\s*1\s*\)'))
        submit = page.get_by_role('button', name='Confirmar pedido')
        submit.click()
        assert page.locator('form input:invalid').count() == 3
        name = page.get_by_label('Nombre')
        email = page.get_by_label('Correo')
        address = page.get_by_label('Dirección')
        name.fill('A')
        email.fill('bad')
        address.fill('x')
        submit.click()
        assert not email.evaluate('e=>e.validity.valid')
        email.fill('ana@example.com')
        submit.click()
        expect(page.get_by_role('alert')).to_have_count(2)
        name.fill('Ana')
        address.fill('Calle 72 # 10')
        address.press('Enter')
        expect(page.get_by_text('Pedido de prueba confirmado')).to_be_visible()
        if width == 1280:
            calls.clear()
            page.evaluate('sessionStorage.clear()')
            page.route('**/beans.json', lambda r: r.fulfill(status=503, body='offline'))
            page.reload()
            expect(page.get_by_text(re.compile('No pudimos'))).to_be_visible()
            assert len(calls) == 3, calls
            page.unroute('**/beans.json')
            page.reload()
            expect(cards).to_have_count(6)
        assert not errors, errors
        print('PASS', target, width, flush=True)
    finally:
        if errors:
            print(target, errors[:3])
        page.close()


def main():
    if '--built' not in sys.argv:
        build()
    failures = []
    with contextlib.ExitStack() as stack:
        pw = stack.enter_context(sync_playwright())
        browser = pw.chromium.launch(executable_path=os.getenv('CHROMIUM_PATH'))
        wasm(browser)
        preview = subprocess.Popen([CLI, 'run', '--no-open'], cwd=SHOP)
        stack.callback(preview.wait, 5)
        stack.callback(preview.terminate)
        time.sleep(.5)
        assert preview.poll() is None, 'Port 4173 required'
        targets = {'esm': 'http://127.0.0.1:4173/'}
        for t in TARGETS + ['manual']:
            path = 'react/baseline' if t == 'manual' else t + '/dist'
            targets[t] = stack.enter_context(serve(SHOP / 'dist' / path))
        for t, url in targets.items():
            for w in [1280, 768, 390]:
                try:
                    exercise(browser, t, url, w)
                except Exception:
                    traceback.print_exc()
                    failures.append((t,w))
                    break
        browser.close()
    if failures:
        raise SystemExit(str(failures))


if __name__ == '__main__':
    main()

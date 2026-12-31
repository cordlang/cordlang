"""Development-only local UI flows. Demo login has no authentication backend."""
from contextlib import ExitStack
import os
from pathlib import Path
import subprocess
import sys

from playwright.sync_api import sync_playwright, expect

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'bench/storefront'))
from check import serve, CLI, TARGETS

APP = ROOT / 'bench/compare/flows'


def exercise(browser, url, offline):
    page = browser.new_page()
    errors = []
    page.on('pageerror', lambda error: errors.append(str(error)))
    page.route('**/options.json', lambda route: route.fulfill(
        status=503 if offline else 200, json={'ready': not offline}))
    requests = []
    pending = []

    def validation(route):
        requests.append(route.request.url)
        if len(requests) == 2:
            pending.append(route)
            return
        route.fulfill(status=422 if len(requests) == 1 else 200, json={'valid': len(requests) > 1})

    page.route('**/validation.json', validation)
    text = lambda name: page.get_by_text(name, exact=True)
    try:
        page.goto(url)
        page.get_by_label('User').fill('demo')
        page.get_by_label('Code').fill('0000')
        text('Enter').click()
        expect(text('Invalid demo details')).to_be_visible()
        expect(text('Records')).to_have_count(0)
        page.get_by_label('Code').fill('1234')
        text('Enter').click()
        expect(text('Invalid demo details')).to_have_count(0)
        text('Records').click()
        expect(text('Options unavailable' if offline else 'Options available')).to_be_visible()
        expect(text('Sol')).to_be_visible()
        for value in ('Luz', 'Ana'):
            page.get_by_label('Record', exact=True).fill(value)
            text('Save').click()
            expect(text(value)).to_be_visible()
        expect(text('Sol')).to_be_visible()
        expect(text('Luz')).to_have_count(0)
        page.get_by_label('Search').fill('Lu')
        expect(text('Ana')).to_have_count(0)
        page.get_by_label('Search').fill('An')
        expect(text('Ana')).to_be_visible()
        text('Delete').click()
        page.get_by_label('Search').fill('')
        expect(text('Ana')).to_have_count(0)
        expect(text('Delete')).to_have_count(0)
        expect(text('Sol')).to_be_visible()
        review = page.get_by_label('Review content')
        review.fill('Draft')
        review.press('Enter')
        expect(text('Review failed')).to_be_visible()
        expect(review).to_be_focused()
        text('Edit again').click()
        with page.expect_request('**/validation.json'):
            text('Review').click()
        expect(text('Checking')).to_be_visible()
        text('Edit again').click()
        review.fill('Corrected')
        text('Review').click()
        expect(text('Review passed')).to_be_visible()
        assert len(pending) == 1 and len(requests) == 3, requests
        pending.pop().fulfill(status=422, json={'valid': False})
        page.evaluate('() => new Promise(done => requestAnimationFrame(() => requestAnimationFrame(done)))')
        expect(text('Review passed')).to_be_visible()
        expect(text('Review failed')).to_have_count(0)
        # A single JS task dispatches all clicks before a queued render.
        def batch(*buttons):
            page.evaluate("""names => {
              for (const name of names) {
                const b = [...document.querySelectorAll('button')].find(x => x.textContent.trim() === name);
                if (!b) throw Error(name);
                b.click();
              }
            }""", list(buttons))
        batch('Raise', 'Raise', 'Flip', 'Flip')
        expect(text('Score 4')).to_be_visible()
        expect(text('Idle')).to_be_visible()
        batch('Raise', 'Clear', 'Raise', 'Flip')
        expect(text('Score 2')).to_be_visible()
        expect(text('Active')).to_be_visible()
        batch('Raise', 'Clear')
        expect(text('Score 0')).to_be_visible()
        text('Broken link').click()
        expect(text('Page not found')).to_be_visible()
        page.go_back()
        expect(text('Records')).to_be_visible()
        page.go_forward()
        expect(text('Page not found')).to_be_visible()
        text('Return').click()
        expect(text('Workspace')).to_be_visible()
        assert not errors, errors
    finally:
        page.close()


def main():
    if '--built' not in sys.argv:
        subprocess.run([CLI, 'check'], cwd=APP, check=True)
        for target in TARGETS:
            subprocess.run([CLI, 'run', target, '--check'], cwd=APP, check=True)
    with ExitStack() as stack:
        pw = stack.enter_context(sync_playwright())
        browser = pw.chromium.launch(executable_path=os.getenv('CHROMIUM_PATH'))
        subprocess.run([CLI, 'build', 'esm'], cwd=APP, check=True)
        urls = {t: stack.enter_context(serve(APP / 'dist' / t / 'dist')) for t in TARGETS}
        urls['esm'] = stack.enter_context(serve(APP / 'dist/esm'))
        for target, url in urls.items():
            for offline in (False, True):
                print(target, 'offline' if offline else 'online', flush=True)
                exercise(browser, url, offline)
        browser.close()


if __name__ == '__main__':
    main()

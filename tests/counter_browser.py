"""Check a running preview or a built site serving bench/compare/cases/counter."""
import argparse
import os
from playwright.sync_api import sync_playwright, expect

def check(browser, url, capture):
    page = browser.new_page(viewport={"width": 540, "height": 266}, device_scale_factor=2)
    errors = []
    page.on("pageerror", lambda exc: errors.append(str(exc)))
    try:
        page.goto(url)
        expect(page.get_by_role("heading", name="Counter")).to_be_visible()
        expect(page.get_by_text("Count: 0", exact=True)).to_be_visible()
        for button, value in [("+", 1), ("+", 2), ("-", 1), ("Reset", 0)]:
            page.get_by_role("button", name=button, exact=True).click()
            expect(page.get_by_text(f"Count: {value}", exact=True)).to_be_visible()
            expect(page.get_by_text(str(value), exact=True)).to_be_visible()
            if capture and value == 2:
                page.mouse.move(1, 1)
                page.screenshot(path=capture, full_page=True)
        if errors:
            raise RuntimeError(errors)
        print("PASS", url)
    finally:
        page.close()

if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("urls", nargs="+")
    parser.add_argument("--capture", help="Screenshot the first URL after two increments")
    args = parser.parse_args()
    with sync_playwright() as pw:
        browser = pw.chromium.launch(executable_path=os.getenv("CHROMIUM_PATH"))
        for index, url in enumerate(args.urls):
            check(browser, url, args.capture if index == 0 else None)
        browser.close()

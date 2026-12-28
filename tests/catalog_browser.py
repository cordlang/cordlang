"""Exercise sibling branches, keyed rows and async data in each official target."""
import os
import sys
from playwright.sync_api import sync_playwright, expect


def check(browser, url):
    page = browser.new_page(viewport={"width": 390, "height": 844})
    errors = []
    page.on("pageerror", lambda error: errors.append(str(error)))
    try:
        page.goto(url)
        def text(value):
            return page.get_by_text(value, exact=True)
        expect(page.locator("h2").filter(has_text="Lamp")).to_be_visible()
        expect(text("Oak")).to_be_visible()
        expect(text("49")).to_be_visible()
        expect(text("Unavailable")).to_have_count(1)
        for hidden in ("0", "Offer", "Desk", "Loading", "Try again", "Closed"):
            expect(text(hidden)).to_have_count(0)
        page.get_by_role("button", name="Choose").click()
        expect(page.get_by_role("heading", level=3, name="Lamp", exact=True)).to_be_visible()
        toggle = page.get_by_role("button", name="Toggle")
        toggle.click()
        expect(text("Closed")).to_be_visible()
        expect(page.locator("h2").filter(has_text="Lamp")).to_have_count(0)
        toggle.click()
        expect(page.locator("h2").filter(has_text="Lamp")).to_be_visible()
        expect(page.get_by_role("heading", level=3, name="Lamp", exact=True)).to_be_visible()
        page.route("**/api/products.json", lambda route: route.fulfill(status=503, body="offline"))
        page.reload()
        expect(text("Try again")).to_be_visible()
        for hidden in ("Loading", "Lamp", "Closed"):
            expect(text(hidden)).to_have_count(0)
        page.unroute("**/api/products.json")
        rows = [{"id": i, "name": f"Item {i}", "active": True,
                 "price": i + 1, "description": "Stock"} for i in range(100)]
        page.route("**/api/products.json", lambda route: route.fulfill(json=rows))
        page.reload()
        choose = page.get_by_role("button", name="Choose")
        expect(choose).to_have_count(100)
        choose.last.click()
        expect(page.get_by_role("heading", level=3, name="Item 99", exact=True)).to_be_visible()
        toggle.click()
        expect(choose).to_have_count(0)
        toggle.click()
        expect(choose).to_have_count(100)
        expect(page.get_by_role("heading", level=3, name="Item 99", exact=True)).to_be_visible()
        if errors:
            raise RuntimeError(errors)
        print("PASS", url)
    finally:
        page.close()


if __name__ == "__main__":
    if not sys.argv[1:]:
        raise SystemExit("Supply at least one catalog URL")
    with sync_playwright() as pw:
        browser = pw.chromium.launch(executable_path=os.getenv("CHROMIUM_PATH"))
        for url in sys.argv[1:]:
            check(browser, url)
        browser.close()

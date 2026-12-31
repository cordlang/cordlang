"""Browser oracle for list_if.selection. Expectations are independent of its fixtures."""
import json
from pathlib import Path
from urllib.parse import urlsplit

from playwright.sync_api import expect


ACTION_MS = 5_000
NAVIGATION_MS = 15_000
FIRST_ID, SECOND_ID = "row-17", "row-42"


class Failure(Exception):
    def __init__(self, reason, **evidence):
        super().__init__(reason)
        self.reason = reason
        self.evidence = evidence


def unique_visible(locator):
    expect(locator).to_have_count(1, timeout=ACTION_MS)
    expect(locator).to_be_visible(timeout=ACTION_MS)
    return locator


def select_button(page, label):
    # The button and the exact label must share a parent. Do not select by index.
    siblings = label.locator("..").locator(":scope > *")
    return unique_visible(siblings.and_(page.get_by_role("button", name="Select", exact=True)))


def visible_state(status):
    unique_visible(status)
    return " ".join(status.inner_text().split())


def transition(status, previous, expected_id, reason):
    # First observe a change. Timing out while waiting for the desired value is
    # not evidence that a different ID was selected.
    try:
        expect(status).not_to_have_text(previous, use_inner_text=True, timeout=ACTION_MS)
    except AssertionError as exc:
        raise Failure("NO_STATUS_TRANSITION", expected=expected_id,
                      actual=visible_state(status)) from exc
    text = visible_state(status)
    if text == "Selected: " + expected_id:
        return text
    for known in (FIRST_ID, SECOND_ID):
        if text == "Selected: " + known:
            raise Failure(reason, expected=expected_id, actual=known)
    raise Failure("INVALID_STATUS", expected=expected_id, actual=text[:200])


def exercise(page):
    unique_visible(page.get_by_role("heading", level=1, name="Items", exact=True))
    unique_visible(page.get_by_text("Hint: click items", exact=True))
    ana = unique_visible(page.get_by_text("Ana", exact=True))
    luz = unique_visible(page.get_by_text("Luz", exact=True))
    # Inspect only observable DOM order and grouping, never framework data or IDs.
    if not luz.evaluate("""(luz, ana) => ana.parentElement !== luz.parentElement &&
        !!(ana.compareDocumentPosition(luz) & Node.DOCUMENT_POSITION_FOLLOWING)""",
                        ana.element_handle()):
        raise Failure("ROW_ORDER")
    expect(page.get_by_role("button", name="Select", exact=True)).to_have_count(2, timeout=ACTION_MS)
    a_button, b_button = select_button(page, ana), select_button(page, luz)
    status = unique_visible(page.get_by_role("status"))
    previous = visible_state(status)
    if previous != "Selected: none":
        raise Failure("INITIAL_STATUS", expected="Selected: none", actual=previous[:200])

    b_button.click()
    previous = transition(status, previous, SECOND_ID, "SELECT_SECOND_ID")
    a_button.focus()
    expect(a_button).to_be_focused(timeout=ACTION_MS)
    page.keyboard.press("Enter")
    previous = transition(status, previous, FIRST_ID, "KEYBOARD_FIRST_ID")
    b_button.click()
    transition(status, previous, SECOND_ID, "RESELECT_SECOND_ID")


def _url_identity(url):
    parts = urlsplit(url)
    return parts.scheme, parts.netloc, parts.path or "/", parts.query, parts.fragment


def verify(url, browser, artifact_dir):
    """Exercise a fresh context of the supplied synchronous Playwright Browser."""
    stage = "launch"
    context = page = None
    errors = []
    evidence = {}
    status, reason = "fail", "NAVIGATION"
    try:
        context = browser.new_context()
        page = context.new_page()
        page.set_default_timeout(ACTION_MS)
        page.on("pageerror", lambda exc: errors.append(("PAGE_ERROR", str(exc))))
        page.on("console", lambda msg: errors.append(("CONSOLE_ERROR", msg.text))
                if msg.type == "error" else None)
        response = page.goto(url, wait_until="domcontentloaded", timeout=NAVIGATION_MS)
        if (response is None or response.status != 200 or
                _url_identity(page.url) != _url_identity(url)):
            raise Failure("NAVIGATION", actual=f"{response.status if response else '?'} {page.url}")
        stage, reason = "interaction", "DOM_CONTRACT"
        exercise(page)
        status, reason = "pass", "OK"
    except Failure as exc:
        reason, evidence = exc.reason, exc.evidence
    except Exception as exc:
        evidence = {"detail": str(exc)[:2000]}
    finally:
        # Let rendering and queued browser events from the last action settle,
        # including when the oracle already observed the wrong ID. No fixed sleep.
        try:
            if page:
                page.wait_for_function("""() => new Promise(resolve => {
                    requestAnimationFrame(() => requestAnimationFrame(() => resolve(true)));
                })""", timeout=ACTION_MS)
        except Exception as exc:
            status, reason, evidence = "fail", "PAGE_SETTLE", {"detail": str(exc)[:2000]}
        if status == "fail" or errors:
            out = Path(artifact_dir)
            try:
                out.mkdir(parents=True, exist_ok=True)
                if page and not page.is_closed():
                    page.screenshot(path=str(out / "failure.png"), timeout=ACTION_MS)
            except Exception as exc:
                status, reason, evidence = "fail", "CAPTURE_FAILED", {"detail": str(exc)[:2000]}
        try:
            if context:
                context.close()
        except Exception as exc:
            status, reason, evidence = "fail", "CONTEXT_CLOSE", {"detail": str(exc)[:2000]}
        if errors:
            status, reason = "fail", errors[0][0]
            evidence = {"detail": "\n".join(f"{kind}: {message}" for kind, message in errors)[:4000]}
    result = {"stage": stage, "status": status, "reason": reason, **evidence}
    if status == "fail":
        out = Path(artifact_dir)
        out.mkdir(parents=True, exist_ok=True)
        (out / "failure.json").write_text(json.dumps(result, ensure_ascii=False) + "\n",
                                          encoding="utf-8")
    return result

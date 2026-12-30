#!/usr/bin/env python3
"""Build isolated list_if fixtures, exercise their production output and record evidence."""
import argparse
import functools
import hashlib
import http.server
import importlib.metadata
import json
import os
from pathlib import Path
import re
import shutil
import signal
import subprocess
import sys
import tempfile
import threading
from contextlib import ExitStack, contextmanager
from urllib.request import ProxyHandler, build_opener

ROOT = Path(__file__).resolve().parents[1]
CASE = ROOT / "bench/compare/cases/list_if"
TEMPLATE = ROOT / "templates/counter"
EXT = {"react": "jsx", "svelte": "svelte", "vue": "vue"}
IDS = ["cord-esm", *("cord-" + t for t in EXT), *("manual-" + t for t in EXT)]
MUTANT = "mutant-react-first-id"
ROWS = [{"id": "row-17", "name": "Ana"}, {"id": "row-42", "name": "Luz"}]
CHECK_TIMEOUT, INSTALL_TIMEOUT, BUILD_TIMEOUT, HTTP_TIMEOUT = 30, 240, 120, 5


def git(*args):
    return subprocess.check_output(["git", "-C", ROOT, *args], timeout=CHECK_TIMEOUT).decode()


def clean_candidate(commit):
    if not re.fullmatch(r"[0-9a-f]{40}", commit) or git("rev-parse", "HEAD").strip() != commit:
        raise ValueError("candidate HEAD changed or is not a full SHA")
    if "GITHUB_SHA" in os.environ and os.environ["GITHUB_SHA"] != commit:
        raise ValueError("HEAD does not match GITHUB_SHA")
    # Porcelain can omit edits to assume-unchanged (h) or skip-worktree (S/s) entries.
    if any(not entry.startswith("H ") for entry in git("ls-files", "-v", "-z").split("\0") if entry):
        raise ValueError("candidate index must not hide tracked files (assume-unchanged or skip-worktree)")
    if git("status", "--porcelain=v1", "--untracked-files=all"):
        raise ValueError("candidate checkout must be clean (index, worktree and untracked files)")


def tracked_files():
    paths = git("ls-files", "-z", "--", "templates/counter", "bench/compare/cases/list_if",
                "tests/list_if_browser.py", "tests/list_if_mutation.py",
                "tests/run_list_if_browser.py").split("\0")
    tracked = {ROOT / p for p in paths if p}
    fixtures = [CASE / "app.cord", CASE / "host/HomePage.cord", CASE / "host/rows.json"]
    fixtures += [CASE / name for ext in EXT.values()
                 for name in (f"ListIf.{ext}", f"host/App.{ext}")]
    required = fixtures + [ROOT / "tests" / name for name in
                           ("list_if_browser.py", "list_if_mutation.py", "run_list_if_browser.py")]
    if any(p not in tracked or p.resolve() != p or not p.is_file() for p in required):
        raise ValueError("runner, oracle, mutator and fixture sources must be tracked regular files")
    return sorted(p.relative_to(TEMPLATE) for p in tracked if p.is_relative_to(TEMPLATE))


def stage_project(dest, template_paths):
    # Copy only tracked template entries, never a local dist, dependency cache or ignored file.
    for rel in template_paths:
        src = TEMPLATE / rel
        if src.resolve() != src or not src.is_file():
            raise ValueError(f"invalid template entry: {rel}")
        out = dest / rel
        out.parent.mkdir(exist_ok=True, parents=True)
        shutil.copyfile(src, out)
    shutil.copyfile(CASE / "app.cord", dest / "src/components/ListDemo.cord")
    shutil.copyfile(CASE / "host/HomePage.cord", dest / "src/app.cord")
    (dest / "public").mkdir(exist_ok=True)
    shutil.copyfile(CASE / "host/rows.json", dest / "public/rows.json")


def check_ir(dump):
    # A path is the stack of nodes at increasing indentation, without diagnostic spans.
    stack, paths = [], set()
    for line in dump.splitlines():
        indent = len(line) - len(line.lstrip())
        name = re.sub(r"\s+@\d+:\d+\s*$", "", line.strip())
        while stack and stack[-1][0] >= indent:
            stack.pop()
        stack.append((indent, name))
        paths.add(tuple(n for _, n in stack))
    for component in (p for p in paths if p[-1] == "COMPONENT ListDemo"):
        if any(component + ("PROPs", prop) not in paths for prop in ("PROP items", "PROP selectItem")):
            continue
        loops = (p for p in paths if p[:len(component)] == component and p[-1] == "FOR item in items")
        for loop in loops:
            if loop + ("ATTR key = item.id",) in paths and any(
                p[:len(loop)] == loop and p[-2:] == ("ELEMENT <btn>", "EVENT @click = selectItem(item.id)")
                for p in paths
            ):
                return
    raise ValueError("ListDemo IR missing its props, keyed FOR or nested button callback")


def check_emit(target, source):
    key, event = {
        "esm": (r"\bkeyed\(\s*item\.id\s*,", r"\bonClick:\s*\([^)]*\)\s*=>\s*\{\s*"),
        "react": (r"\bkey=\{\s*item\.id\s*\}", r"\bonClick=\{\s*\(\s*\)\s*=>\s*"),
        "svelte": (r"\{#each\s+[^}]+\bas\s+item\s*\(\s*item\.id\s*\)\s*\}",
                   r"\bonclick=\{\s*\(\s*\)\s*=>\s*"),
        "vue": (r':key="\s*item\.id\s*"', r'@click="\s*\(\s*\)\s*=>\s*'),
    }[target]
    if not re.search(key, source) or not re.search(event + r"selectItem\(\s*item\.id\s*\)", source):
        raise ValueError(f"{target} child is missing item.id key or deferred selectItem(item.id)")


class FixtureHandler(http.server.SimpleHTTPRequestHandler):
    def do_GET(self):
        if self.path == "/favicon.ico" and not (Path(self.directory) / "favicon.ico").exists():
            self.send_response(204)
            self.end_headers()
        else:
            super().do_GET()

    def log_message(self, fmt, *args):
        print(fmt % args, file=self.server.request_log, flush=True)


@contextmanager
def serve(dist, log):
    if not (dist / "index.html").is_file() or not (dist / "rows.json").is_file():
        raise ValueError("distribution is missing index.html or rows.json")
    handler = functools.partial(FixtureHandler, directory=str(dist))
    with log.open("w", encoding="utf-8") as requests, http.server.ThreadingHTTPServer(
        ("127.0.0.1", 0), handler
    ) as server:
        server.request_log = requests
        worker = threading.Thread(target=server.serve_forever, daemon=True)
        worker.start()
        try:
            url = f"http://127.0.0.1:{server.server_port}"
            client = build_opener(ProxyHandler({}))
            for path in ("/", "/rows.json"):
                with client.open(url + path, timeout=HTTP_TIMEOUT) as response:
                    if response.status != 200 or response.geturl() != url + path:
                        raise ValueError(f"expected HTTP 200 on fixture {path}")
                    if path == "/rows.json" and json.load(response) != ROWS:
                        raise ValueError("unexpected served /rows.json data")
            yield url
        finally:
            server.shutdown()
            worker.join()


def copy_scaffold(source, dest):
    # node_modules is reusable; copy its bytes/symlinks, not its mutable Vite caches.
    # Do NOT exclude package-internal dist directories.
    def ignore(directory, names):
        if Path(directory) == source:
            return {"dist", "build", ".vite"}
        if Path(directory) == source / "node_modules":
            return {".vite", ".vite-temp", ".cache"}
        return set()
    shutil.copytree(source, dest, symlinks=True, ignore=ignore)


def result(variant):
    return {"id": variant, "status": "not_run", "stage": "check", "reason": "not started"}


class Runner:
    def __init__(self, output):
        self.output = output
        self.report = {
            "schema": 1, "case": "list_if.selection", "commit": None,
            "variants": [result(i) for i in IDS],
            "mutation": {**result(MUTANT), "expected": None, "actual": None},
            "metadata": {"packages": {}},
        }
        self.records = {r["id"]: r for r in [*self.report["variants"], self.report["mutation"]]}
        self.current = None
        self.stage = "check"

    def start(self, variant, stage):
        self.current, self.stage = self.records[variant], stage
        self.logs = self.output / "logs" / variant
        self.logs.mkdir()
        print(f"==> {variant}", flush=True)

    def command(self, label, args, cwd, timeout):
        # Timeouts terminate this invocation's own process group on POSIX (including npm children).
        out_path = self.logs / (label + ".stdout.log")
        err_path = self.logs / (label + ".stderr.log")
        with out_path.open("wb") as out, err_path.open("wb") as err:
            proc = subprocess.Popen(args, cwd=cwd, stdout=out, stderr=err,
                                    start_new_session=os.name == "posix")
            try:
                rc = proc.wait(timeout=timeout)
            except (subprocess.TimeoutExpired, KeyboardInterrupt):
                if os.name == "posix":
                    try:
                        os.killpg(proc.pid, signal.SIGKILL)
                    except ProcessLookupError:
                        pass
                else:
                    proc.kill()
                proc.wait()
                raise
        if rc:
            raise RuntimeError(f"{label} exited {rc}; see logs/{self.current['id']}/{err_path.name}")
        return out_path.read_text(encoding="utf-8", errors="replace")

    def browser_check(self, dist, browser, verify, mutation_predicate=None):
        self.stage = "launch"
        with serve(dist, self.logs / "http.log") as url:
            self.stage = "interaction"
            observed = verify(url, browser, self.logs)
        if observed.get("stage") not in ("launch", "interaction") or not observed.get("reason"):
            raise ValueError("invalid oracle result")
        (self.logs / "oracle.json").write_text(json.dumps(observed, ensure_ascii=False) + "\n",
                                              encoding="utf-8")
        allowed = ("stage", "reason", "expected", "actual") if mutation_predicate else ("stage", "reason")
        summary = {k: observed[k] for k in allowed if k in observed}
        if mutation_predicate:
            if mutation_predicate(observed):  # classify the unfiltered oracle evidence
                self.current.update(summary, status="detected")
                return
            if observed.get("status") == "pass":
                summary.update(reason="MUTATION_SURVIVED")
        elif observed.get("status") == "pass" and observed["stage"] == "interaction":
            self.current.update(summary, status="pass")
            return
        self.current.update(summary, status="fail")
        raise RuntimeError(f"{self.current['id']}: {self.current['reason']}")

    def build(self, work, npm):
        self.stage = "build"
        if not (work / "node_modules").is_dir():
            self.command("npm-install", [npm, "install", "--no-audit", "--no-fund"], work, INSTALL_TIMEOUT)
        manifest = json.loads((work / "package.json").read_text())
        packages = sorted({*manifest.get("dependencies", {}), *manifest.get("devDependencies", {})})
        self.report["metadata"]["packages"][self.current["id"]] = {
            k: json.loads((work / "node_modules" / k / "package.json").read_text())["version"]
            for k in packages
        }
        self.command("npm-build", [npm, "run", "build"], work, BUILD_TIMEOUT)
        return work / "dist"

    def execute(self, work, stack):
        self.start("cord-esm", "check")
        commit = self.report["commit"] = git("rev-parse", "HEAD").strip()
        clean_candidate(commit)
        template_paths = tracked_files()
        project = work / "cord-esm"
        stage_project(project, template_paths)
        binary = ROOT / ("cordlang.exe" if os.name == "nt" else "cordlang")
        override = os.getenv("CORDLANG_TEST_CLI")
        cli = Path(override).resolve() if override else binary
        if override and (os.getenv("CI") or os.getenv("GITHUB_ACTIONS")):
            raise ValueError("CORDLANG_TEST_CLI is for development only; CI must build the candidate")
        self.report["metadata"]["cli"] = {
            "origin": "CORDLANG_TEST_CLI" if override else "checkout",
            "path": str(cli), "sha256": hashlib.sha256(cli.read_bytes()).hexdigest(),
            "version": self.command("cli-version", [cli, "--version"], project, CHECK_TIMEOUT).strip(),
        }
        child = "src/components/ListDemo.cord"
        for label, paths in [("child", [child]), ("project", [])]:
            if json.loads(self.command("check-" + label, [cli, "check", "--json", *paths],
                                       project, CHECK_TIMEOUT)) != []:
                raise ValueError(f"{label}: expected empty diagnostic array")
        self.stage = "ir"
        check_ir(self.command("child-ir", [cli, "compile", child, "--ir"], project, CHECK_TIMEOUT))
        self.stage = "build"
        self.command("build-esm", [cli, "build", "esm"], project, BUILD_TIMEOUT)
        dist = project / "dist/esm"
        self.inspect("esm", dist / "src/components/ListDemo.js", dist / "src/app.js")
        self.stage = "launch"
        from playwright.sync_api import sync_playwright
        from list_if_browser import verify
        from list_if_mutation import is_expected_mutation, mutate_first_id
        pw = stack.enter_context(sync_playwright())
        browser = pw.chromium.launch(executable_path=os.environ.get("CHROMIUM_PATH"), timeout=30_000)
        stack.callback(browser.close)
        self.report["metadata"].update(playwright=importlib.metadata.version("playwright"),
                                       chromium=browser.version)
        self.browser_check(dist, browser, verify)
        scaffolds = {}
        for target, ext in EXT.items():
            self.start("cord-" + target, "build")
            if target == "react":
                npm = shutil.which("npm.cmd" if os.name == "nt" else "npm")
                if not npm:
                    raise ValueError("npm not found")
                self.report["metadata"].update(
                    node=self.command("node-version", ["node", "--version"], work, CHECK_TIMEOUT).strip(),
                    npm=self.command("npm-version", [npm, "--version"], work, CHECK_TIMEOUT).strip())
            project = work / self.current["id"]
            stage_project(project, template_paths)
            self.command("scaffold", [cli, "run", target], project, BUILD_TIMEOUT)
            scaffold = scaffolds[target] = project / "dist" / target
            self.inspect(target, scaffold / f"src/components/ListDemo.{ext}",
                         scaffold / f"src/pages/CordAppPage.{ext}")
            dist = self.build(scaffold, npm)
            self.browser_check(dist, browser, verify)
        for target, ext in EXT.items():
            self.start("manual-" + target, "build")
            manual = work / self.current["id"]
            copy_scaffold(scaffolds[target], manual)
            shutil.copyfile(CASE / f"host/App.{ext}", manual / f"src/App.{ext}")
            shutil.copyfile(CASE / f"ListIf.{ext}", manual / f"src/components/ListIf.{ext}")
            self.browser_check(self.build(manual, npm), browser, verify)

        self.start(MUTANT, "build")
        mutant = work / MUTANT
        copy_scaffold(work / "manual-react", mutant)
        jsx = mutant / "src/components/ListIf.jsx"
        if jsx.read_bytes() != (CASE / "ListIf.jsx").read_bytes():
            raise ValueError("mutant baseline is not identical to the healthy manual JSX")
        mutate_first_id(jsx)
        self.browser_check(self.build(mutant, npm), browser, verify, is_expected_mutation)
        self.stage = "check"
        clean_candidate(commit)

    def inspect(self, target, child, parent):
        self.stage = "emit"
        if not parent.is_file():
            raise ValueError(f"{target}: generated parent not found ({parent.name})")
        source = child.read_text(encoding="utf-8")
        (self.logs / ("child-emitted" + child.suffix)).write_text(source, encoding="utf-8")
        check_emit(target, source)

    def run(self):
        rc = 0
        try:
            with tempfile.TemporaryDirectory(prefix="cord-list-if-") as tmp, ExitStack() as stack:
                self.execute(Path(tmp), stack)
        except (Exception, KeyboardInterrupt) as exc:
            rc = 1
            reason = f"{type(exc).__name__}: {exc}"
            print(reason, file=sys.stderr)
            if self.current is not None and self.current["status"] != "fail":
                self.current.update(status="fail", stage=self.stage, reason=reason)
            self.report["error"] = reason
            for r in self.records.values():
                if r["status"] == "not_run":
                    r.update(stage=self.stage, reason=f"not started after: {reason}")
        path = self.output / "behavior.json"
        tmp = path.with_suffix(".tmp")
        tmp.write_text(json.dumps(self.report, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
        tmp.replace(path)
        return rc


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--results", required=True, type=Path,
                        help="new or empty directory outside the repository for this attempt")
    output = parser.parse_args().results.resolve()
    if output == ROOT or ROOT in output.parents:
        parser.error("--results must be outside the checkout")
    output.mkdir(parents=True, exist_ok=True)
    if any(output.iterdir()):
        parser.error("--results must be new or empty; no old evidence may be reused")
    try:
        (output / "logs").mkdir()  # exclusive claim if two invocations chose this empty directory
    except FileExistsError:
        parser.error("--results is already in use")
    return Runner(output).run()


if __name__ == "__main__":
    sys.dont_write_bytecode = True
    raise SystemExit(main())

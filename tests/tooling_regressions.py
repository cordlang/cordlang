#!/usr/bin/env python3
"""CLI and stdio LSP regressions; works with native Windows or POSIX builds."""
import json
import queue
import re
import threading
import time
import urllib.error
import urllib.request
import os
import subprocess
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
CLI = Path(os.getenv("CORDLANG_TEST_CLI", ROOT / ("cordlang.exe" if os.name == "nt" else "cordlang"))).resolve()


def cli(project, *args, success=True):
    res = subprocess.run([CLI, *args], cwd=project, capture_output=True, timeout=30)
    assert (res.returncode == 0) == success, (args, res.returncode, res.stdout, res.stderr)
    return res.stdout.decode("utf8")


def write(path, text):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text, encoding="utf8")
    return path


def lsp(project, messages, oversized=False):
    requests = []
    for i, msg in enumerate(messages):
        body = json.dumps({"jsonrpc": "2.0", **msg}, ensure_ascii=True).encode("utf8")
        # Case-insensitive HTTP-like framing; include one padded oversized frame
        # whose body must be discarded without interpreting it as headers.
        field = "content-length" if i % 2 else "Content-Length"
        requests.append(f"{field}: {len(body)}\r\n\r\n".encode() + body)
        if oversized and i == 0:
            large = b"X" * (4 * 1024 * 1024)
            requests.append(f"Content-Length: {len(large)}\r\n\r\n".encode() + large)
    res = subprocess.run([CLI, "lsp"], cwd=project, input=b"".join(requests),
                         capture_output=True, timeout=30)
    assert res.returncode == 0, (res.returncode, res.stderr)
    buf = res.stdout
    frames = []
    while buf:
        head, buf = buf.split(b"\r\n\r\n", 1)
        size = int(head.split(b":", 1)[1])
        assert len(buf) >= size
        frames.append(json.loads(buf[:size]))
        buf = buf[size:]
    return frames


def request(method, id, **params):
    return {"id": id, "method": method, "params": params}


def notify(method, **params):
    return {"method": method, "params": params}


def at(uri, line, character):
    return {"textDocument": {"uri": uri}, "position": {"line": line, "character": character}}


with tempfile.TemporaryDirectory() as temp:
    project = Path(temp) / "project # spaces"
    entry = write(project / "src/app.cord", "def Old\n  p \"old\"\n")
    config = write(project / "cordlang.json", '{"entry":"src/app.cord"}')
    cli(project, "check", "missing-project", success=False)
    cli(project, "analyze", "missing-project", success=False)
    cli(project, "compile", "missing.cord", "--tokens", success=False)
    cli(project, "compile", "src/app.cord", "--backend", success=False)
    cli(project, "compile", "src/app.cord", "--typod", success=False)
    cli(project, "run", "--typo", success=False)
    cli(project, "fmt", "--chek", success=False)
    cli(project, "check", "src/app.cord", "another.cord", success=False)
    custom = write(project / "src/custom.cord", "def Custom\n  p \"custom-entry-marker\"\n")
    config.write_text('{"entry":"src/custom.cord"}', encoding="utf8")
    cli(project, "build", "react")
    assert "custom-entry-marker" in (project / "dist/App.jsx").read_text(encoding="utf8")
    config.write_text('{"entry":"src/app.cord"}', encoding="utf8")

    box = write(project / "src/components/Box.cord", "def Box\n  p \"boxed\"\n")
    other = write(Path(temp) / "other-project/src/Box.cord", "def Box\n  p \"OTHER\"\n")
    write(other.parents[1] / "cordlang.json", '{"entry":"src/Box.cord"}')
    unsaved = 'use ./components/Box\ndef Fresh\n  col className="bad"\n    Box\n    p "😀"  '
    entry_uri, box_uri, other_uri = entry.as_uri(), box.as_uri(), other.as_uri()
    td = {"uri": entry_uri}
    msgs = [request("initialize", "001", capabilities={}),
            notify("initialized"),
            notify("textDocument/didOpen", textDocument={**td, "text": unsaved}),
            notify("textDocument/didOpen", textDocument={"uri": box_uri, "text": box.read_text(encoding="utf8")}),
            notify("textDocument/didOpen", textDocument={"uri": other_uri, "text": other.read_text(encoding="utf8")}),
            request("textDocument/documentSymbol", "s", textDocument=td),
            request("textDocument/definition", "d", **at(entry_uri, 3, 5)),
            request("textDocument/references", "r", **at(box_uri, 0, 5), context={"includeDeclaration": True}),
            request("textDocument/codeAction", "q", textDocument=td, context={"diagnostics": []}),
            request("textDocument/formatting", "f", textDocument=td),
            request("unknown", 'a"\\b\n'),
            notify("textDocument/didSave", textDocument=td),
            request("textDocument/documentSymbol", "saved", textDocument=td),
            notify("textDocument/didClose", textDocument=td)]
    # Opening and closing >64 documents must not exhaust the lifetime table.
    for i in range(70):
        uri = (project / f"src/C{i}.cord").as_uri()
        msgs += [notify("textDocument/didOpen", textDocument={"uri": uri, "text": "def Temp\n  p \"ok\"\n"}),
                 notify("textDocument/didClose", textDocument={"uri": uri})]
    msgs += [notify("textDocument/didOpen", textDocument={**td, "text": "def Reopened\n  p \"ok\"\n"}),
             request("textDocument/documentSymbol", "last", textDocument=td),
             request("shutdown", "shutdown"), notify("exit")]
    frames = lsp(project, msgs, oversized=True)
    by_id = {f["id"]:f for f in frames if "id" in f}
    assert by_id["001"]["result"]["capabilities"]["textDocumentSync"]["openClose"]
    assert by_id[None]["error"]["code"] == -32700
    assert {d["name"] for d in by_id["s"]["result"]} == {"Fresh"}
    assert by_id["d"]["result"]["uri"] == box_uri
    assert by_id["r"]["result"] and all(loc["uri"] != other_uri for loc in by_id["r"]["result"])
    edit = by_id["q"]["result"][0]["edit"]["changes"][entry_uri][0]
    assert edit["newText"] == "class"
    assert edit["range"] == {"start":{"line":2,"character":6},
                            "end":{"line":2,"character":15}}, edit
    fmt = by_id["f"]["result"][0]
    assert fmt["range"]["end"] == {"line":4,"character":12}, fmt
    assert by_id['a"\\b\n']["error"]["code"] == -32601
    assert {d["name"] for d in by_id["saved"]["result"]} == {"Fresh"}
    assert {d["name"] for d in by_id["last"]["result"]} == {"Reopened"}
    assert any(f.get("method") == "textDocument/publishDiagnostics" and
               f["params"]["uri"] == entry_uri and not f["params"]["diagnostics"]
               for f in frames)
    # First entry diagnostics are only the real bad attr, not an unresolved Box.
    first_diag = next(f["params"]["diagnostics"] for f in frames
                      if f.get("method") == "textDocument/publishDiagnostics"
                      and f["params"]["uri"] == entry_uri)
    assert [d.get("code") for d in first_diag] == ["jsx-attr"], first_diag

print("PASS: CLI/LSP tooling regressions")

with tempfile.TemporaryDirectory() as temp:
    project = Path(temp)
    write(project / "cordlang.json", '{"entry":"src/app.cord"}')
    write(project / "src/app.cord", 'use ./Thing\ndef App\n  col\n    p "literal.cord"\n    Thing\n')
    write(project / "src/Thing.cord", 'def Thing\n  p "thing-marker"\n')
    # Public files must not replace generated runtime or shell.
    write(project / "public/index.html", "public collision")
    cli(project, "build", "esm")
    out = project / "dist/esm"
    code = (out / "src/app.js").read_text(encoding="utf8")
    assert "/src/Thing.js" in code and "literal.cord" in code, code
    assert "literal.js" not in code
    assert "public collision" not in (out / "index.html").read_text(encoding="utf8")
    (out / "index.html").unlink()
    (out / "index.html").mkdir()
    cli(project, "build", "esm", success=False)
    write(project / "src/app.cord", 'def App\n  col className="bad"\n')
    cli(project, "build", "esm", success=False)

with tempfile.TemporaryDirectory() as temp:
    project = Path(temp)
    write(project / "cordlang.json", '{"entry":"src/app.cord"}')
    write(project / "src/app.cord", 'h1 "body-only-entry"\n')
    cli(project, "build", "esm")
    code = (project / "dist/esm/src/app.js").read_text(encoding="utf8")
    assert 'body-only-entry' in code and 'mount(' in code, code
    assert "const __cord_root = null" not in code

print("PASS: static ESM export regressions")

with tempfile.TemporaryDirectory() as temp:
    project = Path(temp) / "site"
    config = write(project / "cordlang.json", '{"entry":"src/app.cord","title":"initial-title"}')
    entry = write(project / "src/app.cord", 'foreign\n')  # invalid at server startup
    write(project / "src/other.cord", 'h1 "new-entry-marker"\n')
    write(project / "public/foo..txt", "legitimate dot filename")
    private = write(Path(temp) / "private.cord", 'h1 "private-marker"\n')
    symlink = project / "src/linked.cord"
    try:
        symlink.symlink_to(private)
        has_symlink = True
    except OSError:
        has_symlink = False

    process = subprocess.Popen([CLI, "run", "--no-open"], cwd=project,
                               stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    lines = queue.Queue()
    def read_output():
        for line in iter(process.stdout.readline, b""):
            lines.put(line)
    reader = threading.Thread(target=read_output, daemon=True)
    reader.start()
    try:
        deadline = time.monotonic() + 12
        base = None
        log = []
        while time.monotonic() < deadline and process.poll() is None:
            try:
                line = lines.get(timeout=0.2)
                log.append(line)
                match = re.search(rb"http://127\.0\.0\.1:[0-9]+", line)
                if match:
                    base = match.group().decode("ascii")
                    break
            except queue.Empty:
                pass
        assert base, (process.poll(), b"".join(log))
        def get(path):
            with urllib.request.urlopen(base + path, timeout=4) as response:
                return response.read().decode("utf8")
        assert "initial-title" in get("/")
        assert "showCompileError" in get("/src/app.cord")
        assert "legitimate dot filename" in get("/foo..txt")
        if has_symlink:
            try:
                get("/src/linked.cord")
                raise AssertionError("preview served outside-project symlink")
            except urllib.error.HTTPError as exc:
                assert exc.code == 404
        entry.write_text('h1 "fixed-entry"\n', encoding="utf8")
        assert "fixed-entry" in get("/src/app.cord")
        write(project / "public/site.css", "body { color: red; }")
        config.write_text('{"entry":"src/other.cord","title":"updated-title-marker"}', encoding="utf8")
        deadline = time.monotonic() + 6
        while time.monotonic() < deadline:
            shell = get("/")
            if ("updated-title-marker" in shell and "/src/other.cord" in shell and
                    "/site.css" in shell):
                break
            time.sleep(0.2)
        else:
            raise AssertionError("preview kept stale entry/title/site asset metadata: " + shell)
        code = get("/src/other.cord")
        assert "new-entry-marker" in code and "mount(" in code, code
    finally:
        process.terminate()
        try:
            process.wait(timeout=5)
        except subprocess.TimeoutExpired:
            process.kill()
            process.wait(timeout=5)
        reader.join(timeout=1)
        process.stdout.close()

print("PASS: live preview refresh and startup recovery")

with tempfile.TemporaryDirectory() as temp:
    project = Path(temp)
    config = write(project / "cordlang.json", json.dumps({
        "nested":{"presets":["nested-only"]},
        "presets":["future]value", 'quoted"preset'],
        "name":"presets"}))
    cli(project, "preset", "add", "icons")
    actual = json.loads(config.read_text(encoding="utf8"))
    assert actual == {"nested":{"presets":["nested-only"]}, "name":"presets",
                      "presets":["future]value", 'quoted"preset', "icons"]}, actual
    malformed = '{"presets":17,"name":"keep"}'
    config.write_text(malformed, encoding="utf8")
    cli(project, "preset", "add", "motion", success=False)
    assert config.read_text(encoding="utf8") == malformed
    config.write_text('{"nested":{"presets":["nested-only"]}}', encoding="utf8")
    cli(project, "preset", "add", "motion")
    assert json.loads(config.read_text(encoding="utf8"))["presets"] == ["motion"]

    fresh = project / "fresh"
    cli(project, "init", "fresh")
    cli(fresh, "check")
    write(fresh / "src/app.cord", 'def App\n  p "copy-marker"\n')
    cli(fresh, "add", ".", success=False)
    assert not (fresh / "src/vendor").exists()
    pkg = project / "pkg"
    write(pkg / "Thing.cord", 'def Thing\n  p "package"\n')
    cli(fresh, "add", str(pkg))
    assert (fresh / "src/vendor/pkg/Thing.cord").is_file()

    collision = project / "collision"
    readme = write(collision / "README.md", "keep existing readme")
    cli(collision, "init", success=False)
    assert readme.read_text(encoding="utf8") == "keep existing readme"
    assert not (collision / "cordlang.json").exists()
    # Local template discovery; conflicts must be detected before copying files.
    write(project / "templates/local/README.md","template readme")
    write(project / "templates/local/cordlang.json",'{"entry":"src/app.cord"}')
    cli(collision,"init","--template","local",success=False)
    assert readme.read_text(encoding="utf8") == "keep existing readme"
    assert not (collision / "cordlang.json").exists()
    cli(project,"init","not-created","--template","missing-template",success=False)
    assert not (project / "not-created").exists()

with tempfile.TemporaryDirectory() as temp:
    project = Path(temp)
    write(project / "cordlang.json", '{"entry":"src/app.cord"}')
    entry = write(project / "src/app.cord", 'def App\n  p "watch-old"\n')
    proc = subprocess.Popen([CLI,"run","react","--watch"],cwd=project,
                            stdout=subprocess.PIPE,stderr=subprocess.STDOUT)
    lines=queue.Queue()
    def watch_output():
        for line in iter(proc.stdout.readline,b""):
            lines.put(line)
    reader=threading.Thread(target=watch_output,daemon=True)
    reader.start()
    try:
        deadline=time.monotonic()+12
        log=[]
        while time.monotonic()<deadline and proc.poll() is None:
            try:
                line=lines.get(timeout=0.2)
                log.append(line)
                if b"watching " in line: break
            except queue.Empty:
                pass
        else:
            raise AssertionError((proc.poll(),b"".join(log)))
        original=entry.stat()
        entry.write_text('def App\n  p "watch-new"\n',encoding="utf8")
        os.utime(entry, ns=(original.st_atime_ns,original.st_mtime_ns))
        deadline=time.monotonic()+8
        while time.monotonic()<deadline and proc.poll() is None:
            try:
                line=lines.get(timeout=0.2)
                log.append(line)
                if b"rebuilt dist/react" in line: break
            except queue.Empty:
                pass
        else:
            raise AssertionError(("same-mtime edit missed",b"".join(log)))
        assert any("watch-new" in p.read_text(encoding="utf8")
                   for p in (project / "dist/react/src").rglob("*.jsx"))
    finally:
        proc.terminate()
        try: proc.wait(timeout=5)
        except subprocess.TimeoutExpired:
            proc.kill()
            proc.wait(timeout=5)
        reader.join(timeout=1)
        proc.stdout.close()

print("PASS: project init/add/preset/watch regressions")

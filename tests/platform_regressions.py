"""Platform adapters and experimental backend regression checks.
Run after building cordlang. Node is optional (config syntax check only).
"""
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
from html.parser import HTMLParser

ROOT = Path(__file__).resolve().parents[1]
CLI = Path(os.getenv("CORDLANG_TEST_CLI", ROOT / ("cordlang.exe" if os.name == "nt" else "cordlang"))).resolve()
REG = ROOT / "tests/regression"


def cli(*args, cwd=ROOT):
    proc = subprocess.run([str(CLI), *map(str, args)], cwd=cwd, encoding="utf-8",
                          capture_output=True, timeout=30)
    assert proc.returncode == 0, (proc.args, proc.returncode, proc.stdout, proc.stderr)
    return proc.stdout


def adapter_checks(temp):
    cc = os.getenv("CC") or ("gcc" if os.name == "nt" else "cc")
    sources = [ROOT / "tests/platform_adapters.c"]
    adapter_root = ROOT / "src/adapters/outbound"
    for part in ("fs", "json", "text", "process", "fonts"):
        sources.extend(sorted((adapter_root / part).glob("*.c")))
    exe = temp / ("platform_adapters.exe" if os.name == "nt" else "platform_adapters")
    flags = ["-std=c17", "-Wall", "-Wextra", "-Werror", "-D_DEFAULT_SOURCE",
             "-D_POSIX_C_SOURCE=200809L", "-Isrc"]
    if os.getenv("CORDLANG_PLATFORM_SANITIZE") == "1" and os.name != "nt":
        flags += ["-fsanitize=address,undefined", "-fno-omit-frame-pointer", "-fno-pie", "-no-pie"]
    subprocess.run([cc, *flags, "-o", str(exe), *map(str, sources)], cwd=ROOT, check=True)
    subprocess.run([str(exe), str(temp)], check=True, timeout=20)


class HTMLAttrs(HTMLParser):
    def __init__(self, text):
        super().__init__(convert_charrefs=True)
        self.tags = []
        self.feed(text)

    def handle_starttag(self, tag, attrs):
        self.tags.append((tag, dict(attrs)))

    def handle_startendtag(self, tag, attrs):
        self.handle_starttag(tag, attrs)


def compile_checks():
    source = REG / "static-output-escaping/input.cord"
    legacy = cli("compile", source, "--backend", "html")
    parser = HTMLAttrs(legacy)
    assert [attrs["href"] for tag, attrs in parser.tags if tag == "a"] == ["/docs", "#"]
    assert any(attrs.get("onclick") == """clPreviewHandler('setLabel("new")', event)"""
               for _, attrs in parser.tags)
    assert 'var label = "old";' in legacy
    assert any(attrs.get("value") == "old" and attrs.get("data-bind-value") == "label"
               for tag, attrs in parser.tags if tag == "input")

    email = cli("compile", source, "--backend", "email")
    pdf = cli("compile", source, "--backend", "pdf")
    assert email == pdf
    assert [attrs["href"] for tag, attrs in HTMLAttrs(email).tags if tag == "a"] == ["/docs", "#", "#"]

    solid = cli("compile", REG / "solid-signal-read/input.cord", "--backend", "solid")
    assert "import App from './components/App';" in solid
    assert "export default function ()" in solid and "return <App />;" in solid
    assert "value={name()}" in solid and "onInput=" in solid
    assert "setName(\"name\")" in solid and "setName(\"name()\")" not in solid
    assert "{visible() ? (" in solid and "{row.name}" in solid
    assert "<Fragment" not in solid and "placeholder=\"Say &quot;hi&quot;\"" in solid
    print("PASS static output and Solid signal emission")


def scaffold_checks(temp):
    source = temp / "src/app.cord"
    source.parent.mkdir()
    source.write_text("def App\n  p \"Hello\"\n", encoding="utf-8")
    config = {"nested": {"entry": "src/missing.cord"}, "entry": "src/app.cord", "name": "test"}
    (temp / "cordlang.json").write_text(json.dumps(config), encoding="utf-8")
    asset = temp / "public/example.txt"
    asset.parent.mkdir()
    asset.write_text("example", encoding="utf-8")
    cli("check", cwd=temp)
    cli("run", "sveltekit", cwd=temp)
    cli("run", "next", cwd=temp)
    kit = temp / "dist/sveltekit"
    next_app = temp / "dist/next"
    assert "})" in (kit / "vite.config.js").read_text(encoding="utf-8")
    node = shutil.which("node")
    if node:
        subprocess.run([node, "--check", str(kit / "vite.config.js")], check=True, timeout=15)
    assert "ssr = false" in (kit / "src/routes/+page.js").read_text(encoding="utf-8")
    assert "$lib/theme.css" in (kit / "src/routes/+layout.svelte").read_text(encoding="utf-8")
    assert (kit / "static/example.txt").read_text(encoding="utf-8") == "example"
    assert "react-router-dom" in json.loads((next_app / "package.json").read_text(encoding="utf-8"))["dependencies"]
    assert "ssr: false" in (next_app / "app/page.jsx").read_text(encoding="utf-8")
    assert "theme.css" in (next_app / "app/layout.jsx").read_text(encoding="utf-8")
    assert (next_app / "public/example.txt").read_text(encoding="utf-8") == "example"
    print("PASS config lookup and meta-backend scaffolds")


with tempfile.TemporaryDirectory() as folder:
    temp = Path(folder)
    adapter_checks(temp)
    compile_checks()
    scaffold_checks(temp)

"""Independent checks for official emit, multi-source maps and ESM entry output."""
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
CLI = Path(os.getenv("CORDLANG_TEST_CLI", ROOT / ("cordlang.exe" if os.name == "nt" else "cordlang"))).resolve()
BASE64 = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/"


def run(*args, cwd=None):
    result = subprocess.run([CLI, *map(str, args)], cwd=cwd, text=True,
                            encoding="utf8", capture_output=True, timeout=40)
    assert result.returncode == 0, result.stderr + result.stdout
    return result.stdout


def vlq(segment):
    """A Source Map v3 decoder independent of the C builder."""
    digits = []
    value = shift = 0
    for ch in segment:
        v = BASE64.index(ch)
        value |= (v & 31) << shift
        if v & 32:
            shift += 5
        else:
            digits.append(-(value >> 1) if value & 1 else value >> 1)
            value = shift = 0
    assert shift == 0
    return digits


def verify_map(code, source_map):
    paths = source_map["sources"]
    mappings = source_map["mappings"].split(";")
    # ECMA-426 carries previous original source and line across generated lines.
    assert len(code.split("\n")) == len(mappings)
    source_idx = original_line = 0
    current_path = None
    expected_line = 0
    for line, mapping in zip(code.split("\n"), mappings):
        marker = re.fullmatch(r"\s*(?:/\* cordlang: source=(.*?) \*/|<!-- cordlang: source=(.*?) -->)\s*", line)
        if marker:
            current_path = marker.group(1) or marker.group(2)
            expected_line = 0
            assert not mapping
        elif current_path is not None and line:
            col, delta_source, delta_line, original_col = vlq(mapping)
            source_idx += delta_source
            original_line += delta_line
            assert col == original_col == 0
            assert 0 <= source_idx < len(paths)
            assert paths[source_idx] == current_path, (line, paths[source_idx], current_path)
            assert original_line == expected_line, (line, original_line, expected_line)
            expected_line += 1
        else:
            assert not mapping


with tempfile.TemporaryDirectory() as folder:
    project = Path(folder)
    # Three-plus source changes catch incorrect delta reset; the 65th marker
    # catches the previous 64-source ceiling. A source= string is not a marker.
    src = project / "map.cord"
    src.write_text("".join(f'def Card{i}\n  p "source=literal {i}"\n' for i in range(64)),
                   encoding="utf8")
    for target, ext in (("react", "jsx"), ("svelte", "svelte"), ("vue", "vue")):
        generated = project / f"output.{ext}"
        run("compile", src, "--backend", target, "--sourcemap", "-o", generated)
        code = generated.read_text(encoding="utf8")
        sourcemap = json.loads(Path(str(generated) + ".map").read_text(encoding="utf8"))
        assert len(sourcemap["sources"]) == 65, len(sourcemap["sources"])
        verify_map(code, sourcemap)

    src = project / "space-and hyphen.cord"
    src.write_text('def Demo\n  p "source=literal text"\n', encoding="utf8")
    generated = project / "space-and output.js"
    run("compile", src, "--backend", "esm", "--sourcemap", "-o", generated)
    code = generated.read_text(encoding="utf8")
    sourcemap = json.loads(Path(str(generated) + ".map").read_text(encoding="utf8"))
    assert sourcemap["file"] == generated.name
    assert sourcemap["sources"] == [src.name]
    verify_map(code, sourcemap)

    # A legal component can refer to more than 24 siblings; every referenced
    # component must actually be imported (not just present as an output unit).
    src = project / "many.cord"
    src.write_text("def Main\n  col\n" + "".join(f"    Item{i}\n" for i in range(30))
                   + "".join(f'def Item{i}\n  p "Item {i}"\n' for i in range(30)),
                   encoding="utf8")
    for target in ("react", "svelte", "vue"):
        output = run("compile", src, "--backend", target)
        for i in range(30):
            assert f"import Item{i} from" in output, (target, i)

    fixture = ROOT / "tests/regression/backend-markup-forms/input.cord"
    run("check", fixture)
    react = run("compile", fixture, "--backend", "react")
    svelte = run("compile", fixture, "--backend", "svelte")
    vue = run("compile", fixture, "--backend", "vue")
    esm = run("compile", fixture, "--backend", "esm")
    assert "import App from './components/App';\n\nexport default function ()" in react
    assert '<input checked={checked} onChange={(e) => setChecked(e.target.checked)}' in react
    assert 'checked={choice === "b"}' in react and "type=\"radio\"" in react
    assert "bind:checked={checked}" in svelte and "bind:group={choice}" in svelte
    assert 'v-model="choice"' in vue
    assert 'type: \'checkbox\', checked: checked' in esm
    assert "checked: choice === 'b'" in esm
    for output in (react, svelte, vue):
        assert 'placeholder="Say &quot;hi&quot; &amp; welcome"' in output
        assert '<hr />' in output and '<br />' in output
        assert 'href="https://example.com"' in output
    assert "{:else}" in svelte and '<template v-else>' in vue
    assert "#&#123;n&#125;" in svelte
    assert "Literal 1 &lt; 2 &amp;" in svelte and "Literal 1 &lt; 2 &amp;" in vue

    # A helper defined before App must not become the application's entry.
    slot = ROOT / "tests/fixtures/component_slot.cord"
    for target in ("react", "svelte", "vue"):
        output = run("compile", slot, "--backend", target)
        assert "import App from './components/App" in output, target
        assert "<App />" in output, target
    assert "export default App;" in run("compile", slot, "--backend", "esm")
    assert '<Card title="Hola">' in run("compile", slot, "--backend", "vue")

    # Imported App/Page helpers should not supersede a local entry component.
    imported_project = project / "imported"
    (imported_project / "components").mkdir(parents=True)
    local_src = imported_project / "main.cord"
    local_src.write_text('use components/App\ndef Main\n  App\n', encoding="utf8")
    (imported_project / "components/App.cord").write_text('def App\n  p "Imported"\n', encoding="utf8")
    for target in ("react", "svelte", "vue"):
        output = run("compile", local_src, "--backend", target)
        assert "import Main from './components/Main" in output, target
    assert "export default Main;" in run("compile", local_src, "--backend", "esm")

    # Ensure the static ESM build uses the first component without routes.
    (project / "src").mkdir()
    (project / "cordlang.json").write_text('{"name":"backend-test","entry":"src/app.cord"}')
    shutil.copyfile(fixture, project / "src/app.cord")
    run("build", "esm", cwd=project)
    entry = project / "dist/esm/src/app.js"
    runtime = project / "dist/esm/@cord/runtime.js"
    assert "component: App" in entry.read_text(encoding="utf8")
    node = shutil.which("node")
    if node:
        for file in (entry, runtime):
            module = file.with_suffix(".mjs")
            shutil.copyfile(file, module)
            subprocess.run([node, "--check", module], check=True, capture_output=True)

    # On native builds with a C compiler, verify same-length source writes that
    # preserve the exact timestamp still change the watch fingerprint.
    cc = shutil.which("cc") or shutil.which("gcc")
    if cc:
        harness = project / "watch.c"
        stamp = project / ("watch.exe" if os.name == "nt" else "watch")
        harness.write_text(
            '#include <stdio.h>\n'
            '#include "adapters/outbound/runtime/dev_server.h"\n'
            'int main(int argc, char **argv) {\n'
            '  printf("%llu\\n", dev_server_project_stamp(argv[1]));\n'
            '  return argc == 2 ? 0 : 1;\n'
            '}\n',
            encoding="utf8")
        subprocess.run([cc, "-std=c17", "-D_DEFAULT_SOURCE", "-I", ROOT / "src",
                        harness, ROOT / "src/adapters/outbound/runtime/dev_watch.c",
                        "-o", stamp], check=True, capture_output=True)
        leaf = project / "src/app.cord"
        st = leaf.stat()
        before = subprocess.check_output([stamp, project])
        content = leaf.read_bytes()
        assert b"Visible" in content
        leaf.write_bytes(content.replace(b"Visible", b"Changed", 1))
        os.utime(leaf, ns=(st.st_atime_ns, st.st_mtime_ns))
        assert leaf.stat().st_size == st.st_size
        assert leaf.stat().st_mtime_ns == st.st_mtime_ns
        assert subprocess.check_output([stamp, project]) != before


print("PASS official backend forms, source maps, dependencies and ESM entry")

"""Core audit regressions: parser progress, tree hierarchy, format safety and imports."""
import os
from pathlib import Path
import subprocess
import tempfile

CLI = Path(os.getenv("CORDLANG_TEST_CLI", Path(__file__).resolve().parents[1] /
                     ("cordlang.exe" if os.name == "nt" else "cordlang"))).resolve()


def run(*args, cwd, error=None):
    out = subprocess.run([str(CLI), *args], cwd=cwd, capture_output=True,
                         encoding="utf8", timeout=10)
    if error:
        # Require a clean diagnostic exit rather than a signal or timeout.
        assert out.returncode == 1 and error in out.stdout + out.stderr, out
    else:
        assert out.returncode == 0, out
    return out.stdout


with tempfile.TemporaryDirectory() as folder:
    root = Path(folder)
    entry = root / "app.cord"

    def check(source, error=None):
        entry.write_bytes(source.encode() if isinstance(source, str) else source)
        run("check", entry.name, cwd=root, error=error)

    # Every scenario must return; the old lexer wrote past a 64-slot array.
    def nested(levels):
        return "def Demo\n" + "".join("  " * i + "div\n" for i in range(1, levels)) + "  " * levels + 'p "ok"\n'

    check(nested(86))
    check(nested(256), "maximum indentation nesting exceeded")
    check(b'def Demo\n  # comment\x00\n  p "hi"\n', "NUL byte in source")
    for d in (Path(__file__).parent / "regression").glob("core-*"):
        error = d / "expect_check_contains.txt"
        if error.exists():
            check((d / "input.cord").read_bytes(), error.read_text().strip())

    check('def Demo\n  state n=1\n  main\n\n    # comment\n    if n>0\n\n      p "positive"\n    for item in getRows(n) key=item.id\n      p=item\n  p "outside"\n')
    ir = run("compile", entry.name, "--ir", cwd=root)
    # Hierarchy is observable in IR indentation, not just text presence.
    assert "    ELEMENT <main>" in ir
    assert "      IF n > 0" in ir
    assert '        ELEMENT <p>' in ir
    assert "      FOR item in getRows(n)" in ir and "        ATTR key = item.id" in ir, ir
    assert '    ELEMENT <p>' in ir, ir

    check("def Demo\n  main\n    // A comment at a new indentation is not a block.\n    p \"ok\"\n")
    check("state count=1\ncomputed twice=count*(count+1)\np=twice\n")
    for target in ("react", "svelte", "vue", "esm"):
        generated = run("compile", entry.name, "--backend", target, cwd=root)
        assert "CordAppPage" in generated and "twice" in generated and "count * (count + 1)" in generated, (target, generated)
        assert "Empty Cordlang app" not in generated, (target, generated)

    # Source slices preserve escaped handler strings and long expressions, and
    # unary normalization must not convert arithmetic into a ++/-- mutation.
    check('def Demo\n  state text=""\n  btn "Quote" @click=setText("a\\"b")\n')
    ir = run("compile", entry.name, "--ir", cwd=root)
    assert r'setText("a\"b")' in ir, ir
    check("def Demo\n  state n=1\n  computed neg=- -n\n  p=neg\n")
    ir = run("compile", entry.name, "--ir", cwd=root)
    assert "COMPUTED neg = - -n" in ir, ir

    check('def Demo\n  btn "Long" @click=save("' + ('x' * 4000) + 'tail")\n')
    ir = run("compile", entry.name, "--ir", cwd=root)
    assert ('x' * 4000) + 'tail")' in ir, len(ir)

    check('def Demo\n  state n=1,flag=false\n  computed twice=n*2\n'
          '  btn "Go" @click=setN(n+row.n)\n  btn "Flip" @click=setFlag(!flag)\n'
          '  btn "Zero" @click=setN(0)\n  btn "Host" @click=row.setN(1)\n')
    typed = subprocess.check_output([CLI, "compile", entry.name, "--ir"], cwd=root,
                                    env=dict(os.environ, CORDLANG_IR_SOURCES="1"), text=True)
    assert typed.count("[read=n:number]") == 2, typed
    assert typed.count("[write=n:number]") == 2, typed
    assert "[write=flag:boolean] [read=flag:boolean]" in typed, typed

    # Formatter was destructive for >8191 characters, mixed tab/space indent,
    # and raw tabs inside quoted text. Preserve parsed hierarchy and literals.
    original = 'def Demo\n    div\n\t  p "' + ("x" * 12000) + '\tend"  \n'
    check(original)
    run("fmt", entry.name, cwd=root)
    formatted = entry.read_text()
    assert formatted == original.replace("\t  p", "      p").replace('"  \n', '"\n'), len(formatted)
    run("check", entry.name, cwd=root)
    run("fmt", "--check", entry.name, cwd=root)
    assert entry.read_text() == formatted

    project = root / "project"
    project.mkdir()
    sibling = root / "sibling"
    sibling.mkdir()
    (project / "app.cord").write_text("use ./Child\ndef Demo\n  Child\n")
    (project / "Child.cord").write_text('def Child\n  p "child"\n')
    run("check", "../project/app.cord", cwd=sibling)
    run("check", str(project / "app.cord"), cwd=sibling)
    mapped = subprocess.check_output([CLI, "compile", "app.cord", "--ir"], cwd=project,
                                     env=dict(os.environ, CORDLANG_IR_SOURCES="1"), text=True)
    child, = [row for row in mapped.splitlines() if "COMPONENT Child " in row]
    assert "source[2]=" in child and "Child.cord end=2:12" in child, child
    assert "source[" not in run("compile", "app.cord", "--ir", cwd=project)
    for path in ("../project/app.cord", str(project / "app.cord")):
        assert "child" in run("compile", path, "--backend", "react", cwd=sibling)
    (project / "parts").mkdir()
    def assert_unique(imports, components):
        code = ''.join(f'use ./{path}\n' for path in imports)
        code += 'def Demo\n' + ''.join(f'  {name}\n' for name in components)
        (project / "app.cord").write_text(code)
        run("check", "app.cord", cwd=project)
        tree = run("compile", "app.cord", "--ir", cwd=project)
        for name in components:
            assert tree.count("COMPONENT " + name) == 1, tree

    assert_unique(["Child", "parts/../Child", "./Child"], ["Child"])
    lower = project / "child.cord"
    if lower.exists():
        assert_unique(["Child", "child"], ["Child"])
    else:
        lower.write_text('def Lower\n  p "lower"\n')
        assert_unique(["Child", "child"], ["Child", "Lower"])
    try:
        (project / "ChildAlias.cord").symlink_to(project / "Child.cord")
    except (OSError, NotImplementedError):
        print("SKIP file alias: symlinks unavailable")
    else:
        (project / "app.cord").write_text("use ./Child\nuse ./ChildAlias\ndef Demo\n  Child\n")
        run("check", "app.cord", cwd=project)
    (project / "Parent.cord").write_text('use ./Child\ndef Parent\n  Child\n')
    (project / "app.cord").write_text("use ./Parent as Alias\ndef Demo\n  Alias\n")
    run("check", "app.cord", cwd=project)
    ir = run("compile", "app.cord", "--ir", cwd=project)
    assert "COMPONENT Alias" in ir and "COMPONENT Child" in ir, ir

    (sibling / "outside.cord").write_text('def Outside\n  p "outside"\n')
    (project / "app.cord").write_text("use ./Jump\ndef Demo\n  Jump\n")
    try:
        (project / "Jump.cord").symlink_to(sibling / "outside.cord")
    except (OSError, NotImplementedError):
        print("SKIP external link: symlinks unavailable")
    else:
        run("check", "app.cord", cwd=project, error="cannot resolve module")
        # Directory formatting must not follow symlinks and mutate other projects.
        outside = sibling / "outside.cord"
        outside.write_text('  p "untouched"  ')
        original_outside = outside.read_bytes()
        try:
            (project / "Back").symlink_to(project, target_is_directory=True)
        except OSError:
            print("SKIP directory symlink: unavailable")
        run("fmt", ".", cwd=project)
        assert outside.read_bytes() == original_outside


print("PASS core audit: indentation, parser progress, control expressions, entry, formatter, relative imports")

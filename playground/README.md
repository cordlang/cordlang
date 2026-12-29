# Cordlang Playground

![Cordlang editor and generated React code](workspace.png)

Use Ctrl or Cmd + Enter to compile. On narrow screens switch between Files, Editor and Output. Closing a tab keeps its content in memory. Reloading the page clears the virtual project.

In-browser compiler (WASM) for a **multi-file** virtual project (`use` / `route`
resolve through `cordlang_compile_project`). Build artifacts with:

```powershell
powershell -ExecutionPolicy Bypass -File playground\build_wasm.ps1
```

```bash
bash playground/build_wasm.sh
# or: make wasm
```

Native smoke (no Docker / emcc):

```powershell
powershell -ExecutionPolicy Bypass -File playground\smoke_native.ps1
```

```bash
bash playground/smoke_native.sh
```

Then serve this folder over HTTP:

```bash
npx --yes serve playground
```

Docs: [`docs/PLAYGROUND.md`](../docs/PLAYGROUND.md).

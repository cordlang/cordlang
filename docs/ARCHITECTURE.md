# Cordlang — Internal architecture

Contributor-facing map of the C compiler: layers, pipeline, ownership, and how to extend it.

For the **IR contract** (kinds, backend port), see [`IR.md`](./IR.md).  
For **normative syntax**, see [`SPEC.md`](./SPEC.md) (when present).  
For **design notes**, see [`LANGUAGE.md`](./LANGUAGE.md).

---

## Hexagonal layers and module boundaries

Cordlang keeps the compiler core independent from operating-system and UI
entry points. Each directory below is a focused module; public contracts live
in module headers, and cross-file private contracts use `*_internal.h`.

```text
src/
  adapters/
    inbound/{cli,wasm}/          command-line and browser/WASM entry points
    outbound/                    compiler, lexer, parser, filesystem, process,
      backends/{target}/          one code-generation/scaffold adapter per target
      backends/{shared,presets,registry,source_maps}/
  application/
    {compiler,project,symbols,lsp,preview}/
    ports/                       interfaces required by use cases
  domain/
    {ast,diagnostics,expressions,interpreter,ir,meta}/
```

The dependency direction is inward: inbound adapters call application use
cases; application services depend on ports and domain types; outbound adapters
implement ports and translate to host services or target formats. Domain modules
stay independent of application and adapter code.

| Layer | Module paths | Responsibility |
|-------|--------------|----------------|
| Inbound adapters | `src/adapters/inbound/cli/`, `wasm/` | Parse CLI/WASM requests and call use cases |
| Application | `src/application/compiler/`, `project/`, `symbols/`, `lsp/`, `preview/` | Orchestrate one family of language or project use cases |
| Ports | `src/application/ports/` | Backend, compiler and filesystem contracts |
| Domain | `src/domain/{ast,diagnostics,expressions,interpreter,ir,meta}/` | Language data and pure transformations |
| Outbound adapters | `src/adapters/outbound/` | Implement compiler, parsing, filesystem, process and code-generation capabilities |

**Domain rule:** no filesystem, network, process, CLI, or WASM I/O inside
`src/domain/`.

### Application modules

| Module | Owns |
|--------|------|
| `application/compiler/` | Compile, check, analyze and format use cases |
| `application/project/` | Initialize/add projects, choose presets, run and watch projects |
| `application/symbols/` | Project-wide symbol discovery and locations |
| `application/lsp/` | JSON-RPC lifecycle and language-server features |
| `application/preview/` | Preview lifecycle, request routing, module output and smoke path |
| `application/ports/` | Interfaces shared between application and adapters |

### Domain modules

| Module | Owns |
|--------|------|
| `domain/ast/` | AST node model and ownership |
| `domain/diagnostics/` | Diagnostic representation and formatting |
| `domain/expressions/` | Expression parsing and normalization |
| `domain/interpreter/` | AST interpolation and expression rendering helpers |
| `domain/ir/` | Canonical IR, lowering, traversal, passes and dump format |
| `domain/meta/` | Language version metadata |

### Outbound adapter modules

`lexer/`, `parser/`, and `compiler/` implement source ingestion and project
resolution. `fs/`, `json/`, `process/`, `runtime/`, `fonts/`, `term/`, and `text/`
contain host-facing support. Under `backends/`, each target has its own directory
(`react/`, `svelte/`, `vue/`, `solid/`, `esm/`, `static_html/`, `email/`, `pdf/`,
`next/`, or `sveltekit/`). Cross-target code is in `shared/`; registration,
preset metadata, and source-map emission are isolated in `registry/`, `presets/`,
and `source_maps/`.

## Micro-modules

Every hand-written C translation unit under `src/` must stay at or below **300
physical lines**. Split larger files along cohesive responsibilities or use
cases; do not shrink them by compressing formatting or moving implementation
into oversized include files. Keep shared contracts narrow, put cross-module
private declarations in an internal header, and preserve the layer direction
shown above. A module should have one reason to change, while related parsing,
IR, rendering, and I/O work should remain grouped by the responsibility it
serves.

---

## Compile pipeline

```
.cord source
    │
    ▼
Lexer          src/adapters/outbound/lexer/lexer.{c,h}
    │  tokens
    ▼
Parser         src/adapters/outbound/parser/parser*.c + parser.h
    │  Node* tree
    ▼
Compiler       src/adapters/outbound/compiler/compiler.c + compiler_paths.c / compiler_modules.c / compiler_project.c
               compiler_parse_source / _file / _project
    │  Ast / CompileResult
    ▼
ir_from_ast    src/domain/ir/ir.{c,h} + ir_convert*.c / ir_node.c / ir_walk.c / ir_dump.c   (+ expr_normalize)
    │  IrProgram*
    ▼
(IR passes)    Phase H3 — opt-in transforms on IrProgram
    │
    ├── ir_dump()                 →  compile --ir
    ├── generate_from_ir()        →  React / Svelte / Vue / HTML / ESM body
    └── scaffold_from_ir()        →  dist/react | dist/svelte | dist/vue | preview
```

Orchestration lives in `src/application/compiler/compile_service.c` and `src/application/project/run_service.c`:

1. `compiler_parse_project(entry)` → AST (resolves `use` / route modules).
2. `ir_from_ast(root, entry)` → `IrProgram`.
3. Optional IR passes (H3).
4. `backend->generate_from_ir(ir)` or `scaffold_from_ir`.
5. `ir_free(ir)` then `compiler_result_free(&result)`.

`check` / `analyze` / `fmt` are **sibling** services: they parse (and sometimes walk AST) but are not mandatory steps between AST and IR on the happy `compile` path.

---

## File map by stage

| Stage or feature | Module entry points |
|------------------|---------------------|
| CLI entry | `src/main.c` → `adapters/inbound/cli/cli.c`; command handlers in `cli/cli_*.c` |
| WASM bridge | `adapters/inbound/wasm/wasm_api.c`, `wasm_project.c`, `wasm_result.c` |
| Lexer and parser | `adapters/outbound/lexer/lexer*.c`; `adapters/outbound/parser/parser*.c` |
| Project compiler | `adapters/outbound/compiler/compiler.c` plus `compiler_paths.c`, `compiler_modules.c`, `compiler_project.c` |
| AST and expressions | `domain/ast/`; `domain/expressions/` |
| IR | `domain/ir/`: lowering, declarations, traversal, dump and opt-in passes |
| Compiler use cases | `application/compiler/`: compile, check, analyze, format |
| Project use cases | `application/project/`: add, init, preset, run and watch |
| Symbols | `application/symbols/`: project scan, locations and text matching |
| LSP | `application/lsp/`: protocol lifecycle and feature modules |
| Preview | `application/preview/`: lifecycle, context, routing, responses and ESM build |
| Ports | `application/ports/`: backend, compiler and filesystem interfaces |
| Host adapters | `adapters/outbound/{fs,json,process,runtime,fonts,term,text}/` |
| Backend registry and presets | `backends/registry/` and `backends/presets/` |
| Cross-target backend helpers | `backends/shared/`: class mapping, theme CSS, fetch policy and IR walks |
| Target code generation | `backends/{react,svelte,vue,solid,esm,static_html,email,pdf,next,sveltekit}/` |
| Source maps | `backends/source_maps/` |

## Memory ownership

| Object | Created by | Freed by |
|--------|------------|----------|
| Tokens / parse scratch | lexer/parser | parser / compiler helpers |
| `Ast` / `Node*` tree | `compiler_parse_*` | `compiler_result_free` |
| `IrProgram` / `IrNode` | `ir_from_ast` | `ir_free` |
| Codegen string | `generate_from_ir` | caller (`free`) |
| `IrNode.origin` | weak pointer into AST | **do not free** via IR; AST must outlive emit |

Typical pattern in `compile_service_file_ex`:

```c
CompileResult result = compiler_parse_project(cord_path);
IrProgram *ir = ir_from_ast(result.ast->root, cord_path);
char *out = backend->generate_from_ir(ir);
ir_free(ir);
compiler_result_free(&result);
```

Backends must not retain IR or AST after returning from generate/scaffold.

---

## Errors and diagnostics

- Parse failures: `CompileResult.ok == 0` + `result.error` string; services print to stderr.
- Semantic issues: `check_service` / `domain/diag` → `file:line:col: error|warning: …`.
- Hard limits (routes, units, etc.): prefer **diagnostic + non-zero exit**, not silent truncation.
- Unknown backends: stderr + `NULL` return from compile service.

---

## How to add a backend (React-style checklist)

Add a new target under `src/adapters/outbound/backends/<name>/`. Keep the
public API, IR generation, scaffolding, and private contracts in focused
modules. Every hand-written C file stays at or below 300 physical lines:

1. **`<name>_backend.h`** — declare `generate_from_ir`, `scaffold_from_ir`,
   AST wrappers, `emit_modules_from_ir`, and `<name>_backend_port()`.
2. **`<name>_backend.c` / `<name>_ir*.c`** — keep entrypoints small and put
   pure `IrNode` walks in focused emit modules; AST entrypoints only lower via
   `ir_from_ast` then call IR APIs. Do **not** walk AST in `generate_from_ir`.
   No LLM or network in emit.
3. **`<name>_scaffold*.c`** — separate scaffold entrypoints and project wiring
   from generated-file templates; use `<name>_internal.h` only for private
   contracts shared across modules.
4. Set `BackendPort` fields including `needs_node_check` (1 if `run --check`
   / `--watch` use npm+vite).
5. Register in `registry.c` (`backend_register_all`); keep `MAX_BACKENDS` headroom.
6. Wire all source modules in `Makefile`, `CMakeLists.txt`, `build.bat`, and
   other applicable build manifests.
7. Add goldens: `tests/fixtures` + `tests/golden/*.<name>.txt`; extend
   `BACKENDS` in `tests/run_tests.sh` / `.ps1`.
8. Document Cord ↔ target map in `docs/<NAME>.md`; update ROADMAP parity.

See [`IR.md`](./IR.md) § “Contrato para un backend nuevo”.

---

## How to add an IR transform (Phase H3)

Passes are **in-tree**, opt-in (`--pass` / `cordlang.json` `"passes"`). They run after `ir_from_ast` and before codegen.

1. Implement `IrProgram *my_pass(IrProgram *ir)` in `src/domain/ir/ir_pass.c` (may mutate; free dropped nodes with `ir_free_node`).
2. Register the pass in the `k_passes[]` table (`name`, fn, description).
3. Add a regression under `tests/regression/<slug>/` with `passes.txt` listing the pass name(s).
4. Default compile path must stay identical when no passes are requested.

```bash
cordlang compile file.cord --backend react --pass strip-debug
cordlang compile --list-passes
# cordlang.json: { "passes": "strip-debug" }
```

Dynamic plugins (`dlopen` / WASM) are **out of scope** for H3.

---

## Related docs

| Doc | Audience |
|-----|----------|
| [`PREVIEW.md`](./PREVIEW.md) | ESM native preview (`cordlang run`) |
| [`IR.md`](./IR.md) | IR kinds + backend port |
| [`SPEC.md`](./SPEC.md) | Normative language |
| [`LANGUAGE.md`](./LANGUAGE.md) | Design / history |
| [`CONTRIBUTING.md`](../CONTRIBUTING.md) | Workflow + regression policy |
| [`AGENTS.md`](../AGENTS.md) | Agent layout map |

## Compact text

The element parser lowers `tag=path` directly into NODE_INTERPOLATION. Backends consume the existing IR. [Behavioral coverage](../tests/regression/catalog-branches/README.md) exercises nested branches and fetched rows.

## Storefront integration

The lexer marks the position after an assignment for single-line computed expressions. Fetch policy options lower to IR attributes. The four official emitters share fetch_policy.h. Native ESM passes an optional loader into its resource runtime. [Example and test instructions](../bench/storefront/README.md).

See [grouped UI directives](SPEC.md#grouped-ui-directives) for shared form, feedback, button and prop syntax.

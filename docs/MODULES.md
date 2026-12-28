# Source module map

Cordlang is organized as a hexagonal compiler with small, responsibility-based
modules. This page is the directory-level map for contributors. The detailed
pipeline and ownership rules are in [ARCHITECTURE.md](./ARCHITECTURE.md).

## Dependency direction

```text
inbound adapters → application use cases → ports ← outbound adapters
                              ↓
                            domain
```

- Inbound adapters translate user or browser requests into application calls.
- Application modules coordinate work and depend on narrow port interfaces.
- Outbound adapters implement ports and own operating-system, parsing, and
  target-emission details.
- Domain modules own language data and pure operations. They do not depend on
  application services or adapters.
- Public headers define contracts. `*_internal.h` is private to one module or
  to a small set of files implementing one cohesive module.

## Directory ownership

| Path | Module responsibility | Main collaborators |
|------|----------------------|--------------------|
| `src/domain/ast/` | AST data model and ownership | parser, compiler use cases |
| `src/domain/diagnostics/` | Diagnostic values and formatting | check, analyze, LSP |
| `src/domain/expressions/` | Expression lexer/parser and normalization | parser, IR lowering |
| `src/domain/interpreter/` | Interpolation and expression rendering helpers | target backends |
| `src/domain/ir/` | Canonical IR, lowering, traversal, passes and dump | compiler use cases, backends |
| `src/domain/meta/` | Language version metadata | CLI and build tooling |
| `src/application/compiler/` | Compile, check, analyze and format use cases | inbound adapters; compiler/backend ports |
| `src/application/project/` | Add/init/preset/run/watch project workflows | inbound adapters; filesystem/backend/compiler ports |
| `src/application/symbols/` | Symbol search, project scan and source locations | LSP and filesystem/compiler ports |
| `src/application/lsp/` | JSON-RPC loop and language features | symbols and compiler use cases |
| `src/application/preview/` | Preview server lifecycle and generated responses | compiler, backend and filesystem ports |
| `src/application/ports/` | Inward-facing backend, compiler and filesystem contracts | application and outbound adapters |
| `src/adapters/inbound/cli/` | CLI dispatch, options and command handlers | application use cases |
| `src/adapters/inbound/wasm/` | WASM API, virtual project and response encoding | application use cases |
| `src/adapters/outbound/lexer/` | Source tokenization | parser |
| `src/adapters/outbound/parser/` | Cord syntax and AST construction | lexer and domain AST |
| `src/adapters/outbound/compiler/` | Source/project loading and compiler port implementation | parser, filesystem port |
| `src/adapters/outbound/fs/` | Host and in-memory filesystem implementation | project/application use cases |
| `src/adapters/outbound/{json,process,runtime,fonts,term,text}/` | Small host-facing support modules | application and backend adapters |
| `src/adapters/outbound/backends/<target>/` | One target's IR emission and optional project scaffolding | backend port and domain IR |
| `src/adapters/outbound/backends/shared/` | Helpers intentionally shared by multiple targets | target backends |
| `src/adapters/outbound/backends/registry/` | Backend registration | backend port |
| `src/adapters/outbound/backends/presets/` | Target preset metadata and generated bridge/package data | project and scaffold workflows |
| `src/adapters/outbound/backends/source_maps/` | Source marker parsing and map output | target backends and filesystem port |

## Module rules

1. Keep a module's implementation, private header and focused source files
   together. Split a module when a file gains an independent reason to change.
2. Keep application orchestration free of direct host I/O. Use a port and its
   outbound adapter.
3. Keep adapters at the edge. Do not make domain code include application,
   adapter or platform headers.
4. Keep cross-target behavior under `backends/shared/` only when multiple
   targets actually depend on the same contract. A target-specific helper stays
   in that target's folder.
5. Keep CMake, Make, Windows and WASM source lists synchronized when adding,
   moving or removing a C translation unit.
6. Keep hand-written `src/**/*.c` files at or below 300 physical lines, per
   [ARCHITECTURE.md](./ARCHITECTURE.md).

## Build ownership

The source sets are explicit in `Makefile`, `CMakeLists.txt`, `build.bat`, and
`playground/build_wasm.sh` / `playground/build_wasm.ps1`. A source move must
update each relevant manifest and any referenced include path in the same
change. The manifests are kept explicit so native, Windows and WASM builds have
reviewable, reproducible module boundaries.

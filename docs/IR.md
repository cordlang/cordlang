# Cordlang Intermediate Representation (IR)

El **IR canónico** es el **contrato de backends**: todo destino nuevo debe consumir `IrProgram` / `IrNode`, no el AST crudo.

Capas del compilador (hexagonal, ownership, cómo extender): [`ARCHITECTURE.md`](./ARCHITECTURE.md).

```
.cord source
    │
    ▼
  Lexer → Parser → AST (domain/ast/ast.h)
    │
    ▼
  ir_from_ast()  →  IrProgram  (domain/ir/ir.h)
    │
    ├── (optional IR passes — Phase H3, opt-in `--pass` / cordlang.json `passes`)
    ├── ir_dump()                 →  cordlang compile --ir
    ├── generate_from_ir()        →  ESM / React / Svelte / Vue / Solid /
    │                                HTML / email / pdf / next / sveltekit
    └── scaffold_from_ir()        →  dist/<backend>
```

### IR passes (H3)

In-tree transforms in `domain/ir/ir_pass.{c,h}`. Example: `strip-debug` removes `debug` / `data-debug*` attrs.

```bash
cordlang compile app.cord --backend react --pass strip-debug
cordlang compile --list-passes
```

Default path applies **no** passes. Dynamic `dlopen`/WASM plugins are post-H3.

**Regla (Horizonte A/B):** Todo backend, incluido Vue / Solid / email / PDF / Next / SvelteKit, se añade **solo** sobre este contrato IR. No special-case el AST en un backend nuevo. Meta-backends (`next`, `sveltekit`) reutilizan emit React/Svelte y envuelven scaffolds aparte (no ensuciar SPA).

## Pipeline en el CLI

`compile_service` y `run_service` hacen siempre:

1. `compiler_parse_project` → AST multi-archivo  
2. `ir_from_ast` → `IrProgram`  
3. `backend->generate_from_ir` / `scaffold_from_ir`

Las APIs legacy `generate(Node*)` / `scaffold_from_ast` siguen existiendo y
**rebajan a IR** antes de emitir, para tests y compat.

## API

```c
#include "domain/ir/ir.h"

IrProgram *ir_from_ast(Node *ast_root, const char *entry_file);
void ir_free(IrProgram *p);
char *ir_dump(const IrProgram *p);   /* caller frees */
const char *ir_kind_name(IrKind k);

/* Walk helpers */
IrNode *ir_find_child(const IrNode *n, IrKind kind);
IrNode *ir_find_hook(const IrNode *n, const char *hook_kind);
const char *ir_attr(const IrNode *n, const char *attr_name);
size_t ir_count_kind(const IrNode *n, IrKind kind);
Node *ir_origin(const IrNode *n);
Node *ir_project_origin(const IrProgram *p);
```

### Backend port (IR-first)

```c
typedef struct BackendPort {
  const char *name;
  const char *extension;
  char *(*generate_from_ir)(IrProgram *ir);           /* preferred */
  int (*scaffold_from_ir)(const char *dir, IrProgram *ir);
  char *(*generate)(Node *root);                      /* legacy → IR */
  int (*scaffold)(const char *dir, const char *blob);
  int (*scaffold_from_ast)(const char *dir, Node *root);
} BackendPort;
```

### Origin pointers

Cada `IrNode` guarda `origin` → puntero **débil** al AST (debug / theme residual).

| Fase | Qué hace |
|------|----------|
| **IR-1** ✅ | Puerto y services solo hablan IR |
| **IR-2** ✅ | React (`react_ir.c`), Svelte y Vue: body/modules caminan **solo `IrNode`** |
| Residual | (cerrado G1/G2) theme + HTML preview en path IR-puro |

### Node kinds

| Kind | Campos típicos |
|------|----------------|
| `IR_PROJECT` | root; `file` |
| `IR_COMPONENT` / `IR_LAYOUT` | `name` |
| `IR_ROUTE` | `name`=path, `value`=target |
| `IR_PROP` / `IR_STATE` / `IR_COMPUTED` | name + value; `IR_PROP` puede llevar kid `IR_ATTR type=string\|number\|boolean\|any` |
| `IR_EFFECT` | name=effect\|layoutEffect\|insertionEffect |
| `IR_ELEMENT` / `IR_TEXT` / `IR_INTERP` | markup |
| `IR_IF` / `IR_FOR` | cond / item+list |
| `IR_EVENT` / `IR_ATTR` / `IR_SLOT` | UI surface |
| `IR_FETCH` | data loading |
| `IR_HOOK` | kind en `name` (`ref`, `ctx`, `action`, `portal`, …) |
| `IR_MODULE_USE` | multi-file |
| `IR_AWAIT` / `IR_SNIPPET` / `IR_STORE` / `IR_RENDER` | Svelte E surface |

## Expr mini-parser (C2)

Al bajar eventos / computed / if / for, `ir_from_ast` llama `expr_normalize`.

## CLI

```bash
cordlang compile file.cord --ir          # dump IR
cordlang compile file.cord --backend react   # IR → React
cordlang compile file.cord --backend svelte  # IR → Svelte
cordlang compile file.cord --backend email   # IR → static HTML
cordlang compile file.cord --backend next    # IR → React wrap (Next meta)
cordlang run react                       # parse → IR → scaffold_from_ir
```

## Contrato para un backend nuevo

1. Implementar `generate_from_ir` + `scaffold_from_ir` en `BackendPort`.
2. Caminar solo `IrNode` (como `react_ir.c` / Svelte walkers).
3. Añadir goldens en `tests/goldens/`.
4. Documentar mapa en `docs/<BACKEND>.md` y actualizar checklist de paridad en `SVELTE.md` / `REACT.md`.
5. No requerir LLM ni red en emit.

Attrs oficiales de superficie: [`schema/attrs.json`](./schema/attrs.json).

## Definition of Done

### IR-1 ✅
- [x] Services: AST → IR → backend  
- [x] React / Svelte / Vue / ESM / HTML: `generate_from_ir` + `scaffold_from_ir`
- [x] Origin weak pointers en cada `IrNode`  

### IR-2 ✅
- [x] React: `react_ir.c` — `project_partition_from_ir`, `gen_ir_node`, `gen_component_fn_ir`, App/contexts  
- [x] Svelte y Vue: partition + script/markup walkers sobre `IrNode` (sin origin en body)
- [x] Goldens verdes en CI  
- [x] Theme CSS / HTML preview en path IR (G1–G2)

### A3 (paridad)
- [ ] Checklist React/Svelte en `SVELTE.md` §15 mantenida al día  
- [ ] Prop types en IR (`IR_ATTR type=…`) ignorados por emit JS (OK)

## Conditional siblings and short text

Use `ir_else_for(parent, index)` for an adjacent else. Walk nested if and for bodies through the child emitter to preserve sibling relationships. The short text spelling `h2=item.name` creates the same IR_INTERP as quoted interpolation.

## Storefront integration

Use --pass compact-flags to coalesce repeated true-valued bold, muted, center, between and sticky flags on lowercase elements. This opt-in pass keeps component props, custom attributes and events. It reduces emitted repetition without changing the authored source. [Example and test instructions](../bench/storefront/README.md).

### Source identity and lifetime

Set `CORDLANG_IR_SOURCES=1` with `compile file.cord --ir` to show the
one-based file ID, path and structural end position for each component.
IDs are local to one program. The entry path is registered first. A component
inherits its defining module and descendants inherit that ID. The start is the
parser location. The end is the exclusive byte column at the end of the last
mapped line in the subtree, excluding CR/LF. These are structural ranges,
not token-exact replacement boundaries. Synthetic nodes may have point ranges.
Program-owned interned strings must be treated as immutable. The AST origin
is borrowed. Call ir_free before freeing the AST. Memory profiles include
the string index and file table as well as owned strings and child capacity.

### Expression operands

The expression IR stores ordered typed operands, source offsets and lengths for
initializers, computed expressions, events, conditions, loops, effects and
interpolations. The source view also shows local state reads and setter calls.
Types describe the initial literal (number, boolean or string), not a guarantee
that every later assignment has that type. Unknown initializers remain unknown.
Member names and loop bindings do not count as component state. Unsupported
host syntax is opaque. Operand order is lexical, not a runtime schedule.

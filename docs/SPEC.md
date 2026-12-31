# Cordlang Language Specification (v1.0)

**Status:** **1.0 syntax freeze** for the documented web subset. Official targets are React / Svelte / Vue and native ESM preview; HTML remains the legacy preview target.
**Implementation truth:** `src/adapters/outbound/parser/parser*.c` + `src/domain/{ast,ir,expressions}/`.
**Design / history:** [`LANGUAGE.md`](./LANGUAGE.md) (non-normative).  
**Attrs catalog:** [`schema/attrs.json`](./schema/attrs.json).

When this document and the parser disagree, **file an issue** and treat the parser as temporary source of truth until the mismatch is resolved here.

Version: **1.0** (Horizonte A gate). Breaking changes require a major bump and ROADMAP note.

---

## 1. Source form

- Encoding: UTF-8.
- Line endings: LF preferred; CRLF accepted (normalized in tools).
- Comments: `#` to end of line (outside strings).
- Nesting: **indentation** (spaces). A child block is a newline + deeper indent than its parent. Dedent closes the block.
- Tabs: discouraged; `cordlang fmt` converts to spaces.

A **program** is a sequence of top-level statements: component defs, routes, layouts, theme blocks, imports, and UI/control statements (file-as-component when no `def` wraps the body).

---

## 2. Lexical grammar (informative)

```
ident       = letter { letter | digit | "_" | "-" }
number      = digit { digit } [ "." digit { digit } ]
string      = '"' { char | escape } '"'
escape      = '\' any
interp      = '#{' expr '}'          ; interpolation inside strings / text
lit_hash    = '\#{'                  ; literal characters # { … } (not interp)
event       = '@' ident [ '.' ident ] '=' expr
attr_kv     = ident '=' value
attr_flag   = ident
```

`value` may be a string, number, ident, dotted path, parenthesized expr, or color/token form (`$primary`, `blue-500`).

---

## 3. Core syntax (BNF)

Aligned with the parser’s keyword dispatch (not a full PEG of every tag).

```
program        = { top_stmt }

top_stmt       = def_stmt
               | use_stmt
               | route_stmt
               | layout_stmt
               | theme_stmt
               | stmt

def_stmt       = "def" ident [ "forwardRef" ] NL INDENT { def_body } DEDENT
def_body       = props_decl | state_decl | computed_decl
               | hook_decl | stmt

props_decl     = "props" prop_item { "," prop_item }
prop_item      = ident [ ":" type_name ] [ "=" value ]
type_name      = "string" | "number" | "boolean" | "any"

state_decl     = "state" ident "=" value { "," ident "=" value }
computed_decl  = "computed" ident "=" expr

hook_decl      = effect_like | "ref" ident
               | "ctx" ident "=" ident
               | "context" ident "=" value
               | "provide" ident "value" "=" value
               | "params" ident { "," ident }
               | "action" ident "=" expr { attr_kv }
               | "fetch" ident "=" string
               | "load" ident "=" string
               | "lazy" ident "=" path
               | "store" ident "=" value
               | "writable" ident "=" value
               | "await" expr [ "then" "=" ident ]
               | "snippet" ident [ "(" idents ")" ] NL INDENT { stmt } DEDENT
               | "render" ident [ "(" args ")" ]

effect_like    = ( "effect" | "layoutEffect" | "insertionEffect"
                 | "effectEvent" | "externalStore" | "syncStore"
                 | "imperativeHandle" ) …

use_stmt       = ( "use" | "import" ) path

route_stmt     = "route" path_pattern "=>" target { route_opt }
route_opt      = "props" idents | "layout" "=" ident | "lazy"

layout_stmt    = "layout" [ ident ] NL INDENT { stmt } DEDENT

theme_stmt     = "theme" ident NL INDENT { ident ":" value } DEDENT

stmt           = control_stmt | element_stmt | "slot" | "portal" …

control_stmt   = "if" expr NL INDENT { stmt } DEDENT [ "else" … ]
               | "for" ident "in" expr [ "key" "=" expr ] NL INDENT { stmt } DEDENT

element_stmt   = tag [ implicit_child ] { attr } [ NL INDENT { stmt } DEDENT ]
tag            = ident
implicit_child = string | ident | "=" text_path
text_path      = name { "." name }
name           = /[A-Za-z_][A-Za-z0-9_]*/
attr           = event | attr_kv | attr_flag
```

`path_pattern` supports `/`, static segments, and `:param` (e.g. `/shop/:id`).

---

## 4. Semantics (summary)

### 4.1 Components

- `def Name` introduces a named component; body decls then markup.
- A file without `def` may act as a single body-only component (entry / page).
- `props` are inputs; optional `: type` is validated by `cordlang check` (`string` \| `number` \| `boolean` \| `any`).
- `state x=…` creates reactive local state; codegen exposes `setX`-style updaters.
- `computed y = expr` is derived state (React render-time expression / Svelte `$derived` / Vue `computed`).

### 4.2 Control flow

- `if` / `else`: exclusive branches; condition is an expr lowered via `expr_normalize`.
- `for x in xs key=…`: list iteration; `key=` recommended for stable identity.
- Interpolation `#{expr}` in strings/text binds to live values; `\#{` is literal.

### 4.3 Modules and routing

- `use` / `import` resolve relative module paths under the project root (jail).
- `route / => Target` wires SPA navigation; `layout=` and `lazy` are route options.
- `layout` + `slot` compose chrome around routed pages.
- `params id` reads path params in page components.

**Compact text extension (additive, outside the frozen 1.0 subset).** As the first child, `h2=item.name bold` means `h2 "#{item.name}" bold`. The parser builds the same interpolation node. Only a name or dotted path is accepted here. For mixed text and expressions use quoted interpolation. Attributes still follow the text. An `else` belongs to the immediately preceding sibling `if` at the same indentation level.

### 4.4 Events and binding

- `@click=handler` (and other `@event`) map per backend (React `onClick`, Svelte `onclick`, …).
- `bind=name` is two-way binding for form controls.

### 4.5 Lowering to IR

After parse, `ir_from_ast` builds `IrProgram` / `IrNode` (`domain/ir/ir.h`).
Expr strings are normalized with `domain/expr`.  
Backends must emit from IR (`generate_from_ir`), not re-parse Cord.  
Details: [`IR.md`](./IR.md), [`ARCHITECTURE.md`](./ARCHITECTURE.md).

---

### Additive web extensions

- Single-line `computed` keeps parentheses, double-quoted strings and callback punctuation. Use pure expressions and declare dependencies before use. The parser checks parentheses but leaves full JavaScript validation to the target build. Use simple, distinct identifiers. Vue 3.5 handles reactive destructured props. For derived expressions declare state explicitly before binding inputs.
- For public JSON only, `fetch products="/beans.json" cache=120 retries=2` enables a tab-local cache in seconds (0–86400) and bounded retries (0–3). Values are unsigned decimal integers. Both default to zero. A TTL is checked on the next load. No polling. Network failures and HTTP 5xx retry after 150, 300 and 600 ms as applicable. A response marked private or no-store is never added. Avoid cached URLs for account-specific data. Session storage is keyed by absolute URL.
- A component invocation such as `Coffee variant=full` passes a literal variant prop. A DOM button still maps variants to CSS. Use `class=coffee` for reusable styles in `public/site.css`. Breakpoint attributes include `md:cols=2 lg:cols=3`. Use CSS media queries for reduced motion and focus-visible rules for keyboard navigation.
- These extensions target native ESM, React, Vue and Svelte. See the [tested storefront](../bench/storefront/README.md).

## 5. Out of scope (this version)

The following are **not** part of the Cordlang **1.0** language surface (may arrive as backends / experimental):

- Solid / Flutter / SwiftUI / Compose backends (experimental). Vue is an **Official** SPA backend ([BACKENDS.md](./BACKENDS.md)) but adds **no** Vue-only language keywords.
- SvelteKit file routing / SSR, Next.js RSC as language features.
- Arbitrary JavaScript / TypeScript embedded in `.cord`.
- JSX/`className`/`onClick` keywords inside `.cord` (rejected by `check`).
- LLM calls on the `compile` path.
- Dynamic native plugins (`dlopen` / WASM) — IR passes are compiler features, not language syntax.

Experimental or backend-specific attrs (e.g. Svelte `transition=`, `use=`) may appear in codegen maps before they are frozen here; prefer [`REACT.md`](./REACT.md) / [`SVELTE.md`](./SVELTE.md) / [`VUE.md`](./VUE.md) until listed above.

---

## 6. Spec ↔ parser checklist

| Production / topic | Parser / IR | Fixture or golden |
|--------------------|-------------|-------------------|
| `def` + `state`/`props` | `parser_declarations.c` | `tests/fixtures/basic_counter.cord` |
| `#{…}` / `\#{…}` | interp + escape | `tests/regression/escape-hash-brace/` |
| Quoted strings / dotted names | string lex | `tests/regression/string-dotted/` |
| `if` / `for` | control keywords | `tests/fixtures/if_for.cord` |
| `route` / nested layout | route_stmt | `tests/fixtures/nested_routes.cord` |
| `slot` / components | layout/slot | `tests/fixtures/component_slot.cord` |
| Typed props | check_service | `tests/fixtures/typed_props_ok.cord` |
| JSX trap `className` | check | `tests/regression/ia-classname-trap/` |
| Phase D hooks | hook_decl | `tests/fixtures/react_phase_d.cord` |
| Phase E Svelte surface | snippet/store/await | `tests/fixtures/svelte_phase_e.cord` |
| Attr schema | `schema/attrs.json` | LSP / check warnings |

---

## 1.0 frozen subset

**In freeze (stable):** indentation UI, `def`/`props`/`state`/`computed`, `if`/`for`, `#{…}`, modules/`route`/`layout`/`slot`, events `@`, `bind`, theme tokens, typed props (`string|number|boolean|any`), shared hooks lowered to IR (`ref`, context/provide, lazy, portal, effects, fetch/await, snippets/stores where mapped).

**Explicitly out of 1.0 language freeze (backend / experimental):** Solid/email/PDF/Next/Kit/native backends; `$bindable` / `{#key}` / `class:`/`style:` Svelte-only polish; arbitrary embedded JS/TS; LLM-on-compile. (Vue is Official SPA emit — no Vue-only language keywords.)

---

## 7. Change process

1. Propose syntax in an issue / PR with a fixture under `tests/fixtures` or `tests/regression`.
2. Update this file and the matching map docs in the same change.
3. Keep React and Svelte backends in sync when the construct is shared IR.
4. After 1.0, breaking syntax changes require a major version bump and an entry in ROADMAP.md.

---

*Last updated: Horizonte A gate — SPEC v1.0.*

## Experimental UI directives

Use these as standalone statements within a component body. The compiler lowers them to existing nodes before IR construction. The four official emitters share the translation.

```cord
def Profile
  state email="",invalid=0,saved=0
  form
    @field email "Email" email required
    @alert invalid "Check your email"
    @status saved "Saved"
```

- `@field NAME "LABEL" [email] [required]` produces a wrapping label and an input bound to NAME. The default type is text. Use an existing writable state variable.
- `@alert CONDITION "MESSAGE"` and `@status CONDITION "MESSAGE"` produce a conditional paragraph with the corresponding ARIA role.
- Names must be simple identifiers. The compiler validates spelling and option order. @field requires declared state. Other references are not fully type checked. Directives do not take a nested block. Use explicit labels and inputs for custom attributes.

Use `cordlang ai context --forms` for a short reminder and `cordlang ai inspect NAME [project]` to show declaration lines without their values. The single-file optimizer accepts `node bench/compare/compact.cjs file.cord --expand-ui` for canonical directive expansion. Both modes verify the generated output on all four targets before printing a candidate.

### Experimental collections and profiling

- Before markup, `@search visible beans q name region notes` defines a computed list filtered by the query across the named fields.
- In markup, `@table item items id name "Name" price "Price"` renders rows keyed by item.id and column headers with scope="col".
- Use `section.shop` for `section class=shop`. The shorthand also supports div, main, grid, row, col and article.
- Set `CORDLANG_PROFILE=1` during native compilation to print CPU clock ticks by phase on stderr.

### Experimental semantic UI, version 1

```cord
def Example
  state open=false,count=0
  @stack
    @banner
      h1 "Inventory"
    @tiles
      @panel
        @badge "New"
        @toolbar
          @toggle open "Details"
          @step count 1 "Add"
```

These directives expand to native elements and scoped classes. Containers accept child markup. Avoid explicit class attributes on the containers. Customize theme tokens and spacing through CSS as listed in [the schema](schema/semantic.json). The two actions require declared local state. Use booleans for toggles and numbers for increments. Use one event per button. As of C10, @step and @toggle use functional updates in dispatch order. Two steps of 2 in one task add 4 and two flips restore the original value. Explicit setter expressions retain their original semantics. A reset between steps replaces all prior increments. The IR dump records the state read and written by each compact action.

Before markup, `@short invalid name 3` tests trimmed length against a positive integer. Inside a form, `@submit "Save"` emits a primary submit button. The `@basket selected total products bag code price` declaration derives selected rows and their total in source order. It requires unique single-character product codes, numeric prices and a string holding one code per unit. Keep explicit keyed data structures for arbitrary identifiers.

Existing explicit markup remains supported. No WASM exports changed. Native embedders must rebuild with the updated AST and IR headers. IR nodes now share a program-owned source path and node pool. Do not free individual nodes or file pointers directly. Release the program with ir_free before releasing its AST.

## Grouped UI directives

These experimental forms lower to ordinary sibling nodes before IR generation. No additional container is emitted.

- `@fields required name "Name" email:email "Email"` emits two labeled, bound inputs. Declare distinct writable state first. Omit the leading `required` to make the group optional. Text is the default type.
- `@feedback rows "Loading" "Failed" empty "No results"` requires an earlier fetch named rows. It tests rowsLoading for status and rowsError for alert. The optional final pair adds an independent status condition, so define empty to exclude loading and error states.
- `@counted qty "Add" @click=setQty(qty+1)` emits a primary button labeled `Add (#{qty})` for a truthy quantity and an outline button labeled `Add` otherwise. Both use the same action.
- On component calls, `Coffee :bean :bag` forwards `bean=bean bag=bag`. Use explicit assignments for renamed props.

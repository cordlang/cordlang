# Cordlang Roadmap

> **IR para IA, no otro framework.** El trabajo se mide por un loop de agentes más corto, determinista y verificable.

> **Posicionamiento (no negociable):** Cordlang es un **lenguaje intermedio** optimizado para **vibecode/IA y ahorro de tokens** que describe UI y compila a destinos reales. **No** es el framework de producto web — eso es **[Runix](./RUNIX.md)** (SEO/runtime/deploy sobre Cordlang). Los backends Official (ESM/React/Svelte/Vue) son **interop y preview**, no “Cordlang-the-framework”. Si otras docs priorizan amplitud de backends o suenan a clonar Next, **gana este contrato** + [`AI_CONTEXT.md`](./AI_CONTEXT.md) + [`RUNIX.md`](./RUNIX.md).

Mensaje público:

> La forma más rápida de construir UI con IA — un `.cord` denso (pocos tokens) → IR → React / Svelte / Vue / ESM preview. El framework web de producto es **Runix**.

Documentos relacionados:

- [`docs/REACT.md`](./REACT.md) — mapa React → Cordlang
- [`docs/SVELTE.md`](./SVELTE.md) — mapa Svelte → Cordlang + checklist de paridad
- [`docs/IR.md`](./IR.md) — contrato del IR para backends
- [`docs/AI.md`](./AI.md) — contrato para modelos + schema de attrs
- [`docs/PREVIEW.md`](./PREVIEW.md) — ESM native preview (`cordlang run`)
- [`docs/TEMPLATES.md`](./TEMPLATES.md) — plantillas Cord-nativas
- [`docs/LSP.md`](./LSP.md) — editor / LSP mínimo

---

## En una mirada

| Track | Estado | Qué significa |
|-------|--------|---------------|
| Lenguaje | ✅ 1.0 congelado | Sintaxis y semántica en [`SPEC.md`](./SPEC.md) |
| Loop IA | ✅ base lista | `.cord` → `check` / `analyze` → preview o scaffold |
| Targets Official | ✅ | ESM preview, React, Svelte y Vue |
| Calidad | ✅ base CI | Goldens, regresiones, ASAN y `templates/counter` `--check` |
| M11 Playground WASM | ✅ | API de proyecto + UI multi-file + CI rebuild/zip |
| Runix | 🟡 fuera de este CLI | Repo sibling `../runix` + npm `@cordlang/runix` (Fase 1). No es un `--backend` aquí |

> **Prioridad activa:** [roadmap de ingeniería](../ROADMAP.md) y [alcance de esta entrega](../resource.md): cerrar el subcriterio funcional de selección en C06 / PR 2–3, no implementar el registro remoto. Los horizontes A–H y los hitos siguientes son históricos; sus marcas no certifican la matriz de comportamiento del candidato actual. No abrir nuevos backends.

---

## 0. Norte (visión)

```
src/**/*.cord
   │
   ├─► AST / IR canónico
   │
   ├──► Backend ESM     → cordlang run (JIT .cord → ES modules, sin Node)
   ├──► Backend React   → dist/react  (Vite + RR)
   ├──► Backend Svelte  → dist/svelte (Vite + runes)
   ├──► Backend Vue     → dist/vue    (Vite + Vue Router)
   └──► Experimental    → HTML legacy / Solid / email / …

IA / skills / cordlang ai  ──escribe──►  .cord
check / fmt / LSP / analyze ──valida──►  .cord
```

**Éxito 12 meses (Horizonte A):** IA escribe `.cord` → `check`/`analyze` atrapan traps (incl. `jsx-hook`/`jsx-map`/`jsx-tag`) → LSP buffer diags + hints → `run` (ESM) + `run react|svelte|vue --check` verdes; paridad SPA documentada; 3+ templates Cord.

**Éxito producto:** el mismo `src/**/*.cord` sin reescribir UI:

```bash
cordlang run              # ESM native preview (default, sin Node) — PREVIEW.md
cordlang run html         # legacy HTML single-document escape hatch
cordlang run react        # app React (Vite scaffold)
cordlang run svelte       # app Svelte (Vite scaffold)
cordlang run vue          # app Vue 3 (Vite scaffold)
```

Vue / Solid / email / PDF / Next / Kit: ver tiers en [`BACKENDS.md`](./BACKENDS.md) — **Official** = ESM/React/Svelte/Vue; el resto es **experimental/meta** (no el contrato IA default).

---

## 1. Estado actual (baseline)

### 1.1 Núcleo del lenguaje (compartido)

| Feature | Estado |
|---------|--------|
| Sintaxis indentada, tags, attrs, eventos `@` | ✅ |
| Componentes `def` / body-only por archivo | ✅ |
| `props` / `state` / `computed` | ✅ |
| `if` / `else` / `for` + `key=` | ✅ |
| Interpolación `#{expr}` | ✅ |
| Módulos `use` / `import` / rutas por path | ✅ |
| `layout` + `slot` | ✅ |
| `route` | ✅ |
| `theme` → CSS vars | ✅ parse + `theme_css` IR (G1) |
| Preview HTML legacy nativo en el `.exe` | ✅ state + setX + `#{x}` + bind + live if (contrato limitado) |
| IR canónico + dump `--ir` | ✅ |
| Expr mini-parser | ✅ |
| `cordlang check` + diagnostics | ✅ |
| `cordlang fmt` / `fmt --check` | ✅ |
| `cordlang symbols` / `goto` | ✅ |
| Source maps VLQ + attribution | ✅ (G7) |

### 1.2 Backend React

| Área | Estado |
|------|--------|
| Scaffold Vite + Tailwind + multi-file | ✅ |
| React Router (layout, Link, Outlet, params, navigate) | ✅ |
| useState / useReducer / useEffect / useLayoutEffect | ✅ |
| useRef / useContext / provide | ✅ |
| useMemo / useCallback / useTransition / useDeferredValue / useId | ✅ |
| useActionState + form action | ✅ |
| Suspense / lazy / portal / errorBoundary | ✅ |
| bind controlado | ✅ |
| RSC / Next / Remix | 🟡 meta-backend `next` (client wrap; no full RSC) |
| useSyncExternalStore / useInsertionEffect / useEffectEvent | ✅ |
| useImperativeHandle + forwardRef | ✅ |
| Tests de snapshot del codegen | ✅ |

### 1.3 Backend Svelte

| Área | Estado |
|------|--------|
| Scaffold Vite + Svelte 5 runes + Tailwind | ✅ |
| Multi-file pages/components/layouts | ✅ |
| `$state` / `$props` / `$derived` / `$effect` | ✅ |
| if / each / interpolación / eventos / bind | ✅ |
| Hash router propio + links `#/…` | ✅ |
| setContext / getContext | ✅ |
| Snippets / actions / await / portal | ✅ (Fase E) |
| SvelteKit (SSR/SSG/file routing) | 🟡 MVP meta-backend `sveltekit` (wrap SPA emit) |
| Lazy routes (`import()` + `{#await}`) | ✅ |
| Transitions / animations (`transition=` / in/out) | ✅ |
| Stores (`store` / `writable`) | ✅ |

---

## 2. Matriz de paridad React ↔ Svelte

Leyenda: ✅ hecho · 🟡 parcial · ❌ no · ≈ equivalente idiomático · — no aplica

| Concepto Cordlang / UI | React target | Svelte target | Prioridad |
|------------------------|--------------|---------------|-----------|
| Componentes + props | ✅ function + props | ✅ `$props()` | P0 done |
| State local | ✅ useState | ✅ `$state` | P0 done |
| Derived / memo | ✅ useMemo | ✅ `$derived` | P0 done |
| Effects | ✅ useEffect | ✅ `$effect` | P0 done |
| Layout effects | ✅ useLayoutEffect | ≈ `$effect.pre` | P1 |
| Lists + keys | ✅ map + Fragment | ✅ `{#each (key)}` | P0 done |
| Conditionals | ✅ && / ?: | ✅ `{#if}` | P0 done |
| Events | ✅ onClick | ✅ onclick | P0 done |
| Two-way bind | ✅ controlled | ✅ bind:value | P0 done |
| Refs / DOM | ✅ useRef | ✅ bind:this | P0 done |
| Context | ✅ createContext/Provider | ✅ setContext/getContext | P0 done |
| Routes + layout | ✅ React Router | ✅ hash router | P0 done |
| Nested routes / params | ✅ params + nested layouts | ✅ path params + nested | P1 done |
| Lazy / code-split | ✅ lazy+Suspense | ✅ import() + `{#await}` | P1 done |
| Portals | ✅ createPortal | ✅ `portal` / `use:portal` | P2 done |
| Error boundaries | ✅ class EB | ≈ onerror / boundary | P2 ≈ |
| Forms / actions | ✅ useActionState | ✅ formAction helper | P1 done |
| Transitions UI | ✅ useTransition | ✅ `transition=` / in/out | P2 done |
| Theme tokens | ✅ CSS vars | ✅ CSS vars | P0 done |
| Accessibility attrs | ✅ `aria-*`/`data-*` + img alt check | ✅ same | P1 done |
| Preview = same AST live | 🟡 state/bind/if (limited) | 🟡 same | P1 honest |
| Typecheck / diagnostics | ✅ `cordlang check` | ✅ shared | P1 done |
| Source maps .cord→out | ✅ VLQ from markers | ✅ VLQ from markers | P2 done |
| Hot reload .cord | ✅ `--watch` | ✅ `--watch` | P1 done |
| Vue / Solid backends | ✅ Vue 3 + Solid (IR-first) | — | F1/F2 done |
| email / PDF / Next / Kit | ✅ estáticos + meta | ✅ | F8–F11 |

---

## 3. Fases del roadmap

### Fase A — Consolidar el core ✅ DONE (agents 2026-07-23)

**Objetivo:** que `my-app` sea demo de producción confiable en React *y* Svelte.

| # | Item | React | Svelte | Estado |
|---|------|-------|--------|--------|
| A1 | Suite de fixtures `.cord` → snapshot codegen | ✅ | ✅ | `tests/fixtures` + `tests/golden` + `tests/run_tests.ps1` (8/8) |
| A2 | Context nativo Svelte (`context` / `ctx` / `provide`) | ✅ | ✅ | `contexts.js` + setContext/getContext |
| A3 | Theme tokens → CSS vars en ambos | ✅ | ✅ | `theme_css.c` → `src/theme.css` + `color=$primary` |
| A4 | Params de ruta `:id` en Svelte hash router | ✅ RR | ✅ | `matchRoute` + props `{...params}` |
| A5 | Fix quality codegen (expr, strings, deps) | 🟡 | 🟡 | goldens estables; polish residual en edges |
| A6 | CLI: `cordlang run react\|svelte --check` | ✅ | ✅ | npm install si falta + `vite build` |

**Definition of Done A:** ✅  
`cordlang run react --check` y `cordlang run svelte --check` en `my-app` → vite build OK.  
Suite golden: `tests\run_tests.bat`.

**Notas post-A:**
- Context en Svelte solo fluye padre→hijo (preferir `provide` en layout).
- Ampliar goldens con theme/context/params cuando se toque codegen otra vez.
- Siguiente: ~~Fase B~~ → ~~Fase C~~ → **Fase D/E** (deep React/Svelte) o backends sobre IR.

---

### Fase B — Paridad de app real ✅ DONE (agents 2026-07-23)

**Objetivo:** features que piden apps no-triviales.

| # | Item | React | Svelte | Estado |
|---|------|-------|--------|--------|
| B1 | Nested routes + layouts | ✅ `layout=shop` + RR groups | ✅ layout dinámico | ✅ |
| B2 | Lazy routes | ✅ lazy + Suspense | ✅ `import()` + `{#await}` | ✅ |
| B3 | Forms productivos | ✅ useActionState + bind | ✅ formAction helper | ✅ |
| B4 | Loading / empty | ✅ loading→Suspense, empty | ✅ empty + await UI | ✅ |
| B5 | Head / title | ✅ document.title effect | ✅ `<svelte:head>` | ✅ |
| B6 | Assets `public/` | ✅ copy tree | ✅ copy tree | ✅ |
| B7 | Fetch idiomático | ✅ `fetch x = "url"` | ✅ `$effect`+fetch | ✅ |
| B8 | Hot reload | ✅ `--watch` | ✅ `--watch` | ✅ |

**Definition of Done B:** ✅ goldens **10/10**; integration review **PASS**.

```bash
cordlang run react --watch
cordlang run svelte --watch --check
# route /shop/:id => ProductPage layout=shop lazy
# fetch products = "/api/products.json"
# title "Shop"
```

Ejemplos: `examples/phase_b_lazy_head.cord`, `examples/fetch_form.cord`, `tests/fixtures/nested_routes.cord`.

---

### Fase C — IR canónico + DX ✅ DONE (agents 2026-07-23)

**Objetivo:** IR compartido + tooling DX (check / fmt / symbols / preview state).

| # | Item | Estado | Notas |
|---|------|--------|-------|
| C1 | **IR canónico** post-AST | ✅ | `domain/ir/ir.{c,h}` → `ir_from_ast` + `ir_dump`; `compile --ir` |
| C2 | Expr language | ✅ | `domain/expressions/expr.{c,h}` normalize/validate; usado al bajar expr al IR |
| C3 | Type checker liviano | ✅ | `check_service`: unknown components, routes, dups, use vacío |
| C4 | Diagnostics con span | ✅ | `domain/diag` → `file:line:col: error\|warning: …` |
| C5 | Source maps | ✅ | VLQ mappings from `cordlang: source=` markers (`--sourcemap`) |
| C6 | Formatter `cordlang fmt` | ✅ | in-place + `--check`; whitespace/tabs/blanks |
| C7 | Symbols / goto | ✅ | CLI `symbols` + `goto <Name>` (LSP full = post-C) |
| C8 | Preview con state | ✅ | HTML runtime: `var count` + `setCount` + `data-bind` + `clUpdate` |

**Definition of Done C (ajustado MVP):** ✅  
- IR + dump + expr module livables  
- DX: check, fmt, symbols/goto, preview state, source attribution  
- Suite: **16/16** (`tests\run_tests.ps1`)  
- **Post-C IR-1 + IR-2 ✅:** services → IR; React (`react_ir.c`), Svelte y Vue emiten body **solo desde `IrNode`**.
Residual: theme.css scaffold puede usar origin. HTML preview body es IR-first (G2); contrato limitado documentado (state/bind/if).

```bash
cordlang compile file.cord --ir
cordlang check
cordlang fmt src/ && cordlang fmt --check src/
cd my-app && cordlang symbols && cordlang goto Counter
cordlang compile file.cord --backend react --sourcemap -o App.jsx
cordlang run   # preview con state reactivo (setX / #\{x\})
```

Docs: [`docs/IR.md`](./IR.md).

---

### Fase D — React avanzado / meta (paralelo o post-C)

| # | Item | Prioridad | Notas |
|---|------|-----------|-------|
| D1 | `useInsertionEffect` / `useEffectEvent` | ✅ | `insertionEffect` / `effectEvent` |
| D2 | `useSyncExternalStore` | ✅ | `externalStore` / `syncStore` |
| D3 | `useImperativeHandle` + forwardRef | ✅ | `def X forwardRef` + `imperativeHandle` |
| D4 | React 19 Actions polish | ✅ | pending alias, aria-busy, btn disabled, stub |
| D5 | Server Components / Next adapter | P3 | docs only (out of Phase D code) |
| D6 | Remix / TanStack Router option | P3 | docs only |
| D7 | React Native experimental | P3 | docs only |
| D8 | Testing Library recipes | ✅ | docs + `examples/phase_d_hooks.cord` |

---

### Fase E — Svelte avanzado / meta ✅ core (wrapper Kit MVP; sin SSR/SSG, 2026-07-23)

Mapa completo: [`docs/SVELTE.md`](./SVELTE.md) (basado en [svelte.dev/docs/svelte](https://svelte.dev/docs/svelte/overview)).

| # | Item | Estado | Notas |
|---|------|--------|-------|
| E1 | Context completo + context modules | ✅ | `setContext`/`getContext` + `contexts.js` |
| E2 | Svelte actions (`use:`) | ✅ | attr `use=tooltip` → `use:tooltip` (no confundir con `form action=`) |
| E3 | Transitions / animations | ✅ | `transition=` / `in=` / `out=` / `animate=` + imports |
| E4 | `{#await}` async UI | ✅ | `await expr then=v` + `loading` / `error` |
| E5 | Snippets reutilizables | ✅ | `snippet name(args)` + `render name(...)` |
| E6 | **SvelteKit** backend | ✅ MVP | `backends/sveltekit/` + `docs/SVELTEKIT.md` |
| E7 | Stores (`writable`) | ✅ | `store count = 0` → `writable` + `{$count}` |
| E8 | Attach/portal DOM | ✅ | `portal to=document.body` → `use:portal` helper |

**Demo:** `examples/phase_e_svelte.cord`  
**DoD E (MVP):** ✅ surface principal de [Svelte docs](https://svelte.dev/docs/svelte/overview) mapeada como React; el wrapper `sveltekit` SPA está hecho, pero SSR/SSG/file routing reales quedan post-E.

---

### Fase F — Ecosistema Cordlang (largo plazo)

| # | Item | Notas |
|---|------|-------|
| F1 | Backend **Vue 3** | ✅ Official — `backends/vue/` + goldens + template `--check` + [`VUE.md`](./VUE.md) |
| F2 | Backend **Solid** | ✅ `backends/solid/` + goldens + `docs/SOLID.md` |
| F3 | Package registry de componentes `.cord` | ✅ MVP local: `cordlang add` → `src/vendor|lib/` + [`PACKAGES.md`](./PACKAGES.md) (sin registry remoto) |
| F4 | AI prompts / skill “write cord not jsx” | ✅ `docs/AI.md` + `AGENTS.md` + `skills/write-cord` |
| F5 | Playground web (WASM compile) | ✅ M11.2 — project API + tree/tabs UI + CI rebuild/release zip ([PLAYGROUND.md](./PLAYGROUND.md)) |
| F6 | CI multi-backend | ✅ goldens Win/Linux; demo `--check` = G4 |
| F7 | Versionado del lenguaje (0.x → 1.0 freeze) | ✅ [`VERSIONING.md`](./VERSIONING.md) + `CORDLANG_VERSION` / `cordlang --version` |
| F8 | Backend **email** HTML estático | ✅ `backends/email/` + `static_html` + `docs/EMAIL.md` |
| F9 | Backend **pdf** (HTML + conversión externa) | ✅ `backends/pdf/` + `docs/PDF.md` |
| F10 | Meta **Next** (wrap React) | ✅ `backends/next/` + `docs/NEXT.md` + smoke |
| F11 | Meta **SvelteKit** (wrap Svelte) | ✅ `backends/sveltekit/` + `docs/SVELTEKIT.md` + smoke |
| F12 | Native Flutter/SwiftUI/Compose | 🟡 spike docs + [`NATIVE.md`](./NATIVE.md) + `examples/native/` (sin backend registrado) |

---

## 4. Priorización — Horizonte A (12 meses) / B (visión)

### Principios de ejecución

1. **IA en el workflow, no en el AST de build** — nada de `@ai` / `@generate` en el path crítico de compilación.
2. **Primero DX determinista** — errores claros > magia.
3. **Paridad React/Svelte antes de 10 backends.**
4. **Stdlib/templates Cord-nativos** antes de marketplace grande.
5. **Semántica / AI-score LLM** solo cuando el núcleo sea aburridamente sólido.

```
Hecho ──► Fases A–E MVP + IR + G/H + traps/LSP + ESM preview + Vue Official + M11 playground + LSP rename/references
AHORA ──► Horizonte B (registry remoto) — language DX; no new backends
DESPUÉS ► Registry remoto / MCP / native spikes; **Runix** = framework product (fuera de “otro backend CLI”)
```

### 4.0a Cerrar a medias (orden fijo)

| # | Epic | Estado | Notas |
|---|------|--------|-------|
| 1 | Paridad SPA React ↔ Svelte (A3) | ✅ | Residual idiomático ≠ bloqueo: `$bindable`, `{#key}`, `@attach`, Kit SSR |
| 2 | Vue → Official | ✅ | [VUE_PROMOTION.md](./VUE_PROMOTION.md) + template `--check` CI |
| 3 | Freeze meta backends | ✅ | Claims congelados en BACKENDS / NEXT / SVELTEKIT — no ampliar superficie |
| 4 | Playground WASM real | ✅ M11.2 | API + bundle export + tree/tabs UI + CI artifact — [PLAYGROUND.md](./PLAYGROUND.md) |
| 5 | **Runix** (framework) | ⏳ vision | Language stays Cordlang; product web framework = [RUNIX.md](./RUNIX.md) — not a new `--backend` |

### 4.0 Fase R — ESM native preview perfection

Track por fases (**E** = ejecutar R1→R4 en orden, un PR por fase). Contrato: [`PREVIEW.md`](./PREVIEW.md).

| # | Opción | Entregable | Estado |
|---|--------|------------|--------|
| **R1** | A — DX + rendimiento | Caché emit, watch `public/`, overlay/stderr, docs drift, smoke handler | ✅ |
| **R2** | B — Soft HMR | SSE `update` + reimport best-effort; full reload en entry/theme/css | ✅ |
| **R3** | C — `build esm` | `cordlang build esm` → `dist/esm` estático (subset preview) | ✅ |
| **R4** | D — Paridad runtime | errorBoundary / portal / suspense mínimos + degrade útil presets | ✅ |
| **R5** | E — Error overlay nativo | Overlay full-screen tipo Next: spans file:line:col, check en JIT, excerpt, code/hint | ✅ |

Orden fijo: **R1 → R2 → R3 → R4 → R5**. No mezclar fases en el mismo PR.

### 4.1 Horizonte A — épicas ejecutables

| # | Épica | P | Entregables | Criterio |
|---|-------|---|-------------|----------|
| **A1** | DX `.cord` | P0 | Diagnósticos; LSP buffer+completion+hover+fmt; skill al día | Agente edita con `check` verde sin inventar keywords |
| **A2** | Contratos anti-alucinación | P0 | `jsx-attr`/`jsx-hook`/`jsx-tag`/`jsx-map`/`bad-interp` + schema | Schema + check + fixtures `ia_fail_*` |
| **A3** | IR + paridad React/Svelte | P0–P1 | Checklist; goldens; IR.md | Misma app → React y Svelte |
| **A4** | Tooling IA | P1 | `cordlang ai` + skill; traps en LSP hints | Sin LLM en `compile` · ✅ |
| **A5** | Templates Cord | P1–P2 | templates/; docs | Repo + TEMPLATES.md |
| **A6** | Analyze determinista | P2 | `cordlang analyze` | Heurísticas sin LLM · ✅ |
| **A7** | Preview honest | P1 | bind + if live + contrato documentado | No claim SPA parity |

**Nota:** gate syntax 1.0 (SPEC) cerrado; el **loop IA** (A1/A2/A7) es residual activo — no mezclar con amplitud de backends.

### 4.2 Fase G — hecho (histórico)

| # | Item | Estado |
|---|------|--------|
| G0–G6 | Repo público, theme/HTML IR, CI, my-app `--check`, docs/AI skill, LICENSE | ✅ |
| G7 | Source maps reales | ✅ VLQ from source= markers |
| G8 | LSP full | ✅ usable: buffer diags + hint/code, completion contextual, hover, formatting, codeAction (`jsx-attr`/`bad-interp`); **rename + references** (components, same model as `goto`) |

### 4.2b Fase H — Madurez del proyecto ✅ (2026-07-24)

Objetivo: pasar de “interesante” a **serio para contribuidores** (confianza → evidencia → extensibilidad).

| # | Item | Estado | Notas |
|---|------|--------|-------|
| H1.1 | Tests de regresión por bug | ✅ | `tests/regression/` + runners; política en CONTRIBUTING/AGENTS |
| H1.2 | Arquitectura interna | ✅ | [`ARCHITECTURE.md`](./ARCHITECTURE.md) |
| H2.1 | Spec formal v0.x | ✅ | [`SPEC.md`](./SPEC.md) |
| H2.2 | Benchmarks de compile | ✅ | `make bench` / `bench/run_bench.sh`; CI opcional `bench.yml` |
| H2.3 | Comparación Cord vs JSX/Svelte | ✅ | `bench/compare/` + `RESULTS.md` (tamaño / compile, no FPS) |
| H3 | IR passes (plugins v1) | ✅ | `domain/ir/ir_pass` + `--pass` / `passes` en json; `strip-debug` |

**DoD H:** ✅ suite de regresión en CI; docs de arquitectura + SPEC; benches locales; passes opt-in sin romper goldens por defecto.

### 4.3 Horizonte B — meta / experimental (no diluir A)

| Tema | Notas |
|------|--------|
| Metadata semántica (`purpose`, `importance`) | ✅ vocabulario + check |
| AI eval harness | ✅ `bench/ai_eval/` |
| Marketplace `cord add` | 🟡 MVP local; **registry remoto pendiente** |
| Capabilities / presets multi-backend | ✅ `presets` + adapters React/Svelte/Vue/Solid · [`LIBRARIES.md`](./LIBRARIES.md) |
| Design system (tokens / type / elevate / composition) | ✅ MVP · [`DESIGN.md`](./DESIGN.md) |
| Email HTML / PDF | ✅ **meta** — no contrato IA default |
| Vue / Solid | Vue = **Official**; Solid = **experimental** |
| SvelteKit / Next | ✅ **meta** client wrap; no RSC/SSR real — claims congelados |
| Flutter / SwiftUI / Compose | 🟡 spike [`NATIVE.md`](./NATIVE.md) |
| Playground WASM | ✅ **M11.2** — VFS + `cordlang_compile_project` + tree/tabs UI + CI artifact |
| MCP Cordlang | ⏳ post-plan |
| **Runix** framework | ⏳ vision — [`RUNIX.md`](./RUNIX.md); not a CLI backend |
| `@ai` en fuente | Evitar en build |

### 4.4 No haremos

- Router / store / bundler / Vite / Next / servidor propios.
- Presentar Cord como “JSX más corto”.
- Priorizar 10 platforms antes de DX + contratos + paridad React/Svelte.
- Convertir templates React de internet a Cord como estrategia de UI/docs.

---

## 5. Roadmap por backend (vista rápida)

### React

1. ~~IR compartido~~ ✅ IR-2 (`react_ir.c`)  
2. Nested routes más profundos + loaders  
3. ~~Adapter **Next** (backend `next`, no ensuciar SPA)~~ ✅ MVP client wrap  
4. Más goldens Phase D / RSC profundo (fuera de MVP)

### Svelte

1. ~~IR compartido~~ ✅ IR-2  
2. `$bindable` / `{#key}` / special elements  
3. ~~Backend **SvelteKit**~~ ✅ MVP (`sveltekit` meta)  
4. Attachments `@attach` (Svelte 5 modern path)  

### Email / PDF

1. ~~HTML estático compartido~~ ✅ `static_html` + backends `email` / `pdf`  
2. Conversión PDF externa documentada (`run pdf --check` soft)

### ESM preview (`cordlang run`)

1. JIT `.cord` → ES modules + SSE reload ✅ MVP — [`PREVIEW.md`](./PREVIEW.md)  
2. Fase R (R1–R5) — perfeccionamiento ✅ — ver §4.0  
3. `cordlang run html` queda como **escape hatch** legacy (no el default)

### HTML preview (legacy — `cordlang run html`)

1. State básico ✅ (C8) + IR path (G2)  
2. `bind` inputs + live `if` + assign handlers ✅  
3. `for` = lista **estática** explícita (no fingir each)  
4. Contrato documentado — **no** paridad SPA; usar ESM o React/Svelte para apps reales  

---

## 6. Criterios de “listo para 1.0”

- [x] IR canónico usado por backends React/Svelte (emit body)  
- [x] Diagnostics útiles (`cordlang check`, spans)  
- [x] Preview nativo con state básico  
- [x] CI build + goldens Win/Linux (G3)  
- [x] Un solo proyecto demo pasa React + Svelte build en **CI** (G4)  
- [x] Paridad documentada ≥ 90% de la matriz P0/P1  
- [x] `docs/REACT.md` + `docs/SVELTE.md` al día con codegen (gaps residuales explícitos)  
- [x] Syntax freeze del subset 1.0 ([`docs/SPEC.md`](./SPEC.md) **1.0**)  
- [x] Theme + HTML sin residual AST en path IR (G1–G2)  
- [x] LICENSE publicada (Cordlang Attribution License 1.0)

---

## 7. No-objetivos (explícitos)

- No clonar el 100% de cada API de framework (libs internas, experimental flags).  
- No mantener class components React salvo ErrorBoundary.  
- No hacer Cordlang un lenguaje JS general-purpose **ni otro React/Vite**.  
- No meter LLM en el path de `compile` / CI.  
- No bloquear Svelte hasta “React perfecto”: **paridad por fases**, no por monolitismo.  
- No commitear `node_modules/`, `dist/` generados ni binarios locales.

---

## 8. Tracking sugerido (issues / milestones)

| Milestone | Contenido | Estado |
|-----------|-----------|--------|
| **M0 — Solid core** | A1–A6 | ✅ |
| **M1 — Real apps** | B1–B8 | ✅ |
| **M2 — Platform DX** | C1–C8 | ✅ |
| **M3 — Deep React** | D* selecto | 🟡 MVP |
| **M4 — Deep Svelte** | E* selecto | ✅ core; `sveltekit` queda como wrapper SPA, sin SSR/SSG/file routing |
| **M5 — IR platform** | IR-1 + IR-2 | ✅ |
| **M6 — Public + polish** | Fase G (G0–G6 ✅) | ✅ |
| **M7 — Horizonte A** | A1–A6 (DX, contratos, paridad, IA workflow, templates, analyze) | ✅ gate 1.0 |
| **M8 — Madurez** | Fase H (regresión, ARCHITECTURE, SPEC, bench, IR passes) | ✅ |
| **M9 — Horizonte B / meta** | Platform → Vue Official → Solid/email/PDF/Next/Kit (frozen) → native spike | 🟡 meta frozen |
| **M10 — ESM preview** | Fase R (R1 DX → R2 soft HMR → R3 build esm → R4 runtime → R5 error overlay) | ✅ |
| **M11 — WASM playground** | Emscripten core + browser UI | ✅ M11.2 project API + multi-file UI + CI rebuild/release zip |
| **M12 — Runix** | Framework product on Cordlang (web/SEO) | 🟡 repo sibling `../runix` + npm `@cordlang/runix` (Fase 1); SSG+ still open — [`RUNIX.md`](./RUNIX.md) |

Labels útiles: `lang:core`, `backend:react`, `backend:svelte`, `backend:vue`, `backend:esm`, `ir`, `dx`, `ci`, `docs`.

---

## 9. Cómo usar este roadmap

1. **Antes de codear un feature:** ¿vive en el AST/IR compartido o es solo emit de un backend?  
2. **Si es compartido** → parser + AST + backends Official en el mismo PR si es P0.  
3. **Si es idiomático de un solo framework** → solo ese backend + nota en la matriz.  
4. **Si es “framework web / SEO / SSR de producto”** → pertenece a **Runix**, no a un nuevo backend Cordlang.  
5. **Actualizar** `REACT.md` / `SVELTE.md` / `VUE.md` / esta tabla en el mismo cambio.

---

*Última actualización: lenguaje 1.0, CLI 0.0.013 alpha; Vue es Official; Cordlang = lenguaje / Runix = framework; M11.2 cierra el playground WASM (API de proyecto + UI multi-file + CI). LSP rename/references (G8 residual) cerrado. Horizonte B es una línea histórica; el orden de trabajo vigente está en el [plan raíz](../ROADMAP.md).*

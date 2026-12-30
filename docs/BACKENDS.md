# Backend tiers

Single source of truth for Cordlang **compile target** status. If README / ROADMAP / CLI help disagree, **this file wins** for tiers.

**Product split:** Cordlang = language + these backends. The web **framework** product is **[Runix](./RUNIX.md)** — not a new row in this table.

## Tiers

| Tier | Backends | Meaning |
|------|----------|---------|
| **Official** | `esm` / `preview`, `react`, `svelte`, `vue` | AI / language contract. React/Svelte/Vue tienen goldens y `templates/counter` `--check` en CI; ESM tiene regresiones y un smoke dedicado. |
| **Experimental / meta** | `solid`, `html` (legacy), `email`, `pdf`, `next`, `sveltekit` | Useful, not the default AI loop. Soft / smoke only. |

Native (Flutter / SwiftUI / Compose) is **experimental** and not a registered CLI backend — see [NATIVE.md](./NATIVE.md). WASM playground (multi-file) ships under `playground/` — see [PLAYGROUND.md](./PLAYGROUND.md).

**Freeze:** do not add new CLI backends until a registry epic needs them. Do not add “Runix” as a backend name here — Runix is a separate product surface. Close half-done work first.

## Feature matrix (honesty, not marketing)

| Feature | esm | react | svelte | vue |
|---------|-----|-------|--------|-----|
| state / props / if / for / events | yes | yes | yes | yes |
| routes / layouts | yes | yes | yes | yes |
| context provide/ctx | yes | yes | yes | yes |
| forms / actions | partial | yes | yes | partial |
| assets / fonts / theme | yes | yes | yes | yes |
| `check` / `analyze` | yes | yes | yes | n/a (source-level) |
| scaffold Vite `--check` | n/a (native) | yes (CI) | yes (CI) | yes (CI) |
| presets icons/motion/charts | stub in preview | yes | yes | yes |

**`list_if.selection` · four official targets, one capability.** The [Chromium gate](../bench/compare/README.md#list-selection-in-chromium) checks the child’s IR and emitted key/callback, then builds and mounts the parent and child. A build alone does not prove that selecting Luz, Ana and Luz updates the parent with their IDs. The same interaction runs against manual React, Svelte and Vue controls; ESM has no manual reference. Require the seven positive results and the specific negative control on the same commit before attributing a pass. This is not a claim about visual equality, reordering or focus retention.

## Meta wrappers (frozen claims)

| Backend | Reality |
|---------|---------|
| `next` | SPA React emit inside a Next App Router shell. **Not** RSC / SSR / file-routing parity. [NEXT.md](./NEXT.md) |
| `sveltekit` | SPA Svelte emit inside a Kit page. **Not** SSR/SSG/file-routing parity. [SVELTEKIT.md](./SVELTEKIT.md) |

## Tests

| Script | Role |
|--------|------|
| `tests/run_tests.ps1` / `.sh` | Goldens: react, svelte, **vue**, solid; regresiones de backends, incl. ESM |
| `tests/run_template_check.ps1` | Official SPA: react + svelte + **vue** `--check` |
| `tests/run_preview_smoke.ps1` | Official ESM: `run --smoke`; todavía no se invoca en el CI por defecto |
| `tests/run_backend_parity.ps1` / `.sh` | Tiers + compile smoke; `-Full` añade template `--check` y preview smoke |
| `tests/run_list_if_browser.py` | Per-variant check/IR/emit/build/launch/interaction evidence for the list; the last stage tests actual browser behavior. |

## CLI one-liners

```text
Official:   preview|esm, react, svelte, vue
Meta:       solid, html, email, pdf, next, sveltekit
```

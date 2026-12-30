<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="assets/brand/logo-wordmark-dark.svg">
    <img src="assets/brand/logo-wordmark.svg" width="250" alt="Cordlang">
  </picture>
</p>

<h1 align="center">A compact UI language for AI agents</h1>

<p align="center">Write a component once in <code>.cord</code>. Validate and preview locally, then export to React, Svelte 5, or Vue 3.</p>

<p align="center">
  <a href="docs/PLAYGROUND.md">Playground</a> ·
  <a href="docs/GUIDE.md">Quick start</a> ·
  <a href="docs/EXAMPLES.md">Examples</a> ·
  <a href="ROADMAP.md">Roadmap</a>
</p>

<p align="center"><strong>C17 compiler</strong> · <strong>Local preview without Node.js</strong> · <strong>No model calls</strong></p>

---

## Build once. Target four ways.

Cordlang keeps interface source compact and readable for people and coding agents. A local C compiler checks your `.cord` files, starts a preview, and can generate projects for the frameworks your team already uses.

<p align="center">
  <img src="assets/cord-counter.png" width="600" alt="Cordlang counter running in the native local preview">
</p>

## A counter in Cord

This component has state, props, layout, styling, and click handlers in one small file.

```cord
def Counter
  state count=0
  props label="Counter"

  col gap=16 p=24 center
    h1 "#{label}" size=2xl bold
    p "Count: #{count}" size=lg muted
    row gap=8 center
      btn "-" @click=setCount(count - 1) variant=outline
      span "#{count}" size=4xl bold
      btn "+" @click=setCount(count + 1) variant=primary
    btn "Reset" @click=setCount(0) variant=ghost
```

<details>
<summary>See the equivalent hand-written JSX</summary>

```jsx
export default function Counter({ label = "Counter" }) {
  const [count, setCount] = React.useState(0);
  return (
    <div className="flex flex-col gap-4 p-6 items-center">
      <h1 className="text-2xl font-bold">{label}</h1>
      <p className="text-lg text-gray-500">Count: {count}</p>
      <div className="flex gap-2 items-center">
        <button className="btn outline" onClick={() => setCount(count - 1)}>-</button>
        <span className="text-4xl font-bold">{count}</span>
        <button className="btn primary" onClick={() => setCount(count + 1)}>+</button>
      </div>
      <button className="btn ghost" onClick={() => setCount(0)}>Reset</button>
    </div>
  );
}
```

</details>

## Code size, measured

For this counter, the agent writes 116 Cord tokens. The hand-written JSX version uses 197 with `o200k_base`. Measurements use the same tokenizer and line endings.

| Tokenizer | Cordlang | JSX | Svelte | Fewer vs JSX | Fewer vs Svelte |
| --- | ---: | ---: | ---: | ---: | ---: |
| `o200k_base` | 116 | 197 | 189 | 41.1% | 38.6% |
| `cl100k_base` | 116 | 185 | 189 | 37.3% | 38.6% |

These counts cover the [three source files](bench/compare/cases/counter/) and exclude prompts, retries, dependencies, and generated output. One component does not predict the cost of a full application.

[See the full Loma storefront comparison](bench/storefront/README.md). Its UI used 632 Cord tokens versus 1,353 JSX tokens with `o200k_base`. Including shared CSS and product data, the measured reduction was 20.8%.

<details>
<summary>Reproduce the counts and browser check</summary>

From the repository root with Node.js and npm:

```sh
npm install --no-save --package-lock=false gpt-tokenizer@3.4.0
node bench/compare/tokens.cjs
```

After building the CLI, install Playwright for Python and Chromium. The script creates a temporary project and checks 0 → 1 → 2 → 1 → 0 in ESM, React, Svelte, and Vue. Keep ports 4173–4176 free.

```sh
python3 -m pip install playwright
python3 -m playwright install chromium
bash tests/run_counter_browser.sh
```

</details>

## Get started

Use a release build if one is available for your platform. Otherwise, clone the repository and build the C17 CLI. Keep the checkout to use the project templates.

```sh
git clone https://github.com/cordlang/cordlang.git
cd cordlang
make
export PATH="$PWD:$PATH"
```

On Windows, build with PowerShell and MinGW GCC:

```powershell
.\build.bat
$env:Path = "$PWD;$env:Path"
```

Create a project and start the local preview at [127.0.0.1:4173](http://127.0.0.1:4173):

```sh
cordlang init demo --template counter
cd demo
cordlang check
cordlang run
```

Edit `src/components/Counter.cord` and save. Try changing the increment from 1 to 2. Stop the preview with Ctrl+C. For a larger example, open the [dashboard template](templates/dashboard/).

### Export to a framework

Inside `demo`, build and check a target. This step uses Node.js and npm.

```sh
cordlang run react --check
```

Replace `react` with `svelte` or `vue`. Edit files in `src/**/*.cord`; regeneration can replace files under `dist/`.

## Work with an AI agent

Start with the [compact AI guide](docs/AI_CONTEXT.md) and [attribute schema](docs/schema/attrs.json). For agents with skills support, add the Cordlang writing and repair skills:

```sh
npx skills add cordlang/cordlang -s write-cord -s fix-cord-check -y
```

> Add a reset button to the counter. Edit only `.cord` files. Run `cordlang check --json`, fix any errors, then verify that pressing + twice and Reset returns the counter to zero. Report what you tested.

Use `cordlang analyze` for optional heuristics. A clean diagnostic report still needs an interaction test. See the [agent workflow](docs/AI_WORKFLOW.md) and [editor setup](docs/LSP.md).

## Targets and current status

The [1.0 language subset](docs/SPEC.md) is frozen. The [CLI and language server](docs/VERSIONING.md) are in alpha.

| Target | What it provides |
| --- | --- |
| [ESM](docs/PREVIEW.md) | Local preview without Node.js. Forms are partial; icons, motion, and charts use placeholders. |
| [React](docs/REACT.md) | Vite project with JSX and React Router. |
| [Svelte 5](docs/SVELTE.md) | Vite project using runes. Some binding and error-boundary features are partial. |
| [Vue 3](docs/VUE.md) | Single-file components, hash routing, and partial form actions. |

Shared language features include state, props, events, conditionals, lists, layouts, routes, and context.

**Experimental targets** include Solid, legacy HTML, email, and HTML for external PDF conversion. Next.js and SvelteKit wrap a single-page app. Full server rendering and framework file routing are outside those wrappers. See the [support matrix](docs/BACKENDS.md).

## How it works

The C compiler parses `.cord` into a syntax tree and converts it to a [shared intermediate representation](docs/IR.md). Each target reads that representation. [Runix](docs/RUNIX.md) is a separate web framework for runtime, SEO, and deployment.

[Syntax reference](docs/CHEATSHEET.md) · [Architecture](docs/ARCHITECTURE.md) · [Contributing](CONTRIBUTING.md) · [Authors](AUTHORS.md)

## License

Cordlang uses the [Cordlang Attribution License 1.0](LICENSE). Review its redistribution terms and required “Built with Cordlang” credit for public use.
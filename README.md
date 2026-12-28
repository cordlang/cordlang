# Cordlang

**English** · [Español](README.es.md) · [Playground](docs/PLAYGROUND.md) · [Guide](docs/GUIDE.md) · [Examples](docs/EXAMPLES.md) · [Roadmap](ROADMAP.md)

**A compact UI language for AI agents.** Write a component once in `.cord`, check it locally and preview it without Node.js. The same source can generate a React, Svelte 5 or Vue 3 project. Compilation runs locally in C and never calls a language model.

[Try the Loma storefront](bench/storefront/README.md) · 770 Cord tokens vs 1,353 JSX tokens for the UI with o200k_base. Including shared CSS and product data, the reduction was 19.8%.

## One counter, four ways to run it

In this example, the agent writes **116 tokens** of Cordlang. The hand-written JSX takes **197** with the same tokenizer (`o200k_base`).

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

<p align="center">
  <img src="assets/cord-counter.png" width="480" alt="Native preview after pressing + twice. The count is 2.">
</p>

The screenshot shows the [benchmark component](bench/compare/cases/counter/app.cord) mounted in the counter template. The stock template uses a simpler component.

<details>
<summary>Compare the hand-written JSX</summary>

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

### How much source does the agent write?

| Tokenizer | Cordlang | JSX | Svelte | Fewer tokens vs JSX | vs Svelte |
| --- | ---: | ---: | ---: | ---: | ---: |
| `o200k_base` | 116 | 197 | 189 | 41.1% | 38.6% |
| `cl100k_base` | 116 | 185 | 189 | 37.3% | 38.6% |

These counts cover the [three source files](bench/compare/cases/counter/) with LF line endings. They exclude prompts, retries, dependencies and generated output. One component cannot predict the cost of a full app.

<details>
<summary>Reproduce the counts and browser checks</summary>

From the repository root with Node.js and npm

```sh
npm install --no-save --package-lock=false gpt-tokenizer@3.4.0
node bench/compare/tokens.cjs
```

After building the CLI, use Bash, Python in a virtual environment and Node.js/npm. Keep ports 4173–4176 free. The script creates a temporary project, installs dependencies and checks the sequence 0 → 1 → 2 → 1 → 0 in ESM, React, Svelte and Vue.

```sh
python3 -m pip install playwright
python3 -m playwright install chromium
bash tests/run_counter_browser.sh
```

</details>

For small edits, try `cordlang ai context --mini`. This branch also accepts `h2=item.name bold` for `h2 "#{item.name}" bold`. [Compare the source and test a 100-product catalog](bench/compare/README.md).

## Run your first project

Check [Releases](https://github.com/cordlang/cordlang/releases) for a build for your platform. If you have the CLI on your PATH, skip the build step. Keep the checkout for the templates.

```sh
git clone https://github.com/cordlang/cordlang.git
cd cordlang
```

**Linux / macOS** · C17 compiler and Make

```sh
make
export PATH="$PWD:$PATH"
```

**Windows** · PowerShell + MinGW GCC

```powershell
.\build.bat
$env:Path = "$PWD;$env:Path"
```

From the repository root, create a project and open the [local preview](http://127.0.0.1:4173).

```sh
cordlang init demo --template counter
cd demo
cordlang check
cordlang run
```

Edit `src/components/Counter.cord` and save. Try changing the increment from 1 to 2. Stop the server with Ctrl+C. For a larger example, try the [dashboard template](templates/dashboard/).

### Export a project

Inside `demo`, choose one target. The build check uses Node.js and npm.

```sh
cordlang run react --check
```

Replace `react` with `svelte` or `vue`. To explore the React build, run `cd dist/react` and `npm run dev`. Keep edits in `src/**/*.cord` because regeneration can replace files under `dist/`.

## Working with an AI agent

Agents can start with the [compact guide](docs/AI_CONTEXT.md) and [attribute schema](docs/schema/attrs.json). For agents with skills support, install the writing and repair instructions in your project.

```sh
npx skills add cordlang/cordlang -s write-cord -s fix-cord-check -y
```

> Add a reset button to the counter. Edit only .cord files. Run `cordlang check --json`, fix any errors, then verify that pressing + twice and Reset returns the counter to zero. Report what you tested.

Use `cordlang analyze` for optional heuristics. A clean diagnostic report still needs an interaction test. See the [agent workflow](docs/AI_WORKFLOW.md) and [editor setup](docs/LSP.md).

## What works today

The [1.0 language subset](docs/SPEC.md) is frozen. The [CLI and language server](docs/VERSIONING.md) are in alpha. Shared features include state, props, events, conditionals, lists, layouts, routes and context.

| Official target | Use it for |
| --- | --- |
| [ESM](docs/PREVIEW.md) | Local preview without Node.js. Partial forms and placeholder icons, motion and charts. |
| [React](docs/REACT.md) | Vite project with JSX and React Router. |
| [Svelte 5](docs/SVELTE.md) | Vite project with runes. Some binding and error boundary features are partial. |
| [Vue 3](docs/VUE.md) | Single-file components, hash routing and partial form actions. |

**Experimental** · Solid, legacy HTML, email and HTML for external PDF conversion. Next.js and SvelteKit wrap a single-page app. Full server rendering and framework file routing are outside those wrappers. See the [support matrix](docs/BACKENDS.md).

## Under the hood

The C compiler parses `.cord` into a syntax tree, then converts it into a [shared intermediate representation](docs/IR.md). Each target reads that representation. [Runix](docs/RUNIX.md) is a separate web framework for runtime, SEO and deployment.

[Syntax reference](docs/CHEATSHEET.md) · [Architecture](docs/ARCHITECTURE.md) · [Contributing](CONTRIBUTING.md) · [Authors](AUTHORS.md)

**License** · [Cordlang Attribution License 1.0](LICENSE). See the license for redistribution terms and the required “Built with Cordlang” credit for public use.

# Loma · Cordlang and React storefront benchmark

[Shop](cord/src/pages/Shop.cord) · [Coffee component](cord/src/components/Coffee.cord) · [Hand-written React](react/App.jsx) · [Browser checks](check.py)

![Loma rendered from Cordlang with the React backend](loma.png)

Loma is a single-page Spanish-language coffee shop demo. Six products use stable single-character codes. It supports searching by origin, flavor or name, adding and removing multiple items, a running COP total, a delivery form, validation and simulated order confirmation. No payment, persistence of orders or external submission is involved. The cart encoding is a small fixture for this catalog. For arbitrary SKUs use structured order lines.

## Reproduce

From the repository root use a C17 toolchain, Make, Node with npm and Python in a virtual environment. Leave port 4173 free.

```sh
make
npm install --no-save --package-lock=false gpt-tokenizer@3.4.0
node bench/storefront/count.cjs
python3 -m pip install playwright
python3 -m playwright install chromium
python3 bench/storefront/check.py
```

To explore the native preview, run `cd bench/storefront/cord` followed by `../../../cordlang run`. The test runner builds three Vite sites and the manual React control in the same React scaffold, restoring the generated app after the reference build. Use `--built` to retest existing builds. Set `CHROMIUM_PATH` for a system Chromium, or `CAPTURE` to an existing folder to capture full-page screenshots of the Cord-generated React site.

## Results

The single authored implementation in each language uses the same [CSS](cord/public/site.css) and [public catalog](cord/public/beans.json). Both use a two-minute session cache, two retries for network/5xx failures and the same validation rules. The manual React version is written independently of the generated JSX. Its router-free entry uses the same build scaffold. Counts include final newlines, normalize CRLF to LF, and tokenize each file separately. The Cord UI total includes its route declaration, page and component. The React UI total covers App.jsx, including its data loader. Shared assets are added equally. Excluded are build configuration, compiler, generated files, dependencies, tests and screenshots.

| Encoding | Cord UI | React UI | Reduction | CSS + data | Cord total | React total | Reduction |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| o200k_base | 726 | 1,353 | 46.3% | 1,586 | 2,312 | 2,939 | 21.3% |
| cl100k_base | 748 | 1,332 | 43.8% | 1,592 | 2,340 | 2,924 | 20.0% |

Adding the cost of a single `cordlang ai context --mini` to Cord alone leaves **17.0%** and **15.7%** savings respectively. This is a sensitivity calculation. Neither the total bill for authoring a site nor the success rate of independent model sessions can be inferred from file lengths. A CSS-heavy site has less room for savings. Share a design system between pages and avoid resending it on each edit.

### Behavior verified

Chromium on Linux passed the same checkout tests on ESM preview, generated React, Svelte 5, Vue 3.5 and manual React at widths of 390, 768 and 1280 pixels. Checks exercise column count, horizontal overflow, motion preferences, labels, Tab and Enter, empty search, reactive child updates, totals, invalid fields and successful simulated checkout. At desktop width a forced HTTP 503 also verifies exactly three attempts and recovery. Native preview sends no-store. The test supplies an additional cacheable response to verify both policies.

The rebuilt WebAssembly compiler is loaded in Chromium and compiles the same three files through the project API for all four targets. The running storefronts use CLI-generated output. These checks cover behavior rather than pixel equivalence or a complete accessibility audit.

### Paired agent runs

For an end-to-end comparison give both agents the public CSS and JSON, identical acceptance criteria and equal retry limits. Fix model and tool versions. Record every measured turn, including corrections, in private JSONL logs. Keep the source and environment isolated per trial. Run the same browser checks and record a Boolean result for each trial. Keep logs outside the repository.

`python3 bench/storefront/usage.py pairs.json` aggregates metered `turn.completed` events with input, cached input and output counts. Provide a JSON array with one object like the following per pair.

```json
[{"cord":{"log":"c.jsonl","passed":true},"react":{"log":"r.jsonl","passed":true}}]
```

The summary counts cached input once, includes failed attempts in the numerator, and reports no reduction if either side lacks successful trials. The results table above measures source only. No paired billing logs were available for this run.

### Compact forms and session checks

Run `node bench/storefront/count.cjs --manifest` for LF-normalized SHA-256 hashes and per-file token counts. The canonical expansion of the fields, messages, search and compact syntax restores 806 / 824 UI tokens. The compact source saves 80 and 76 respectively. The Shop summary from `cordlang ai inspect Shop bench/storefront/cord` is 65 o200k tokens against 573 for the file. It omits implementation details. Count any subsequent reads as part of agent usage.

Run `python3 bench/storefront/profile.py` for 25 complete process timings per command after three warmups. Browser checks also compare 500 deterministic WASM calls using three versions of Coffee (original, same-length edit, invalid) with cold responses on four targets. They verify cache hits and reset. See [the research plan](../../docs/TOKEN_ECONOMY.md) for coverage limits.

The paired report includes total tokens per successful task across all attempts and separate p10, median and p90 savings on matched successes only. Supply all attempts, keep separate manifests for creation and maintenance, and exclude logs containing incomplete or unmetered turns from published comparisons.

### Local AI benchmark

GitHub Actions runs source counts, mock accounting tests and browser checks only. The local runner loads a trusted GGUF chat model directly with llama.cpp. No API key, server or automatic model download is involved. Use Python 3.11+, a model supporting 24,576 context tokens, and a local Docker daemon. Remote Docker contexts would expose generated code and are rejected.

Prepare dependencies once while online, after running the reproduction steps above. This builds the judge from public fixtures. Keep the model outside the checkout.

```sh
# Only for direct GGUF inference
python3 -m pip install llama-cpp-python
work=$(mktemp -d)
python3 bench/storefront/meter/seed.py "$work/image"
docker build -t loma-judge "$work/image"
python3 -B bench/storefront/meter/replay.py "$work"
```

Disconnect the machine from the network for private inference. Run from the repository root and use a fresh output directory outside the checkout.

```sh
python3 -B bench/storefront/meter/run.py "$HOME/loma-run-01" --model "$HOME/models/coder.gguf" --pairs 3 --attempts 2
```

The judge uses a disposable container with networking disabled. Both submissions use React builds, the same CSS, catalog and brief. Cord receives an additional counted syntax example. The local report includes the model fingerprint, usage and success rates. Cache hits are unknown. Each repair includes the previous submission and diagnostics. Failed attempts count toward tokens per success. A lower Cord pass rate or no matched success leaves the threshold inconclusive. The experiment excludes asset creation and external tools.

### Using OpenCode from your terminal

Follow the Docker setup above, skipping llama-cpp-python. Choose an installed provider/model from `opencode models`. Replace the example ID with your own.

```sh
python3 -B bench/storefront/meter/run.py "$HOME/loma-run-02" --opencode local/coder --pairs 3 --attempts 2
```

This explicitly invokes your configured CLI in a temporary directory with tools denied. Choose a local provider and disconnect for offline use. Remote providers (including hosted Grok) can receive the public task, generated code and repair diagnostics and may charge for usage. Review global plugins, session retention and provider settings before enabling this option. No model is selected automatically. The CLI must support JSON step_finish events with separate input, output, reasoning and cache counts. Missing or inconsistent totals abort the run. The CLI controls its own output limits.

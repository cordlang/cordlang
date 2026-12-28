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
| o200k_base | 806 | 1,353 | 40.4% | 1,586 | 2,392 | 2,939 | 18.6% |
| cl100k_base | 824 | 1,332 | 38.1% | 1,592 | 2,416 | 2,924 | 17.4% |

Adding the cost of a single `cordlang ai context --mini` to Cord alone leaves **14.3%** and **13.1%** savings respectively. This is a sensitivity calculation. Neither the total bill for authoring a site nor the success rate of independent model sessions can be inferred from file lengths. A CSS-heavy site has less room for savings. Share a design system between pages and avoid resending it on each edit.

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

# Small application reserve v1

Run `python3 -B tests/reserve_browser.py` after building the CLI and installing
Node/npm, Playwright and Chromium. The test runs on local data only.

The 60 blocks in apps.txt are separately authored small programs. Each header
lists the application name, actions and final visible text. An action of the
form label=value fills a control. Other actions click a named button. The
runner wraps each body in an explicit component, checks it, and compiles it
independently for each target. Four shared routing shells amortize dependency
installation. Each browser exercise has its own fresh page and context.

The set was written after the C10 implementation. It contains no Loma edits.
During fixture calibration, the shorthand validation example needed an
explicit component and the score and percentage displays needed computed
labels to avoid whitespace differences. Expected outputs were kept fixed.
Treat the resulting published set as regression coverage once it informs a
language change. The examples share UI idioms and are not 60 production
projects, paired framework baselines or independent agent sessions. Do not
derive source savings, task success rates for agents or an 80% claim from it.

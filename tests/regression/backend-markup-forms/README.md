# Official backend markup and form controls

The same source used to emit invalid JSX (duplicate App declaration and unescaped
quotes), invalid Svelte/Vue markup (void tags and literal interpolation), and
incorrect input/radio/checkbox bindings. It also exposed lost root-level if/else
branches in template backends and incorrect links in single-page/no-router apps.
The expected outputs pin each official target; backend_correctness.py independently
checks selected semantic invariants and decodes source maps.

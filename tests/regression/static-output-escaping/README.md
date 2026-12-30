Regression: a quoted handler argument was emitted inside an unescaped HTML
attribute, ordinary string states became null, and link targets bypassed the
shared scheme check in the IR-driven legacy/static HTML paths.

The email snapshot and platform regression script cover static output; the
script also parses the legacy attribute and checks the initial runtime state.

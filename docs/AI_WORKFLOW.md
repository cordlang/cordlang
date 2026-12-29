# Cordlang AI workflow (no LLM in compile)

Cordlang keeps **AI in the edit loop**, never in the AST/`compile` path. Cordlang is the **language**; the web **framework** product is [Runix](./RUNIX.md).

Install agent skills (once per project or globally): `npx skills add cordlang/cordlang -s write-cord -s fix-cord-check -y`

## Happy path (vibecode)

```bash
# 1. Propose / edit .cord (human or agent + write-cord skill)
# 2. Validate
cordlang check
cordlang check --json     # machine-readable diags (+ code/hint)
cordlang analyze          # optional score / structure heuristics
cordlang analyze --json
# 3. Preview or build
cordlang run react --watch
# or
cordlang run svelte --check
```

## CLI helper

```bash
cordlang ai               # print this workflow + pointers
cordlang ai check [path]  # same as: cordlang check [path]
cordlang ai context       # compact contract (docs/AI_CONTEXT.md)
cordlang ai doctor [path] # check + analyze summary
```

## Agent loop

1. Prefer [`AI_CONTEXT.md`](./AI_CONTEXT.md); fall back to [`AI.md`](./AI.md) + [`schema/attrs.json`](./schema/attrs.json).
2. Patch `.cord` only (not `dist/**`).
3. Run `cordlang check` (or `check --json`) — fix until zero errors. Apply `hint` fields.
4. Optionally `cordlang analyze` for unused comps / missing `to` / layout `slot` / vibecode heuristics.
5. Mention run commands to the user.

## Analyze score weights (deterministic)

| Issue | Weight |
|-------|--------|
| `link` without `to=`/`href=` | −15 |
| layout-like component without `slot` | −10 |
| unused component | −5 |
| no `h1` / too many `h1` | −5 / −3 |
| fetch without loading/error UI | −8 |
| form/action without `pending=` | −6 |
| interactive `btn`/`link` without `purpose=` | −2 (info) |

Assume `check` is green before trusting analyze.

## Fixtures (IA-fail → fix)

Under `tests/fixtures/`:

| Fixture | Trap |
|---------|------|
| `ia_fail_classname.cord` | `className=` / JSX attr (`code: jsx-attr` + hint) |
| `ia_fail_interp.cord` | `{count}` in text instead of `#{count}` (`code: bad-interp`) |
| `ia_fail_unknown_attr.cord` | attr not in schema on built-in tag |
| `ia_fail_bad_prop_type.cord` | invalid prop type (not string\|number\|boolean\|any) |

Agents should turn these red cases into green by rewriting to Cord idioms. Prefer `skills/fix-cord-check` when check fails.

## Skills

| Path | Role |
|------|------|
| [`skills/write-cord/`](../skills/write-cord/) | Author `.cord` |
| [`skills/fix-cord-check/`](../skills/fix-cord-check/) | Repair from `check --json` hints |
| This doc + `cordlang ai` | Propose → check loop |

**Never** emit `@ai` blocks that the compiler must call an LLM to expand.

## Focused patches

Build the native CLI first. For an existing project with src/ and a unique top-level component, select the narrowest useful range locally. Keep the ticket under local control. Only prompt.txt goes to the agent. This example simulates its raw reply and previews a change without writing to the source.

```sh
work=$(mktemp -d)
root=bench/storefront/cord
python3 scripts/cord_patch.py focus "$root" Shop --find '@short short name' --slot 3 --task 'Change minimum name length to 4.' --ticket "$work/ticket.json" > "$work/prompt.txt"
printf '4\n' | python3 scripts/cord_patch.py preview "$root" "$work/ticket.json" --reply - > "$work/change.patch"
git apply --check --directory="$root" "$work/change.patch"
cat "$work/change.patch"
```

After review, use `python3 scripts/cord_patch.py apply "$root" "$work/ticket.json" --diff "$work/change.patch"` from the repository root. This rechecks the revision, exact scope and staged project before replacing the file. Run behavioral tests separately. If sources changed, focus again.

For a block use `--line 23 --lines 3` without a slot. Add up to ten read-only lines on each side with `--context 2` or another count. Start the replacement at column one and preserve relative indentation. For OpenCode with tools disabled and an offline model, pass its JSONL response via `--events FILE` in place of `--reply -`. A single complete text answer is required. Existing one-file UTF-8 unified patches relative to the project root also work via `--diff FILE`. Offsets, additional files and changes outside the selection are rejected. Keep prompts and event logs private.

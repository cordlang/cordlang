#!/usr/bin/env bash
# From the repository root after make. Requires Node/npm, Python + Playwright.
set -eu
root="$(cd "$(dirname "$0")/.." && pwd)"
cd "$root"
tmp=$(mktemp -d "$root/.tmp-counter.XXXXXX")
pids=()
cleanup() {
  for pid in "${pids[@]}"; do kill "$pid" 2>/dev/null || true; done
  rm -rf "$tmp"
}
trap cleanup EXIT
trap 'exit 1' INT TERM
python3 - <<'PY'
import socket
for port in range(4173, 4177):
    with socket.socket() as sock:
        sock.bind(('127.0.0.1', port))
PY
"$root/cordlang" init "$tmp/site" --template counter
cd "$tmp/site"
cp "$root/bench/compare/cases/counter/app.cord" src/components/Counter.cord
printf 'use ../components/Counter\nCounter\n' >src/pages/HomePage.cord
"$root/cordlang" check --json
port=4174
for target in react svelte vue; do
  "$root/cordlang" run "$target" --check
  python3 -m http.server "$port" -b 127.0.0.1 -d "dist/$target/dist" >"$tmp/$target.log" 2>&1 &
  pids+=("$!")
  port=$((port+1))
done
"$root/cordlang" run --no-open &
pids+=("$!")
python3 - <<'PY'
import socket, time
for port in range(4173,4177):
    for attempt in range(50):
        try:
            with socket.create_connection(('127.0.0.1',port), timeout=1):
                break
        except OSError:
            time.sleep(.1)
    else:
        raise SystemExit(f'Port {port} did not become ready')
PY
python3 "$root/tests/counter_browser.py" http://127.0.0.1:{4173,4174,4175,4176}

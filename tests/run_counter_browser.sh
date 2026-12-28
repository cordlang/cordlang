#!/usr/bin/env bash
# From the repository root after make. Requires Node/npm, Python + Playwright.
set -eu
root="$(cd "$(dirname "$0")/.." && pwd)"
cd "$root"
tmp=$(mktemp -d "$root/.tmp-counter.XXXXXX")
pids=()
cleanup() {
  for pid in "${pids[@]}"; do kill "$pid" 2>/dev/null || true; done
  for pid in "${pids[@]}"; do wait "$pid" 2>/dev/null || true; done
  rm -rf "$tmp"
}
trap cleanup EXIT
trap 'exit 1' INT TERM
python3 - "${1:-counter}" <<'PY'
import socket, sys
for port in range(4173, 4178 if sys.argv[1] == "catalog" else 4177):
    with socket.socket() as sock:
        sock.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        sock.bind(('127.0.0.1', port))
PY
"$root/cordlang" init "$tmp/site" --template counter
cd "$tmp/site"
case "${1:-counter}" in
catalog)
  cp "$root/tests/regression/catalog-branches/input.cord" src/components/Catalog.cord
  printf 'use ../components/Catalog\nCatalog\n' >src/pages/HomePage.cord
  mkdir -p public/api
  cp "$root/tests/regression/catalog-branches/products.json" public/api/
  ;;
counter)
  cp "$root/bench/compare/cases/counter/app.cord" src/components/Counter.cord
  printf 'use ../components/Counter\nCounter\n' >src/pages/HomePage.cord
  ;;
*) echo "Usage: bash tests/run_counter_browser.sh [counter|catalog]" >&2; exit 2 ;;
esac
"$root/cordlang" check --json
if [[ ${1:-counter} == catalog ]]; then
  last=4177
else
  last=4176
fi
port=4174
for target in react svelte vue; do
  "$root/cordlang" run "$target" --check
  python3 -m http.server "$port" -b 127.0.0.1 -d "dist/$target/dist" >"$tmp/$target.log" 2>&1 &
  pids+=("$!")
  port=$((port+1))
done
"$root/cordlang" run --no-open &
pids+=("$!")
if [[ $last == 4177 ]]; then
  # Compile the hand-written comparison against the same Vite app and API data.
  cp "$root/bench/compare/Catalog.jsx" dist/react/src/components/Catalog.jsx
  (cd dist/react && npm run build -- --outDir reference)
  python3 -m http.server 4177 -b 127.0.0.1 -d dist/react/reference >"$tmp/reference.log" 2>&1 &
  pids+=("$!")
fi
python3 - "$last" <<'PY'
import socket, sys, time
for port in range(4173,int(sys.argv[1])+1):
    for attempt in range(50):
        try:
            with socket.create_connection(('127.0.0.1',port), timeout=1):
                break
        except OSError:
            time.sleep(.1)
    else:
        raise SystemExit(f'Port {port} did not become ready')
PY
urls=(http://127.0.0.1:{4173,4174,4175,4176})
if [[ $last == 4177 ]]; then urls+=(http://127.0.0.1:4177); fi
python3 "$root/tests/${1:-counter}_browser.py" "${urls[@]}"

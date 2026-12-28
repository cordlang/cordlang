// Read-only single-component optimizer. Never replace a source on disk.
const fs = require('node:fs');
const path = require('node:path');
const os = require('node:os');
const { execFileSync } = require('node:child_process');
const assert = require('node:assert/strict');
const root = path.resolve(__dirname, '../..');
const cli = path.join(root, process.platform === 'win32' ? 'cordlang.exe' : 'cordlang');
const encodings = ['o200k_base', 'cl100k_base'].map(name => ({
  name, encode: require('gpt-tokenizer/encoding/' + name).encode
}));
const read = file => fs.readFileSync(file, 'utf8').replace(/\r\n/g, '\n');
const directives = require('./directives.cjs');
const shorten = source => directives(source).replace(
  /^([ \t]*[A-Za-z_]\w*)[ \t]+"#\{([A-Za-z_]\w*(?:\.[A-Za-z_]\w*)*)\}"(?=[ \t]|$)/gm,
  '$1=$2'
);

function verify(original, compact) {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), 'cord-compare-'));
  try {
    const file = path.join(dir, 'app.cord');
    function outputs(source) {
      fs.writeFileSync(file, source);
      const run = (...args) => execFileSync(cli, args, { cwd: dir, encoding: 'utf8' });
      run('check', file);
      return ['esm', 'react', 'svelte', 'vue'].map(target => {
        const output = run('compile', file, '--backend', target);
        assert(output.trim(), 'Empty output for ' + target);
        return output;
      });
    }
    assert.deepEqual(outputs(compact), outputs(original), 'Generated code differs');
  } finally {
    fs.rmSync(dir, { recursive: true, force: true });
  }
}

if (process.argv[2]) {
  const source = read(process.argv[2]);
  const expand = process.argv[3] === '--expand-ui';
  const candidate = expand ? directives(source, true) : shorten(source);
  verify(source, candidate);
  const improves = encodings.every(({ encode }) => encode(candidate).length <= encode(source).length);
  process.stdout.write(expand || improves ? candidate : source);
} else {
  const fixtures = [
    ['counter', 'cases/counter/app.cord', 'cases/counter/Counter.jsx', 'cases/counter/Counter.svelte'],
    ['list_if', 'cases/list_if/app.cord', 'cases/list_if/ListIf.jsx', 'cases/list_if/ListIf.svelte'],
    ['catalog', '../../tests/regression/catalog-branches/input.cord', 'Catalog.jsx']
  ];
  console.log('case,encoding,original,compact,saved_pct,jsx,svelte');
  for (const [name, file, jsx, svelte] of fixtures) {
    const load = f => read(path.join(__dirname, f));
    const source = load(file);
    const original = name === 'catalog'
      ? source.replace(/^([ \t]*\w+)=([\w.]+)/gm, '$1 "#{$2}"') : source;
    const compact = shorten(original);
    if (name === 'catalog') assert.equal(compact, source);
    assert.notEqual(compact, original);
    verify(original, compact);
    for (const { name: encoding, encode } of encodings) {
      const count = s => encode(s).length;
      const a = count(original), b = count(compact);
      assert(b < a);
      console.log([name, encoding, a, b, (100 * (1 - b / a)).toFixed(1),
        count(load(jsx)), svelte ? count(load(svelte)) : ''].join(','));
    }
  }
}

if (!process.argv[2]) {
  const context = (...flags) => execFileSync(cli, ['ai', 'context', ...flags],
    { cwd: root, encoding: 'utf8' }).replace(/\r\n/g, '\n');
  const full = context(), mini = context('--mini');
  const example = mini.split('```cord\n')[1].split('```')[0];
  verify(example.replace('h2=label', 'h2 "#{label}"'), example);
  for (const { name, encode } of encodings) {
    const a = encode(full).length, b = encode(mini).length;
    assert(b < a);
    console.log(['context', name, a, b, (100 * (1 - b / a)).toFixed(1), '', ''].join(','));
  }
}

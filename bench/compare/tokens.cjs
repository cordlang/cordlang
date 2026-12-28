// Run from the repository root with gpt-tokenizer@3.4.0 installed.
const fs = require('node:fs');
const path = require('node:path');
const dir = path.join(__dirname, 'cases', 'counter');
const files = ['app.cord', 'Counter.jsx', 'Counter.svelte'];
const sources = files.map(name => fs.readFileSync(path.join(dir, name), 'utf8').replace(/\r\n/g, '\n'));
console.log('encoding,cord,jsx,svelte,reduction_vs_jsx_pct,reduction_vs_svelte_pct');
for (const name of ['cl100k_base', 'o200k_base']) {
  const { encode } = require('gpt-tokenizer/encoding/' + name);
  const [cord, jsx, svelte] = sources.map(source => encode(source).length);
  const reduction = n => (100 * (1 - cord / n)).toFixed(1);
  console.log([name, cord, jsx, svelte, reduction(jsx), reduction(svelte)].join(','));
}

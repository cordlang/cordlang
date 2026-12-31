// Offline, per-file authored-source counts. Only this run's functional oracle gates comparisons.
'use strict';
const fs = require('node:fs');
const path = require('node:path');
const {createHash} = require('node:crypto');
const {execFileSync} = require('node:child_process');
const {TextDecoder} = require('node:util');

const ROOT = path.resolve(__dirname, '../..');
const MANIFEST = 'bench/compare/cases.json';
const ENCODINGS = ['cl100k_base', 'o200k_base'];
const IDS = ['cord-esm','cord-react','cord-svelte','cord-vue','manual-react','manual-svelte','manual-vue'];
const STAGES = ['check','ir','emit','build','launch','interaction'];
const utf8 = new TextDecoder('utf-8', {fatal:true, ignoreBOM:true});
const demand = (condition, message) => { if (!condition) throw new Error(message); };
const isObject = x => x !== null && typeof x === 'object' && !Array.isArray(x);
const isText = x => typeof x === 'string' && x.trim().length > 0;
const sameSet = (actual, expected) => actual.length === expected.length &&
  new Set(actual).size === expected.length && actual.every(x => expected.includes(x));
const normalize = bytes => utf8.decode(bytes).replace(/\r\n/g, '\n');
const digest = data => createHash('sha256').update(data).digest('hex');
const csv = values => values.map(value => {
  const s = String(value);
  return /[",\r\n]/.test(s) ? '"' + s.replace(/"/g, '""') + '"' : s;
}).join(',');
function relativeSource(name) {
  demand(isText(name) && !/[\\:\x00-\x1f\x7f]/.test(name) &&
    name.split('/').every(x => x && x !== '.' && x !== '..'), 'Invalid source path: ' + name);
  return name;
}

function inputs(root) {
  const git = (...args) => execFileSync('git', args, {cwd:root});
  const head = () => git('rev-parse','--verify','HEAD').toString().trim();
  const commit = head();
  demand(/^[0-9a-f]{40}$/.test(commit) &&
    fs.realpathSync(git('rev-parse','--show-toplevel').toString().trim()) === root, 'Invalid repository root/commit');
  function clean() {
    demand(head() === commit && !git('status','--porcelain=v1','--untracked-files=all').length,
      'Expected clean, unchanged checkout (including staged, unstaged and untracked paths)');
    // Porcelain omits edits to flagged paths, including harnesses outside the source manifest.
    const entries = git('ls-files','-v','-z').toString('utf8').split('\0');
    demand(entries.every(entry=>!entry || entry.startsWith('H ')),
      'Expected clean index without assume-unchanged or skip-worktree flags');
  }
  clean();
  const tree = new Map(git('ls-tree','-rz',commit).toString('utf8').split('\0').filter(Boolean).map(entry => {
    const i = entry.indexOf('\t');
    return [entry.slice(i+1), entry.slice(0,i).split(' ')];
  }));
  function read(name) {
    const file = path.join(root, relativeSource(name));
    const entry = tree.get(name);
    demand(entry && ['100644','100755'].includes(entry[0]) && entry[1] === 'blob',
      'Not a tracked regular file: ' + name);
    demand(fs.realpathSync(file) === file && fs.statSync(file).isFile(), 'Symlink/non-file input: ' + name);
    const normalized = normalize(fs.readFileSync(file));
    // Independently verify the normalized bytes of each measured file against the pinned tree.
    demand(normalized === normalize(git('cat-file','blob',entry[2])), 'Input differs from HEAD: ' + name);
    return normalized;
  }
  return {commit,read,clean};
}

function validateManifest(manifest) {
  demand(isObject(manifest) && manifest.schema === 1 && Array.isArray(manifest.cases) &&
    sameSet(manifest.cases.map(c=>c.id), ['counter','list_if','catalog','loma']), 'Invalid manifest cases/schema');
  for (const c of manifest.cases) {
    const gated = c.id === 'list_if';
    const project = gated || c.id === 'loma';
    demand(c.split === 'development' && /^[a-z][a-z0-9_]*$/.test(c.family) && isText(c.family) &&
      c.oracle === (gated ? 'list_if.selection' : null), 'Invalid case metadata: ' + c.id);
    demand(Array.isArray(c.scopes) && sameSet(c.scopes,project ? ['component','project'] : ['component']) &&
      (project ? c.project_view === (gated ? 'authored_fixture' : 'authored_ui_and_shared_assets') :
        c.project_view === undefined), 'Invalid source scopes: ' + c.id);
    demand(Array.isArray(c.shared) && c.shared.length === (gated ? 1 : c.id === 'loma' ? 2 : 0),
      'Invalid shared inputs: ' + c.id);
    const expected = gated ? IDS : c.id === 'counter' ?
      ['cord-react','cord-svelte','manual-react','manual-svelte'] : ['cord-react','manual-react'];
    demand(Array.isArray(c.implementations) && sameSet(c.implementations.map(i=>i.id),expected),
      'Invalid implementation IDs: ' + c.id);
    for (const i of c.implementations) {
      const target = i.id.split('-')[1];
      const ref = i.id.startsWith('cord-') && target !== 'esm' ? 'manual-'+target : null;
      demand(i.target === target && i.reference === ref, 'Wrong target/reference: ' + i.id);
      demand(Array.isArray(i.component) && i.component.length > 0 &&
        (gated ? Array.isArray(i.host) && i.host.length === 1 : i.host === undefined), 'Missing component/host: ' + i.id);
      const all = [...i.component,...(i.host || []),...c.shared];
      all.forEach(relativeSource);
      demand(new Set(all).size === all.length, 'Duplicate file in scope: ' + c.id + '/' + i.id);
    }
  }
}

function evidence(data, commit) {
  demand(isObject(data) && data.schema === 1 && data.case === 'list_if.selection' &&
    data.commit === commit && isObject(data.metadata), 'Behavior schema/case/commit/metadata mismatch');
  demand(Array.isArray(data.variants) && sameSet(data.variants.map(v=>v.id),IDS), 'Missing, extra or duplicate variant IDs');
  for (const v of data.variants) {
    demand(STAGES.includes(v.stage) && ['pass','fail','not_run'].includes(v.status) &&
      (v.target === undefined || v.target === v.id.split('-')[1]) &&
      (v.status === 'pass' ? v.stage === 'interaction' && (isText(v.reason) || v.reason === null) : isText(v.reason)),
      'Invalid stage/status/target/reason: ' + v.id);
  }
  const m = data.mutation;
  demand(isObject(m) && m.id === 'mutant-react-first-id' && STAGES.includes(m.stage) && isText(m.reason) &&
    ['detected','fail','not_run'].includes(m.status) &&
    (m.target === undefined || m.target === 'react') && Object.hasOwn(m,'expected') && Object.hasOwn(m,'actual'),
    'Invalid mutation evidence');
  if (m.status === 'detected') demand(m.stage === 'interaction' && m.reason === 'SELECT_SECOND_ID' &&
    m.expected === 'row-42' && m.actual === 'row-17', 'Invalid detection: expected specific second-ID mismatch');
  return m.status === 'detected' && data.variants.every(v => v.status === 'pass');
}

function tokenizer() {
  const pkgPath = require.resolve('gpt-tokenizer/package.json');
  const pkg = JSON.parse(fs.readFileSync(pkgPath,'utf8'));
  demand(pkg.name === 'gpt-tokenizer' && pkg.version === '3.4.0', 'Require installed gpt-tokenizer@3.4.0');
  const encoders = {};
  for (const name of ENCODINGS) {
    const file = fs.realpathSync(require.resolve('gpt-tokenizer/encoding/' + name));
    demand(inside(fs.realpathSync(path.dirname(pkgPath)),file), 'Mismatched tokenizer module');
    encoders[name] = require(file).encode;
    demand(typeof encoders[name] === 'function', 'Missing encoding ' + name);
  }
  return {name:pkg.name,version:pkg.version,encoders};
}

const COLUMNS = ['commit','case','family','split','implementation','target','scope','view','path','bytes','sha256',
  'tokenizer','version','encoding','tokens','status','evidence'];
function compare(source, ref, qualified) {
  const reason = ref === null ? 'no_reference' : !qualified ? 'not_verified' : ref === 0 ? 'zero_reference' : null;
  return {savings_percent:reason ? null : 100 * (1 - source / ref),reason};
}

function corpusEvidence(data, sha) {
  const urls = n => Array.from({length:n}, (_,i) => 'http://127.0.0.1:' + (4173+i));
  const required = {counter:urls(6), catalog:urls(5),
    loma:['esm','react','svelte','vue','manual'].flatMap(t => [1280,768,390].map(w => t+' '+w))};
  demand(data.schema === 1 && data.commit === sha && isObject(data.cases) &&
    sameSet(Object.keys(data.cases),Object.keys(required)), 'Wrong corpus revision or cases');
  for (const [key,expected] of Object.entries(required))
    demand(Array.isArray(data.cases[key]) && sameSet(data.cases[key],expected), 'Missing interaction: '+key);
  return new Set(Object.keys(required));
}

function report(input, manifest, healthy, tok, corpus = new Set()) {
  const lines = [csv(COLUMNS)], totals = [], comparisons = [], cache = new Map(), case_statuses = {};
  function file(p) {
    if (!cache.has(p)) {
      const text = input.read(p);
      cache.set(p, {bytes:Buffer.byteLength(text),sha256:digest(text),
        tokens:Object.fromEntries(ENCODINGS.map(e=>[e,tok.encoders[e](text).length]))});
    }
    return cache.get(p);
  }
  for (const c of manifest.cases) {
    const verified = healthy && (c.id === 'list_if' || corpus.has(c.id));
    const status = verified ? 'pass' : 'not_verified';
    const kind = verified ? 'functional_only' : 'none';
    case_statuses[c.id] = status;
    for (const scope of c.scopes) for (const encoding of ENCODINGS) {
      const perImpl = new Map();
      const view = scope === 'component' ? 'authored_ui' : c.project_view;
      for (const i of c.implementations) {
        const files = scope === 'component' ? i.component : [...i.component,...(i.host || []),...c.shared];
        let bytes=0, tokens=0;
        for (const p of files) {
          const f = file(p);
          bytes += f.bytes;
          tokens += f.tokens[encoding];
          lines.push(csv([input.commit,c.id,c.family,c.split,i.id,i.target,scope,view,p,f.bytes,f.sha256,
            tok.name,tok.version,encoding,f.tokens[encoding],status,kind]));
        }
        perImpl.set(i.id,tokens);
        totals.push({case:c.id,implementation:i.id,target:i.target,scope,view,encoding,bytes,tokens,status,evidence:kind});
      }
      if (c.id === 'list_if' || corpus.has(c.id)) for (const i of c.implementations.filter(i=>i.id.startsWith('cord-'))) {
        const source = perImpl.get(i.id), ref = i.reference === null ? null : perImpl.get(i.reference);
        comparisons.push({case:c.id,scope,view,encoding,implementation:i.id,reference:i.reference,
          source_tokens:source,reference_tokens:ref,...compare(source,ref,verified),evidence:kind});
      }
    }
  }
  return {csv:lines.join('\n')+'\n', summary:{schema:1,commit:input.commit,case_statuses,
    tokenizer:{name:tok.name,version:tok.version},totals,comparisons}};
}

function inside(parent, child) {
  const rel = path.relative(parent,child);
  return rel === '' || (!path.isAbsolute(rel) && rel !== '..' && !rel.startsWith('..' + path.sep));
}
function destination(root, behavior, requested) {
  const out = path.resolve(requested);
  const canonical = path.join(fs.realpathSync(path.dirname(out)), path.basename(out));
  demand(canonical === out, 'Output path must not traverse a symlink');
  const behaviorDir = path.dirname(behavior);
  demand(!inside(root,out) && !inside(out,root) && !inside(behaviorDir,out) && !inside(out,behaviorDir),
    'Output must be external and separate from behavior');
  if (fs.existsSync(out)) {
    demand(fs.lstatSync(out).isDirectory() && !fs.readdirSync(out).length, 'Output must be a new or empty directory');
  }
  return out;
}
function main(args) {
  if (args.length === 1 && args[0] === '--help') {
    console.log('Usage: node bench/compare/source-report.cjs --behavior RUN/behavior/behavior.json --out RUN/source');
    return 0;
  }
  const options = {};
  for (let i=0; i<args.length; i+=2) {
    const key=args[i];
    demand(['--behavior','--out','--corpus'].includes(key) && !Object.hasOwn(options,key) && isText(args[i+1]), 'Invalid arguments (see --help)');
    options[key] = args[i+1];
  }
  demand(options['--behavior'] && options['--out'], 'Missing --behavior or --out');
  const root = fs.realpathSync(ROOT), behavior = fs.realpathSync(options['--behavior']);
  demand(!inside(root,behavior) && fs.statSync(behavior).isFile(), 'Behavior must be an external regular file');
  const out = destination(root,behavior,options['--out']);
  const input = inputs(root);
  const manifest = JSON.parse(input.read(MANIFEST));
  validateManifest(manifest);
  const healthy = evidence(JSON.parse(normalize(fs.readFileSync(behavior))),input.commit);
  const corpus = options['--corpus'] ?
    corpusEvidence(JSON.parse(normalize(fs.readFileSync(options['--corpus']))),input.commit) : new Set();
  const result = report(input,manifest,healthy,tokenizer(),corpus);
  input.clean();
  // Never truncate existing evidence; roll back only files created by this invocation.
  if (!fs.existsSync(out)) fs.mkdirSync(out);
  demand(fs.lstatSync(out).isDirectory() && !fs.readdirSync(out).length, 'Output changed or is nonempty');
  const created = [];
  try {
    for (const [name,data] of [['source.csv',result.csv],['source-summary.json',JSON.stringify(result.summary,null,2)+'\n']]) {
      const dest = path.join(out,name), fd = fs.openSync(dest,'wx');
      created.push(dest);
      try { fs.writeFileSync(fd,data); } finally { fs.closeSync(fd); }
    }
  } catch (error) { for (const file of created) fs.unlinkSync(file); throw error; }
  if (!healthy) console.error('Behavior not verified; source counts are diagnostic only.');
  return healthy ? 0 : 1;
}

module.exports = {normalize,csv,relativeSource,validateManifest,evidence,compare,tokenizer,main};
if (require.main === module) {
  try { process.exitCode = main(process.argv.slice(2)); }
  catch (error) { console.error('source-report: ' + error.message); process.exitCode = 1; }
}

// Unit + end-to-end reporter tests. All browser records here are synthetic test inputs.
'use strict';
const assert = require('node:assert/strict');
const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');
const {execFileSync,spawnSync} = require('node:child_process');
const {createHash} = require('node:crypto');
const {normalize,csv,relativeSource,validateManifest,evidence,compare,tokenizer} = require('../bench/compare/source-report.cjs');
const source = path.resolve(__dirname,'..'), script = 'bench/compare/source-report.cjs', manifestPath = 'bench/compare/cases.json';
const manifest = JSON.parse(fs.readFileSync(path.join(source,manifestPath),'utf8'));
const tok = tokenizer();  // Exercise the installed package, not a character-count substitute.
const positiveIds = ['cord-esm','cord-react','cord-svelte','cord-vue','manual-react','manual-svelte','manual-vue'];
const sample = sha => ({schema:1,commit:sha,case:'list_if.selection',metadata:{purpose:'unit_test_only'},
  variants:positiveIds.map(id=>({id,stage:'interaction',status:'pass',reason:'OK'})),
  mutation:{id:'mutant-react-first-id',status:'detected',stage:'interaction',reason:'SELECT_SECOND_ID',expected:'row-42',actual:'row-17'}});
validateManifest(manifest);
const sha = 'a'.repeat(40);
assert.equal(evidence(sample(sha),sha),true);
for (const change of [
  d=>d.variants.pop(), d=>d.variants.push({...d.variants[0]}), d=>d.variants[0].id='alien',
  d=>d.variants[0].stage='build', d=>d.variants[0].target='vue', d=>d.schema=2,
  d=>d.case='counter', d=>delete d.metadata, d=>d.commit='b'.repeat(40),
  d=>d.mutation.id='other', d=>d.mutation.stage='build', d=>d.mutation.reason='TIMEOUT',
  d=>d.mutation.actual='none', d=>d.mutation.expected='row-17', d=>delete d.mutation.expected
]) {
  const d=sample(sha); change(d); assert.throws(()=>evidence(d,sha));
}
const row = changes => {
  const d=sample(sha); Object.assign(d.variants[1],changes); return d;
};
assert.equal(evidence(row({status:'fail',stage:'build',reason:'compiler failed'}),sha),false);
assert.equal(evidence(row({status:'not_run',stage:'launch',reason:'unavailable'}),sha),false);
const survived = sample(sha);
Object.assign(survived.mutation,{status:'fail',reason:'MUTATION_SURVIVED',expected:null,actual:null});
assert.equal(evidence(survived,sha),false);
for (const change of [
  m=>m.cases.pop(), m=>m.cases[0].implementations.pop(), m=>m.cases[1].implementations[3].target='react',
  m=>m.cases[1].implementations[1].reference='manual-vue', m=>m.cases[0].split='holdout',
  m=>m.cases[1].shared[0]=m.cases[1].implementations[0].host[0],
  m=>m.cases[3].implementations[0].component.push(m.cases[3].implementations[0].component[0]),
  m=>m.cases[0].implementations[0].component[0]='../outside'
]) {
  const copy=structuredClone(manifest); change(copy); assert.throws(()=>validateManifest(copy));
}
for (const p of ['/outside','a/../b','x//y','a\\b','C:/foo','./bad','x\0y','']) assert.throws(()=>relativeSource(p));
assert.equal(normalize(Buffer.from('sí\r\n💛\r\n')),'sí\n💛\n');
assert.equal(normalize(Buffer.from('x\r\ny')),'x\ny');
assert.equal(normalize(Buffer.from('\ufeffx\r')),'\ufeffx\r');
assert.throws(()=>normalize(Buffer.from([0xf0,0x28,0x8c,0x28])));
assert.equal(csv(['a,b','x"y','x\nz',3]),'"a,b","x""y","x\nz",3');
assert.deepEqual(compare(6,4,true),{savings_percent:-50,reason:null});
assert.deepEqual(compare(6,0,true),{savings_percent:null,reason:'zero_reference'});
assert.deepEqual(compare(6,null,true),{savings_percent:null,reason:'no_reference'});
assert.deepEqual(compare(2,4,false),{savings_percent:null,reason:'not_verified'});

const temp=fs.mkdtempSync(path.join(os.tmpdir(),'cord-source-report-'));
try {
  const root=path.join(temp,'fixture'), run=path.join(temp,'run');
  const behavior=path.join(run,'behavior','behavior.json');
  fs.mkdirSync(root); fs.mkdirSync(path.dirname(behavior),{recursive:true});
  function write(p,data) {fs.mkdirSync(path.dirname(p),{recursive:true}); fs.writeFileSync(p,data);}
  function git(...args) {return execFileSync('git',args,{cwd:root,encoding:'utf8',stdio:['ignore','pipe','pipe']}).trim();}
  git('init','-q'); git('config','core.autocrlf','false'); git('config','user.name','Reporter test');
  git('config','user.email','source-report@example.invalid');
  write(path.join(root,'.gitignore'),'node_modules/\n');
  for (const name of [script,manifestPath]) write(path.join(root,name),fs.readFileSync(path.join(source,name)));
  const list=manifest.cases.find(c=>c.id==='list_if');
  for (const c of manifest.cases) for (const i of c.implementations) {
    for (const p of [...i.component,...(i.host||[]),...c.shared]) write(path.join(root,p),'measure: '+p+'\n');
  }
  // The behavior harness affects the candidate, but is not one of the counted sources.
  const harness='tests/list_if_browser.py';
  assert.ok(!manifest.cases.some(c=>c.shared.includes(harness) || c.implementations.some(i=>
    [...i.component,...(i.host||[])].includes(harness))));
  write(path.join(root,harness),'# synthetic behavior harness\n');
  const child=list.implementations.find(i=>i.id==='cord-esm').component[0];
  const cordHost=list.implementations.find(i=>i.id==='cord-esm').host[0];
  const manual=list.implementations.find(i=>i.id==='manual-react').component[0];
  write(path.join(root,child),'hel'); write(path.join(root,cordHost),'lo');
  write(path.join(root,list.shared[0]),'é\r\n💛\r\n'); write(path.join(root,manual),'');
  function snapshot() { git('add','--all'); git('commit','-qm','synthetic reporter fixture'); return git('rev-parse','HEAD'); }
  let commit=snapshot();
  const record = (d=sample(commit)) => write(behavior,JSON.stringify(d));
  record();
  const modules=path.dirname(path.dirname(require.resolve('gpt-tokenizer/package.json')));
  function call(out,extraEnv={}) {
    const proc=spawnSync(process.execPath,[path.join(root,script),'--behavior',behavior,'--out',out],
      {cwd:temp,encoding:'utf8',env:{...process.env,NODE_PATH:modules,...extraEnv},timeout:60000});
    assert.ifError(proc.error); return proc;
  }
  function blocked(out,pattern) {
    const proc=call(out); assert.notEqual(proc.status,0); assert.match(proc.stderr,pattern);
  }
  const dest=name=>path.join(run,name);
  function succeed(name) {
    const out=dest(name), r=call(out); assert.equal(r.status,0,r.stderr);
    return JSON.parse(fs.readFileSync(path.join(out,'source-summary.json'),'utf8'));
  }
  const result=succeed('source');
  assert.equal(result.commit,commit);
  assert.deepEqual(result.case_statuses,{counter:'not_verified',list_if:'pass',catalog:'not_verified',loma:'not_verified'});
  assert.deepEqual(result.tokenizer,{name:'gpt-tokenizer',version:'3.4.0'});
  assert.equal(result.comparisons.length,16);
  assert.equal(result.comparisons.filter(x=>x.reason==='zero_reference').length,2);
  assert.equal(result.comparisons.filter(x=>x.reason==='no_reference').length,4);
  assert.ok(result.totals.filter(x=>x.case!=='list_if').every(x=>x.status==='not_verified'));
  assert.ok(!result.totals.some(x=>['counter','catalog'].includes(x.case) && x.scope==='project'));
  for (const encoding of Object.keys(tok.encoders)) {
    const count=s=>tok.encoders[encoding](s).length;
    assert.ok(count('hel')+count('lo')>count('hello'));
    const lookup=(id,scope)=>result.totals.find(x=>x.case==='list_if' && x.implementation===id && x.scope===scope && x.encoding===encoding);
    assert.equal(lookup('cord-esm','project').tokens,count('hel')+count('lo')+count('é\n💛\n'));
    for (const i of list.implementations) {
      const host=normalize(fs.readFileSync(path.join(root,i.host[0])));
      assert.equal(lookup(i.id,'project').tokens-lookup(i.id,'component').tokens,count(host)+count('é\n💛\n'));
    }
  }
  const data = fs.readFileSync(path.join(dest('source'),'source.csv'),'utf8');
  assert.ok(data.includes(createHash('sha256').update('é\n💛\n').digest('hex')));
  fs.mkdirSync(dest('repeat')); succeed('repeat');
  for (const file of ['source.csv','source-summary.json']) assert.deepEqual(
    fs.readFileSync(path.join(dest('source'),file)),fs.readFileSync(path.join(dest('repeat'),file)));
  blocked(dest('source'),/new or empty/);  // Nonempty destinations are immutable; never reuse them for a run.
  blocked(path.dirname(behavior),/separate/);
  blocked(path.join(root,'out'),/external/);

  const red=sample(commit); Object.assign(red.variants[0],{status:'fail',stage:'build',reason:'build failure'});
  record(red); blocked(dest('red'),/diagnostic/);
  const diagnostics=JSON.parse(fs.readFileSync(path.join(dest('red'),'source-summary.json')));
  assert.ok(diagnostics.comparisons.every(x=>x.savings_percent===null));
  assert.ok(diagnostics.totals.every(x=>x.status==='not_verified'));
  record(sample('b'.repeat(40))); blocked(dest('stale'),/mismatch/); assert.ok(!fs.existsSync(dest('stale')));
  record();
  write(path.join(root,manual),'edited'); blocked(dest('dirty-unstaged'),/clean/);
  git('add',manual); blocked(dest('dirty-staged'),/clean/); git('restore','--staged','--',manual); git('restore','--',manual);
  const debris=path.join(root,'new-source'); write(debris,'untracked'); blocked(dest('dirty-untracked'),/clean/); fs.unlinkSync(debris);
  for (const flag of ['assume-unchanged','skip-worktree']) {
    git('update-index','--'+flag,'--',harness);
    // Reject the flag itself, not just a mismatch found while reading manifest sources.
    for (const state of ['unchanged','edited']) {
      if (state==='edited') write(path.join(root,harness),'# concealed edit\n');
      assert.equal(git('status','--porcelain=v1','--untracked-files=all'),'');
      const out=dest(flag+'-'+state);
      blocked(out,/assume-unchanged.*skip-worktree/); assert.ok(!fs.existsSync(out));
    }
    git('update-index','--no-'+flag,'--',harness); git('restore','--',harness);
  }
  const fake=path.join(root,'node_modules/gpt-tokenizer/package.json');
  write(fake,JSON.stringify({name:'gpt-tokenizer',version:'3.4.1'}));
  blocked(dest('wrong-tokenizer'),/3.4.0/); fs.rmSync(path.join(root,'node_modules'),{recursive:true});
  write(path.join(root,manual),'x'); write(path.join(root,child),'one two three four'); commit=snapshot(); record();
  const normal=succeed('all-ratios');
  const numeric=normal.comparisons.filter(x=>typeof x.savings_percent==='number');
  assert.equal(numeric.length,12);
  assert.ok(numeric.some(x=>x.savings_percent<0));
  assert.equal(new Set(numeric.map(x=>[x.scope,x.encoding,x.implementation,x.reference].join('/'))).size,12);
  assert.ok(numeric.every(x=>x.case==='list_if' && x.evidence==='functional_only'));
  write(path.join(root,manual),Buffer.from([0xc1,0xbf]));
  commit=snapshot(); record(); blocked(dest('invalid-utf8'),/utf-8/i);
  if (process.platform!=='win32') {
    fs.unlinkSync(path.join(root,manual)); fs.symlinkSync(behavior,path.join(root,manual));
    commit=snapshot(); record(); blocked(dest('symlink-input'),/tracked regular file/);
    const link=dest('symlink-out'); fs.symlinkSync(dest('repeat'),link);
    blocked(link,/empty directory/);
  }
  console.log('source_report: passed (unit + clean synthetic git checkout; no browser claims)');
} finally { fs.rmSync(temp,{recursive:true,force:true}); }

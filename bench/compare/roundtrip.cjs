// 100 files of 20 canonical rewrites. Keep the source path fixed for each pair.
const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');
const assert = require('node:assert/strict');
const {execFileSync} = require('node:child_process');
const rewrite = require('./directives.cjs');
const cli = path.resolve(__dirname,'../..',process.platform==='win32'?'cordlang.exe':'cordlang');
const cwd = fs.mkdtempSync(path.join(os.tmpdir(),'cord-roundtrip-'));
function outputs(source) {
  fs.writeFileSync(path.join(cwd,'input.cord'),source);
  const run = (...args) => execFileSync(cli,args,{cwd,encoding:'utf8'});
  run('check','input.cord');
  return ['esm','react','svelte','vue'].map(t=>run('compile','input.cord','--backend',t));
}
try {
  const grouped = `def Profile
  state name="",mail="",qty=0
  fetch rows="/rows.json"
  form
    @fields required name "Name" mail:email "Email"
    @feedback rows "Loading" "Error"
    @counted qty "Add" @click=setQty(qty+1)
`;
  const expanded = rewrite(grouped,true);
  assert.equal(rewrite(expanded),grouped);
  assert.deepEqual(outputs(expanded),outputs(grouped));
  assert.equal(rewrite('    Coffee bean=bean bag=bag'),'    Coffee :bean :bag');
  for (let i=0;i<100;i++) {
    const rows = ['def Sample'+i,'  state mail="",bad=0','  form'];
    for (let j=0;j<5;j++) {
      const n = i*5+j;
      rows.push('    section.box'+n,'      @field mail "Correo '+n+'"'+(n%2?' email':'')+(n%3?' required':''),
                '      @status bad "Estado '+n+'"','      @alert bad "Aviso '+n+'"');
    }
    const compact = rows.join('\n')+'\n';
    const full = rewrite(compact,true);
    assert.equal(rewrite(full),compact);
    assert.equal(rewrite(compact),compact);
    assert.deepEqual(outputs(full),outputs(compact));
  }
  console.log('PASS 2000 rewrites across 100 files and four emitters');
} finally {
  fs.rmSync(cwd,{recursive:true,force:true});
}

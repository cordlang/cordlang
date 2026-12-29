// Sum input and output separately, per request. No model or network is involved.
const {execFileSync} = require('node:child_process');
const path = require('node:path');
const raw = execFileSync(process.env.PYTHON || (process.platform==='win32'?'python':'python3'),
  ['-B',path.join(__dirname,'patches.py')], {encoding:'utf8'});
const cases = raw.trim().split('\n').map(line=>JSON.parse(line));
if (cases.length!==20) throw Error('Expected twenty validated patch pairs');
for(const name of ['o200k_base','cl100k_base']) {
  const {encode} = require('gpt-tokenizer/encoding/'+name);
  const sum = key=>cases.reduce((n,row)=>n+encode(row[key].replace(/\r\n/g,'\n')).length,0);
  const full = sum('full_input')+sum('full_output');
  const focused = sum('focused_input')+sum('focused_output');
  console.log(JSON.stringify({name,cases:cases.length,full,focused,fullOutput:sum('full_output'),
    localPatch:sum('diff'),reply:sum('focused_output'),idealSavingsPct:+(100*(1-focused/full)).toFixed(1)}));
}

// Count each authored UTF-8 file separately with LF endings, including final LF.
const fs = require('node:fs');
const path = require('node:path');
const {execFileSync} = require('node:child_process');
const root = path.resolve(__dirname,'../..');
const cli = path.join(root,process.platform === 'win32' ? 'cordlang.exe' : 'cordlang');
const cord = ['cord/src/app.cord','cord/src/pages/Shop.cord','cord/src/components/Coffee.cord'];
const shared = ['cord/public/site.css','cord/public/beans.json'];
const react = ['react/App.jsx'];
const mini = execFileSync(cli,['ai','context','--mini'],{cwd:root,encoding:'utf8'});
for (const name of ['o200k_base','cl100k_base']) {
  const {encode} = require('gpt-tokenizer/encoding/'+name);
  const count = text => encode(text.replace(/\r\n/g,'\n')).length;
  const sum = files => files.reduce((n,f)=>n+count(fs.readFileSync(path.join(__dirname,f),'utf8')),0);
  const app=sum(cord), reference=sum(react), common=sum(shared);
  const savings=(a,b)=>+(100*(1-a/b)).toFixed(1);
  console.log(JSON.stringify({name,cord:app,react:reference,reduction:savings(app,reference),
    css:sum(shared.slice(0,1)),json:sum(shared.slice(1)),cordTotal:app+common,
    reactTotal:reference+common,totalReduction:savings(app+common,reference+common),
    mini:count(mini),withMiniReduction:savings(app+common+count(mini),reference+common)}));
}

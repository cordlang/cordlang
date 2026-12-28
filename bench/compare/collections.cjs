// Canonical one-line rewrites. compact.cjs checks all backends before output.
const tag = '(div|article|section|main|grid|row|col)';
const cls = '([a-zA-Z_][a-zA-Z_0-9-]*)(?= |$)';
const long = new RegExp('^( *)'+tag+' class='+cls);
const short = new RegExp('^( *)'+tag+'\\.'+cls);
const id = '[A-Za-z_]\\w{0,62}';
const search = new RegExp('^( *)@search ('+id+') ('+id+') ('+id+') ((?:'+id+' )*'+id+')$');

function expand(line) {
  const match = search.exec(line);
  if (!match) return line.replace(short, '$1$2 class=$3');
  const [,pad,name,source,query,fields] = match;
  const local = query === 'b' ? 'row' : 'b';
  const body = fields.split(' ').map(field=>local+'.'+field).join('+" "+');
  return pad+'computed '+name+'=('+source+'||[]).filter('+local+'=>(""+'+body+
    ').toLowerCase().includes('+query+'.trim().toLowerCase()))';
}

function compact(line) {
  if (!line.includes('.filter(')) return line.replace(long, '$1$2.$3');
  const parts = /^( *)computed (\w+)=\((\w+)\|\|\[\]\)\.filter\((\w+)=>\(""\+(.+)\)\.toLowerCase\(\)\.includes\((\w+)\.trim\(\)\.toLowerCase\(\)\)\)$/.exec(line);
  if (!parts) return line;
  const [,pad,name,source,local,values,query] = parts;
  const fields = values.split('+" "+').map(x=>x.slice(local.length+1));
  const candidate = pad+'@search '+[name,source,query,...fields].join(' ');
  return expand(candidate) === line ? candidate : line;
}
module.exports = (source,reverse) => source.split('\n').map(reverse ? expand : compact).join('\n');

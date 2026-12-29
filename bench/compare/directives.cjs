const groups = require('./ui-groups.cjs');
// Only exact canonical pairs. Leave comments, custom attributes and siblings intact.
function rewrite(source, expand = false) {
  if (expand) source = source.split('\n').map(groups.expand).join('\n');
  const lines = source.split('\n');
  const out = [];
  for (let i = 0; i < lines.length; i++) {
    const line = lines[i];
    if (expand) {
      const field = /^( *)@field (\w+) ("[^"\\]+")( email)?( required)?$/.exec(line);
      const notice = /^( *)@(alert|status) (\w+) ("[^"\\]+")$/.exec(line);
      if (field) {
        const [, pad, name, label, email, required] = field;
        out.push(pad+'label '+label, pad+'  input '+(email?'email':'text')+' bind='+name+(required||''));
      } else if (notice) {
        const [, pad, role, condition, message] = notice;
        out.push(pad+'if '+condition, pad+'  p '+message+' role='+role);
      } else out.push(line);
      continue;
    }
    const pair = line+'\n'+(lines[i+1] || '');
    const field = /^( *)label ("[^"\\]+")\n\1  input (text|email) bind=([a-zA-Z_]\w*)( required)?$/.exec(pair);
    const notice = /^( *)if ([a-zA-Z_]\w*)\n\1  p ("[^"\\]+") role=(status|alert)$/.exec(pair);
    if (field || notice) {
      const indent = (field || notice)[1];
      let next = i+2;
      while (next < lines.length && !lines[next].trim()) next++;
      if (!(lines[next] || '').startsWith(indent+' ')) {
        if (field) out.push(indent+'@field '+field[4]+' '+field[2]+(field[3]==='email'?' email':'')+(field[5]||''));
        else out.push(indent+'@'+notice[4]+' '+notice[2]+' '+notice[3]);
        i++;
        continue;
      }
    }
    out.push(line);
  }
  return require('./collections.cjs')((expand ? out : groups.compact(out)).join('\n'), expand);
}
module.exports = rewrite;

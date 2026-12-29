// Only canonical unescaped labels and simple component arguments.
// compact.cjs still checks every backend before returning rewritten code.
const field = /^( *)@field ([A-Za-z_]\w*) ("[^"\\]+")( email)?( required)?$/;
const pending = /^( *)@status ([A-Za-z_]\w*)Loading ("[^"\\]+")$/;
const failure = /^( *)@alert ([A-Za-z_]\w*)Error ("[^"\\]+")$/;
const empty = /^( *)@status ([A-Za-z_]\w*) ("[^"\\]+")$/;

function props(line, expand) {
  if (!/^ *[A-Z]\w*(?: +(?:\w+=\w+|:[A-Za-z_]\w*))+$/.test(line)) return line;
  return expand ? line.replace(/ :([A-Za-z_]\w*)\b/g, ' $1=$1')
                : line.replace(/ ([A-Za-z_]\w*)=\1\b/g,' :$1');
}

function expand(line) {
  const fields = /^( *)@fields( required)?((?: [A-Za-z_]\w*(?::email)? "[^"\\]+")+)$/u.exec(line);
  if (fields) {
    const [,pad,required,list] = fields;
    return Array.from(list.matchAll(/ (\w+)(:email)? ("[^"\\]+")/g), ([,key,email,label]) =>
      pad+'@field '+key+' '+label+(email?' email':'')+(required||'')).join('\n');
  }
  const feedback = /^( *)@feedback (\w+) ("[^"\\]+") ("[^"\\]+")(?: (\w+) ("[^"\\]+"))?$/.exec(line);
  if (feedback) {
    const [,pad,key,load,error,condition,message] = feedback;
    return pad+'@status '+key+'Loading '+load+'\n'+pad+'@alert '+key+'Error '+error+
      (condition?'\n'+pad+'@status '+condition+' '+message:'');
  }
  const action = /^( *)@counted (\w+) "([^"\\]+)" (@click=.+)$/.exec(line);
  if (!action) return props(line,true);
  const [,pad,count,label,click] = action;
  return [pad+'if '+count,pad+'  btn "'+label+' (#{'+count+'})" variant=primary '+click,
          pad+'else',pad+'  btn "'+label+'" variant=outline '+click].join('\n');
}

function compact(lines) {
  const result = [];
  const fetches = new Set();
  for (let i=0; i<lines.length; ++i) {
    const line = lines[i];
    if (/^def\s/.test(line)) fetches.clear();
    const resource = /^  (?:fetch|load) (\w+)\s*=/.exec(line);
    if (resource) fetches.add(resource[1]);
    const f = field.exec(line);
    if (f && f[2]!=='required') {
      const seen = new Set();
      const group = [];
      for (let j=i; j<lines.length; ++j) {
        const g = field.exec(lines[j]);
        if (!g || g[1]!==f[1] || f[5]!==g[5] || seen.has(g[2])) break;
        seen.add(g[2]);
        group.push(g[2]+(g[4]?':email':'')+' '+g[3]);
      }
      if (group.length>1) {
        result.push(f[1]+'@fields'+(f[5]||'')+' '+group.join(' '));
        i+=group.length-1;
        continue;
      }
    }
    const load = pending.exec(line), error = failure.exec(lines[i+1]);
    if (load && error && fetches.has(load[2]) && load[1]===error[1] && load[2]===error[2]) {
      let combined=load[1]+'@feedback '+load[2]+' '+load[3]+' '+error[3];
      const last = empty.exec(lines[i+2]);
      if (last && load[1]===last[1]) {
        combined+=' '+last[2]+' '+last[3];
        i++;
      }
      result.push(combined);
      i++;
      continue;
    }
    const cond = /^( *)if (\w+)$/.exec(line);
    const btn = /^ +btn ("[^"\\]+") variant=outline (@click=[^ ]+)$/.exec(lines[i+3]);
    if (cond && btn) {
      const grouped=cond[1]+'@counted '+cond[2]+' '+btn[1]+' '+btn[2];
      if (expand(grouped)===lines.slice(i,i+4).join('\n') && !(lines[i+4]||'').startsWith(cond[1]+' ')) {
        result.push(grouped);
        i+=3;
        continue;
      }
    }
    result.push(props(line,false));
  }
  return result;
}

module.exports = {expand,compact};

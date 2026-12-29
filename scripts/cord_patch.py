"""Focus a Cord edit and turn a replacement or unified diff into a checked patch."""
import argparse
import json
from pathlib import Path
import re
import sys

from cord_diff import apply_exact, lines
from cord_edit import component, snapshot, validate_changes


def selection(files, name, line, count, slot=None):
    path, text, start, stop = component(files, name)
    rows = lines(text)
    if type(line) != int or type(count) != int or line < 1 or count < 1 or line+count-1 > len(rows):
        raise ValueError('Invalid source range')
    first = sum(map(len, rows[:line-1]))
    block = ''.join(rows[line-1:line-1+count])
    if first < start or first+len(block) > stop:
        raise ValueError('Selection crosses a component boundary')
    body = block.removesuffix('\n').removesuffix('\r')
    indent = re.match(r'[ \t]*',body)[0]
    if slot is not None:
        if count != 1 or not isinstance(slot,str) or not slot or body.count(slot) != 1:
            raise ValueError('Select one unique value on one line')
        left = first+body.index(slot)
        return path, text, left, left+len(slot), body.strip(), ''
    if not body.strip():
        raise ValueError('Empty selection')
    return path, text, first, first+len(body), body, indent


def focus(root, name, task, find=None, line=None, count=1, slot=None, context=0):
    rev, files = snapshot(root)
    path, text, start, stop = component(files,name)
    if find is not None:
        block = text[start:stop]
        if not find or '\n' in find or block.count(find) != 1:
            raise ValueError('Use a unique --find string or an exact --line')
        line = text.count('\n',0,start+block.index(find))+1
    path, text, left, right, body, indent = selection(files,name,line,count,slot)
    if not 0 <= context <= 10:
        raise ValueError('Context must be between 0 and 10 lines')
    ticket = dict(version=1, revision=rev, component=name, path=path.as_posix(),
                  line=line, count=count, slot=slot)
    if slot is not None:
        instruction = 'Return only the new value for '+json.dumps(slot,ensure_ascii=False)+'.'
    else:
        instruction = 'Return only the replacement Cord lines. Keep relative indentation.'
        body = '\n'.join(row.removeprefix(indent) for row in body.split('\n'))
    snippet = 'Edit only this fragment\n'+body
    if context:
        rows = lines(text[start:stop])
        pos = line-1-text.count('\n',0,start)
        before = ''.join(rows[max(0,pos-context):pos])
        after = ''.join(rows[pos+count:pos+count+context])
        snippet = 'Read-only before\n'+before+snippet+'\nRead-only after\n'+after
    prompt = task.strip()+'\n'+instruction+' No fences or explanations.\n'+snippet.rstrip('\r\n')+'\n'
    return ticket,prompt


def from_events(data):
    parts = []
    complete = False
    for row in data.splitlines():
        event = json.loads(row)
        kind = event['type']
        if kind in ('error','tool_use'):
            raise ValueError('Unexpected tool call or OpenCode error')
        if kind == 'text':
            parts.append(event['part']['text'])
        if kind == 'step_finish':
            complete = event['part']['reason'] == 'stop'
    if not complete or len(parts) != 1:
        raise ValueError('Expected one complete OpenCode text response')
    return parts[0]


def replacement(source, left, right, indent, slot, data):
    reply = data.replace('\r\n','\n').removesuffix('\n')
    if not reply.strip() or '\r' in reply or '```' in reply or '\x00' in reply:
        raise ValueError('Expected raw, nonempty Cord text')
    if slot is not None:
        if '\n' in reply:
            raise ValueError('Expected one value')
        if re.fullmatch('[0-9]+',slot) and not re.fullmatch('[0-9]+',reply):
            raise ValueError('Expected decimal digits only')
        return reply
    newlines = set(re.findall(r'\r?\n',source[left:right]))
    if len(newlines)>1:
        raise ValueError('Select a smaller range with consistent line endings')
    eol = next(iter(newlines), '\r\n' if source.startswith('\r\n',right) else '\n')
    rows = reply.split('\n')
    if rows[0].startswith((' ','\t')):
        raise ValueError('Start the first replacement line without indentation')
    return eol.join(indent+row if row else '' for row in rows)


def process(root, ticket, data, mode='reply', apply=False):
    rev, files = snapshot(root)
    if ticket['version'] != 1 or ticket['revision'] != rev:
        raise ValueError('Stale project revision. Focus again')
    name, slot = ticket['component'], ticket['slot']
    path, source, left, right, _, indent = selection(files,name,ticket['line'],ticket['count'],slot)
    if ticket['path'] != path.as_posix():
        raise ValueError('Invalid ticket path')
    if mode == 'diff':
        updated = apply_exact(path,source,data)
    else:
        if mode == 'events':
            data = from_events(data)
        new = replacement(source,left,right,indent,slot,data)
        updated = source[:left]+new+source[right:]
    end = len(updated)-(len(source)-right)
    if end < left or updated[:left]!=source[:left] or updated[end:]!=source[right:]:
        raise ValueError('Patch changes unselected bytes')
    if re.search(r'(?m)^[ \t]*def[ \t]+',updated[left:end]) and left!=component(files,name)[2]:
        raise ValueError('Unexpected definition in component edit')
    if source == updated or '\x00' in updated:
        raise ValueError('Empty or invalid edit')
    if slot is not None:
        replacement(source,left,right,indent,slot,updated[left:end])
        if '\n' in updated[left:end]:
            raise ValueError('Slot cannot introduce lines')
    changes = {**files,path:updated.encode()}
    _,_,start,stop = component(files,name)
    _,_,new_start,new_stop = component(changes,name)
    if new_start != start or new_stop != stop + len(updated)-len(source):
        raise ValueError('Edit crosses a component boundary')
    return validate_changes(root,rev,files,changes,apply)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest='action',required=True)
    prepare = commands.add_parser('focus',help='Emit a small prompt, keeping revision and position locally')
    prepare.add_argument('root',type=Path)
    prepare.add_argument('name')
    prepare.add_argument('--task',required=True)
    prepare.add_argument('--ticket',required=True,type=Path)
    selector = prepare.add_mutually_exclusive_group(required=True)
    selector.add_argument('--find')
    selector.add_argument('--line',type=int)
    prepare.add_argument('--lines',type=int,default=1)
    prepare.add_argument('--slot')
    prepare.add_argument('--context',type=int,default=0)
    for action in ['preview','apply']:
        cmd = commands.add_parser(action)
        cmd.add_argument('root',type=Path)
        cmd.add_argument('ticket',type=Path)
        source = cmd.add_mutually_exclusive_group(required=True)
        for mode in ['reply','diff','events']:
            source.add_argument('--'+mode,metavar='FILE',help='Use - for stdin')
    args = parser.parse_args()
    try:
        root = args.root.resolve()
        if args.action=='focus':
            ticket, result = focus(root,args.name,args.task,args.find,args.line,args.lines,args.slot,args.context)
            if args.ticket.suffix != '.json' or args.ticket.resolve() == root/'cordlang.json' or (root/'src') in args.ticket.resolve().parents:
                raise ValueError('Use a new .json ticket outside the source tree')
            with args.ticket.open('x',encoding='utf8') as out:
                json.dump(ticket,out)
        else:
            ticket = json.loads(args.ticket.read_text(encoding='utf8'))
            mode = next(k for k in ('reply','diff','events') if getattr(args,k) is not None)
            path = getattr(args,mode)
            data = sys.stdin.buffer.read() if path=='-' else Path(path).read_bytes()
            result = process(root,ticket,data.decode(),mode,args.action=='apply')
        sys.stdout.buffer.write(result.encode())
    except (ValueError,TypeError,KeyError,OSError) as error:
        parser.error(str(error))


if __name__=='__main__':
    main()

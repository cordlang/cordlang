"""Git-compatible UTF-8 unified diffs. Incoming hunks must match exact coordinates."""
import difflib
import re


def lines(s):
    # Split only on LF. Keep CRLF and the missing final newline byte-exact.
    parts = s.split('\n')
    return [line+'\n' for line in parts[:-1]] + ([parts[-1]] if parts[-1] else [])


def unified(path, old, new):
    name = path.as_posix()
    if any(c in name for c in '\r\n\t"\\'):
        raise ValueError('Unsupported patch path')
    pieces = difflib.unified_diff(lines(old), lines(new), 'a/'+name, 'b/'+name, n=3)
    return ''.join(line if line.endswith('\n') else line+'\n\\ No newline at end of file\n'
                   for line in pieces)


HEADER = re.compile(r'@@ -(\d+)(?:,(\d+))? \+(\d+)(?:,(\d+))? @@(?: .*)?\n')
NO_EOL = '\\ No newline at end of file\n'


def apply_exact(path, original, diff):
    """Read one text patch. Reject file operations, offsets and fuzz."""
    name = path.as_posix()
    parts = lines(diff)
    if parts[:1] == [f'diff --git a/{name} b/{name}\n']:
        parts = parts[1:]
        if parts and re.fullmatch(r'index [a-f0-9]+\.\.[a-f0-9]+(?: 100(?:644|755))?\n', parts[0]):
            parts = parts[1:]
    if parts[:2] != ['--- a/'+name+'\n','+++ b/'+name+'\n'] or len(parts) < 4:
        raise ValueError('Expected one unified diff for the selected source')
    source = lines(original)
    dest = []
    i, cursor = 2, 0
    while i < len(parts):
        m = HEADER.fullmatch(parts[i])
        if not m:
            raise ValueError('Invalid hunk header or extra file')
        old, removed, new, added = (int(n) if n is not None else 1 for n in m.groups())
        begin = old - int(removed > 0)
        if not cursor <= begin <= len(source):
            raise ValueError('Overlapping or out-of-range hunk')
        dest.extend(source[cursor:begin])
        cursor = begin
        if new - int(added > 0) != len(dest):
            raise ValueError('Wrong new line position')
        i += 1
        changed = False
        while removed or added:
            if i >= len(parts) or not parts[i].endswith('\n') or parts[i][0] not in ' +-':
                raise ValueError('Malformed or truncated patch')
            prefix, body = parts[i][0], parts[i][1:]
            i += 1
            if i < len(parts) and parts[i] == NO_EOL:
                body = body[:-1]
                i += 1
            if prefix != '+':
                if removed < 1 or cursor >= len(source) or source[cursor] != body:
                    raise ValueError('Patch context mismatch')
                cursor += 1
                removed -= 1
            if prefix != '-':
                if added < 1:
                    raise ValueError('Invalid hunk length')
                dest.append(body)
                added -= 1
            changed |= prefix != ' '
        if not changed:
            raise ValueError('Empty hunk')
    dest.extend(source[cursor:])
    return ''.join(dest)

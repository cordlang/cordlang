"""Measure ideal edit payloads for the same twenty deterministic Loma tasks."""
import json
from pathlib import Path
import subprocess
import tempfile

from edits import HERE, CASES
from cord_patch import focus, process

root = HERE/'cord'
page = Path('src/pages/Shop.cord')
source = (root/page).read_text(encoding='utf8')
with tempfile.TemporaryDirectory() as tmp:
    path = Path(tmp)/page
    path.parent.mkdir(parents=True)
    for case, old, new, *_ in CASES:
        assert source.count(old)==1
        expected = source.replace(old,new)
        task = f'Change "{old}" to "{new}".'
        ticket,prompt = focus(root,'Shop',task,find=old,slot=old)
        diff = process(root,ticket,new)
        assert process(root,ticket,diff,'diff') == diff
        path.write_bytes((root/page).read_bytes())
        subprocess.run(['git','apply','-'],cwd=tmp,input=diff.encode(),check=True)
        assert path.read_text(encoding='utf8')==expected
        print(json.dumps(dict(case=case,full_input=task+'\nReturn the entire updated Cord file.\n'+source,
                              full_output=expected,focused_input=prompt,focused_output=new,diff=diff)))

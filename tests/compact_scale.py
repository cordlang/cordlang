"""Exercise module resolution, large symbol tables and compact UI lowering."""
import json
import os
import subprocess
import tempfile
from pathlib import Path

CLI = Path(__file__).resolve().parents[1] / ('cordlang.exe' if os.name == 'nt' else 'cordlang')
CLI = Path(os.getenv("CORDLANG_TEST_CLI", CLI)).resolve()


def run(source, *args, error=None):
    entry.write_text(source, encoding='utf8')
    result = subprocess.run([CLI, *args, entry.name], cwd=root, capture_output=True,
                            encoding='utf8', timeout=30)
    if error:
        assert result.returncode and error in result.stderr + result.stdout, result
    else:
        assert not result.returncode, result
    return result.stdout


with tempfile.TemporaryDirectory() as folder:
    root = Path(folder)
    entry = root / 'app.cord'
    for size in (255, 256, 257, 300, 1000):
        defs = ''.join(f'def Item{i}\n  p "OK"\n' for i in range(size))
        run(defs + f'def App\n  Item{size-1}\n', 'check')
        run(defs + 'def Item1\n  p "dup"\n', 'check', error='duplicate component')
    for size in (127, 128, 129, 255, 256, 257, 300, 1000):
        contexts = ''.join(f'context Theme{i} = "light"\n' for i in range(size))
        nested = (contexts + 'def App\n  state theme="dark"\n'
                  '  provide Theme0 value=theme\n'
                  f'    provide Theme{size-1} value=theme\n'
                  '      p "OK"\n')
        assert json.loads(run(nested, 'check', '--json')) == [], size
        missing = nested.replace(f'provide Theme{size-1} ', f'provide Theme{size} ')
        warning, = json.loads(run(missing, 'check', '--json'))
        assert (warning['level'], warning['line'], warning['col']) == ('warning', size+4, 12), warning
        assert f"provide 'Theme{size}' has no matching context" in warning['message'], warning
    print('PASS nested provider boundaries and diagnostic positions')
    modules = root / 'parts'
    modules.mkdir()
    (modules / 'Shared.cord').write_text('def Shared\n  p "OK"\n')
    for name in ('Left','Right'):
        (modules / (name+'.cord')).write_text(f'use ./Shared\ndef {name}\n  Shared\n')
    run('use parts/Left\nuse parts/Right\ndef App\n  Left\n  Right\n', 'check')
    (modules / 'Cycle.cord').write_text('use ../app\ndef Cycle\n  p "OK"\n')
    run('use parts/Cycle\ndef App\n  Cycle\n', 'check')
    if os.name != 'nt':
        deep = modules.joinpath(*(['d'] * 130))
        deep.mkdir(parents=True)
        (deep / 'Deep.cord').write_text('def Deep\n  p "OK"\n')
        run('use parts/' + 'd/'*130 + 'Deep\ndef App\n  Deep\n', 'check')
    for i in range(1000):
        (modules / f'Card{i}.cord').write_text(f'def Card{i}\n  p "OK"\n')
    for size in (128,129,1000):
        uses = ''.join(f'use parts/Card{i}\n' for i in range(size))
        run(uses + f'use parts/Card{size-1}\ndef App\n  Card{size-1}\n', 'check')
    run(''.join(f'route /p{i} => App\n' for i in range(130)) +
        'route /missing => Missing\ndef App\n  p "OK"\n', 'check', error='Missing')
    shell = 'def App\n  state mail="",bad=0\n  form\n'
    short = shell + '    @field mail "Correo" email required\n    @alert bad "Invalid"\n'
    full = shell + ('    label "Correo"\n      input email bind=mail required\n'
                    '    if bad\n      p "Invalid" role=alert\n')
    for target in ('react','svelte','vue','esm'):
        args = ('compile','--backend',target)
        a, b = run(short,*args), run(full,*args)
        assert a and a == b, (target, a, b)
    run(shell + '    @field x "Y" typo\n', 'check', error='Unexpected UI')
    run(shell + '    @status a.b "Y"\n', 'check', error='simple state')
    run(shell + '    @field missing "Name"\n', 'check', error='writable state')
    run(shell + '    @table item items id\n', 'check', error='Expected table columns')
    run('def App\n  @search a a query name\n', 'check', error='distinct')
    lead = 'def Products\n  props items\n  state q=""\n'
    compact = lead + ('  @search visible items q name price\n  section.results\n'
                      '    @table row visible id name "Name" price "Price"\n')
    expanded = lead + ('  computed visible=(items||[]).filter(b=>(""+b.name+" "+b.price).toLowerCase().includes(q.trim().toLowerCase()))\n'
                       '  section class=results\n    table\n      thead\n        tr\n'
                       '          th "Name" scope=col\n          th "Price" scope=col\n'
                       '      tbody\n        for row in visible key=row.id\n          tr\n'
                       '            td=row.name\n            td=row.price\n')
    for target in ('react','svelte','vue','esm'):
        args = ('compile','--backend',target)
        a, b = run(compact,*args), run(expanded,*args)
        assert a == b and 'row.price' in a and 'scope' in a and 'scope={col}' not in a, (target,a,b)
    print('PASS scale, duplicate detection and compact UI parity')

    actions = ('def App\n  state open=false,count=0\n  @stack\n    @tiles\n'
               '      @panel\n        @badge "New"\n        @toolbar\n'
               '          @toggle open "Toggle"\n          @step count 1 "Add"\n'
               '    @banner\n      @submit "Save"\n')
    ir = run(actions,'compile','--ir')
    assert 'increment read=count write=count' in ir and 'toggle read=open write=open' in ir
    for target in ('react','svelte','vue','esm'):
        out = run(actions,'compile','--backend',target)
        for marker in ('cord-ui-panel','cord-ui-stack','cord-ui-badge','cord-ui-tiles',
                       'cord-ui-toolbar','cord-ui-banner','setCount(prev => prev + 1)','setOpen(prev => !prev)','Save'):
            assert marker in out.replace('&gt;', '>'), (marker,target,out)
    run('def App\n  @step missing 1 "Go"\n','check',error='declared state')
    run('def App\n  @short bad name 0\n','check',error='length')
    run('def App\n  @basket x x rows bag id price\n','check',error='must differ')
    run('def App\n  @panel class=foo\n','check',error='custom class')
    print('PASS semantic containers, state actions and diagnostics')

    common = ('def Product\n  props name\n  p=name\ndef App\n'
              '  state name="",mail="",qty=0\n  fetch data="/items"\n  computed none=!data\n  main\n')
    grouped = common + ('    @feedback data "Wait" "Error" none "Empty"\n'
                        '    Product :name\n    form\n'
                        '      @fields required name "Name" mail:email "Email"\n'
                        '      @counted qty "Add" @click=setQty(qty+1)\n')
    long = common + ('    @status dataLoading "Wait"\n    @alert dataError "Error"\n'
                     '    @status none "Empty"\n    Product name=name\n    form\n'
                     '      @field name "Name" required\n      @field mail "Email" email required\n'
                     '      if qty\n        btn "Add (#{qty})" variant=primary @click=setQty(qty+1)\n'
                     '      else\n        btn "Add" variant=outline @click=setQty(qty+1)\n')
    run(grouped,'check')
    for target in ('react','svelte','vue','esm'):
        args = ('compile','--backend',target)
        assert run(grouped,*args)==run(long,*args),target
    for body,msg in [('@fields required','at least one field'),
                     ('@fields x "A"','writable state'),
                     ('@fields mail:phone "A"','Expected :email'),
                     ('@fields name "A" name "B"','Duplicate field'),
                     ('@feedback missing "Wait" "Error"','Declare fetch'),
                     ('@feedback data "Wait"','loading and error'),
                     ('@counted qty "Add" @submit=save','@click'),
                     ('@counted qty "Add" @click=setQty(qty','Unbalanced'),
                     ('Product :name=value','forwarded prop')]:
        run(common+'    '+body+'\n','check',error=msg)
    print('PASS grouped UI parity and invalid directives')

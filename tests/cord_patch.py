"""Exercise focused replies and real Git diffs without touching a checkout."""
from pathlib import Path
import json
import subprocess
import sys
import tempfile
import unittest

sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'scripts'))
from cord_patch import focus, process
from cord_diff import unified, apply_exact

# These tests compare literal working-tree bytes; do not let the user's
# Git configuration rewrite LF (or CRLF) while applying a patch on Windows.
GIT = ['git', '-c', 'core.autocrlf=false']


class PatchTests(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.root = Path(directory.name).resolve()
        self.path = Path('src/app.cord')
        self.src = self.root/self.path
        self.src.parent.mkdir()
        self.original = ('def App\n  state name=""\n  @short short name 3\n'
                         '  main\n    p "Bogotá"\n    p "Unchanged"\n'
                         'def More\n  p "Bogotá"\n').encode()
        self.src.write_bytes(self.original)

    def ticket(self):
        ticket,prompt = focus(self.root,'App','Require 4',find='@short',slot='3')
        self.assertNotIn('Unchanged',prompt)
        self.assertNotIn(ticket['revision'],prompt)
        return ticket

    def test_exact_git_patch(self):
        ticket = self.ticket()
        events = '\n'.join(json.dumps(e) for e in [
            dict(type='text',part=dict(text='4')),dict(type='step_finish',part=dict(reason='stop'))])
        patch = process(self.root,ticket,events,'events')
        self.assertEqual(self.src.read_bytes(),self.original)
        subprocess.run([*GIT,'apply','--check','-'],cwd=self.root,input=patch.encode(),check=True)
        subprocess.run([*GIT,'apply','-'],cwd=self.root,input=patch.encode(),check=True)
        expected = self.original.replace(b'name 3',b'name 4')
        self.assertEqual(self.src.read_bytes(),expected)
        self.src.write_bytes(self.original)
        process(self.root,ticket,patch,'diff',True)
        self.assertEqual(self.src.read_bytes(),expected)
        with self.assertRaisesRegex(ValueError,'Stale'):
            process(self.root,ticket,'5',apply=True)

    def test_git_generated(self):
        subprocess.run([*GIT,'init','-q'],cwd=self.root,check=True)
        subprocess.run([*GIT,'add','src/app.cord'],cwd=self.root,check=True)
        ticket = self.ticket()
        self.src.write_bytes(self.original.replace(b'name 3',b'name 9'))
        diff = subprocess.check_output([*GIT,'diff','--no-color'],cwd=self.root)
        self.src.write_bytes(self.original)
        process(self.root,ticket,diff.decode(),'diff',True)
        self.assertEqual(self.src.read_bytes(),self.original.replace(b'name 3',b'name 9'))

    def test_line_endings_and_unicode(self):
        for ending in (b'\n',b'\r\n',b''):
            content = self.original.replace(b'\n',b'\r\n').rstrip()+ending
            self.src.write_bytes(content)
            ticket,_ = focus(self.root,'More','Update',find='Bogotá')
            patch = process(self.root,ticket,'p "Café"\n')
            subprocess.run([*GIT,'apply','--check','-'],cwd=self.root,input=patch.encode(),check=True)
            process(self.root,ticket,patch,'diff',True)
            prefix = content[:content.rindex(b'  p')]
            self.assertEqual(self.src.read_bytes(),prefix+'  p "Café"'.encode()+ending)

    def test_reject_out_of_scope(self):
        ticket = self.ticket()
        diff = process(self.root,ticket,'4')
        original = self.original.decode()
        for bad in [diff.replace('app.cord','../other.cord'),diff+diff,
                    diff.replace('name 3','name 7'),diff.replace('@@ -1','@@ -2'),
                    diff.replace('name 4','other 4'),diff[:-7],
                    unified(self.path,original,original.replace('Bogotá','Tokyo'))]:
            with self.assertRaises(ValueError):
                process(self.root,ticket,bad,'diff',True)
        for bad in ['4\n  p "text"','4 is correct','3','','```4```']:
            with self.assertRaises(ValueError):
                process(self.root,ticket,bad,apply=True)
        for bad in ['{"type":"tool_use"}','{"type":"text","part":{"text":"4"}}']:
            with self.assertRaises(ValueError):
                process(self.root,ticket,bad,'events',True)
        self.assertEqual(self.src.read_bytes(),self.original)

    def test_multiline_and_invalid_component(self):
        with self.assertRaises(ValueError):
            focus(self.root,'App','edit',find='p "')
        with self.assertRaises(ValueError):
            focus(self.root,'App','edit',line=6,count=2)
        ticket,_ = focus(self.root,'App','edit',find='main',count=3,context=1)
        for bad in ['MissingComponent','main\ndef Injected\n  p "x"']:
            with self.assertRaises(ValueError):
                process(self.root,ticket,bad,apply=True)
        self.assertEqual(self.src.read_bytes(),self.original)
        patch = process(self.root,ticket,'section\n  p "Hola"')
        process(self.root,ticket,patch,'diff',True)
        self.assertIn(b'  section\n    p "Hola"\ndef More',self.src.read_bytes())

    def test_separate_hunks(self):
        original = ''.join(f'  p "{n}"\n' for n in range(20))
        updated = original.replace('"1"','"A"').replace('"19"','"B"')
        diff = unified(self.path,original,updated)
        self.assertEqual(diff.count('@@ -'),2)
        self.assertEqual(apply_exact(self.path,original,diff),updated)


if __name__=='__main__':
    unittest.main()

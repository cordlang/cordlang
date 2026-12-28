"""Offline accounting checks. No credentials, Docker or network required."""
import io
import json
import os
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch, Mock
import run


def response(tokens):
    files = dict(app='sample') if tokens > 10 else dict(entry='',page='',component='')
    return dict(usage=dict(prompt_tokens=tokens-1,completion_tokens=1),
                choices=[dict(finish_reason='stop',message=dict(content=json.dumps(files)))])


class Accounting(unittest.TestCase):
    def test_opencode(self):
        event = dict(type='step_finish',part=dict(tokens=dict(input=10,output=5,
                     reasoning=2,cache=dict(read=3,write=1),total=21)))
        events = [event,event,dict(type='text',part=dict(text='{"app":"test"}'))]
        proc = Mock(stdout='\n'.join(map(json.dumps,events)))
        with tempfile.TemporaryDirectory() as tmp, patch('subprocess.run',return_value=proc):
            log = Path(tmp)/'usage'
            self.assertEqual(run.generate('local/coder','react','prompt',1,log),{'app':'test'})
            from usage import usage
            self.assertEqual(usage(log),dict(input_tokens=28,output_tokens=14,cached_input_tokens=6,turns=2))
            proc.stdout = ''
            with self.assertRaises(ValueError):
                run.generate('local/coder','react','prompt',1,log)

    def test_repairs(self):
        for total, expected in [(100, True), (99, False), (101, None)]:
            with tempfile.TemporaryDirectory() as tmp:
                out = Path(tmp)/'result'
                calls = [response(n) for n in [10,10,total]]
                results = [Mock(returncode=n,stderr=b'error') for n in [1,int(expected is None),0]]
                path = Path(tmp)/'fixture.gguf'
                path.touch()
                llama = Mock()
                llama.Llama.return_value.create_chat_completion.side_effect = calls
                with patch.dict(os.environ, {}, clear=True), \
                     patch('sys.argv',['run',str(out),'--model',str(path)]), \
                     patch.dict('sys.modules',{'llama_cpp':llama}), \
                     patch('subprocess.check_output',return_value='unix:///var/run/docker.sock'), \
                     patch('subprocess.run',side_effect=results), patch('sys.stdout',io.StringIO()):
                    if expected is None:
                        with self.assertRaises(SystemExit):
                            run.main()
                    else:
                        run.main()
                report = json.loads((out/'report.json').read_text())
                self.assertEqual(report['cord']['total_tokens'],20)
                self.assertEqual(report['cord']['cached_input_tokens'],0)
                self.assertIs(report['observed_80_pct'],expected)


if __name__ == '__main__':
    unittest.main()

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
    usage = dict(input_tokens=tokens-1, input_tokens_details=dict(cached_tokens=2), output_tokens=1)
    content = [dict(type='output_text', text='{"app":"sample"}')]
    payload = dict(model='test', status='completed', usage=usage,
                   output=[dict(type='message', content=content)])
    return io.BytesIO(json.dumps(payload).encode())


class Accounting(unittest.TestCase):
    def test_repairs(self):
        for total, expected in [(100, True), (99, False), (101, None)]:
            with tempfile.TemporaryDirectory() as tmp:
                out = Path(tmp)/'result'
                calls = [response(n) for n in [10,10,total]]
                results = [Mock(returncode=n,stderr=b'error') for n in [1,int(expected is None),0]]
                with patch.dict(os.environ, {'OPENAI_API_KEY':'fake'}, clear=True), \
                     patch('sys.argv',['run',str(out),'--model','test']), \
                     patch('urllib.request.urlopen',side_effect=calls), \
                     patch('subprocess.run',side_effect=results), patch('sys.stdout',io.StringIO()):
                    if expected is None:
                        with self.assertRaises(SystemExit):
                            run.main()
                    else:
                        run.main()
                report = json.loads((out/'report.json').read_text())
                self.assertEqual(report['cord']['total_tokens'],20)
                self.assertEqual(report['cord']['cached_input_tokens'],4)
                self.assertIs(report['observed_80_pct'],expected)


if __name__ == '__main__':
    unittest.main()

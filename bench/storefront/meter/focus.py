"""Offline OpenCode pilot. Run manually with a local ChatML GGUF and llama-cpp-python."""
import argparse
import hashlib
from http.server import BaseHTTPRequestHandler, HTTPServer
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
from threading import Thread

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parents[2]/'scripts'))
import cord_patch

SHOP = HERE.parent/'cord'
PAGE = Path('src/pages/Shop.cord')
TASK = 'Change the trimmed minimum name length from 3 to 4 characters.'
RULE = '@short short name 3'


def endpoint(model):
    from llama_cpp import LlamaGrammar

    class Local(BaseHTTPRequestHandler):
        def log_message(self, *args):
            pass

        def do_POST(self):
            if self.path != '/v1/chat/completions':
                self.send_error(404)
                return
            length = int(self.headers['Content-Length'])
            if not 0 < length <= 200000:
                self.send_error(400)
                return
            messages = json.loads(self.rfile.read(length))['messages']
            for msg in messages:
                if isinstance(msg['content'],list):
                    msg['content']=''.join(c.get('text','') for c in msg['content'])
            # Identical syntax constraint in all arms. No expected value in the grammar.
            grammar = LlamaGrammar.from_string('root ::= [1-9] [0-9]{0,4}',verbose=False)
            data = model.create_chat_completion(messages=messages,grammar=grammar,
                     temperature=0.0,seed=1234,max_tokens=12)
            self.server.counts.append(data['usage'])
            choice = data['choices'][0]
            meta = dict(id=data['id'],object='chat.completion.chunk',created=data['created'],model='coder')
            self.send_response(200)
            self.send_header('Content-Type','text/event-stream')
            self.end_headers()
            for chunk in [dict(meta,choices=[dict(index=0,delta=choice['message'],finish_reason=None)]),
                          dict(meta,choices=[dict(index=0,delta={},finish_reason=choice['finish_reason'])],
                               usage=data['usage'])]:
                self.wfile.write(('data: '+json.dumps(chunk)+'\n\n').encode())
            self.wfile.write(b'data: [DONE]\n\n')
    server = HTTPServer(('127.0.0.1',0),Local)
    server.counts = []
    return server


def trial(server, label, prompt, ticket):
    with tempfile.TemporaryDirectory() as tmp:
        home = Path(tmp)
        env = {k:os.environ[k] for k in ('PATH','SYSTEMROOT','TEMP','TMP','LD_LIBRARY_PATH') if k in os.environ}
        env.update(HOME=tmp,USERPROFILE=tmp,XDG_CONFIG_HOME=tmp+'/config',XDG_DATA_HOME=tmp+'/data',
                   XDG_CACHE_HOME=tmp+'/cache',XDG_STATE_HOME=tmp+'/state',OPENCODE_DISABLE_MODELS_FETCH='1',
                   OPENCODE_DISABLE_AUTOUPDATE='1',OPENCODE_DISABLE_DEFAULT_PLUGINS='1',
                   OPENCODE_DISABLE_PROJECT_CONFIG='1',OPENCODE_CONFIG=tmp+'/opencode.json',
                   HTTP_PROXY='http://127.0.0.1:1',HTTPS_PROXY='http://127.0.0.1:1',NO_PROXY='127.0.0.1')
        provider = dict(npm='@ai-sdk/openai-compatible',name='Local',
            options=dict(baseURL=f'http://127.0.0.1:{server.server_port}/v1',apiKey='local'),
            models={'coder':dict(name='Coder',limit=dict(context=8192,output=12))})
        config = dict(enabled_providers=['local'],provider={'local':provider},model='local/coder',
                      small_model='local/coder',permission={'*':'deny'},share='disabled',autoupdate=False)
        args = ['opencode','run','--pure','--format','json','--model','local/coder','--title','Cord edit']
        if label=='focused-agent':
            config['agent'] = {'patcher':dict(mode='primary',permission={'*':'deny'},
                prompt='Edit only the selected Cord value. Return only the requested replacement.')}
            args.extend(['--agent','patcher'])
        (home/'opencode.json').write_text(json.dumps(config))
        server.counts.clear()
        p = subprocess.run(args,cwd=tmp,env=env,input=prompt,encoding='utf8',
                           capture_output=True,timeout=300,check=True)
        passed = False
        if not server.counts:
            raise RuntimeError('OpenCode did not use the local model')
        try:
            reply = cord_patch.from_events(p.stdout)
            project = home/'project'
            shutil.copytree(SHOP/'src',project/'src')
            shutil.copy(SHOP/'cordlang.json',project)
            patch = cord_patch.process(project,ticket,reply)
            cord_patch.process(project,ticket,patch,'diff',True)
            expected = (SHOP/PAGE).read_bytes().replace(RULE.encode(),b'@short short name 4')
            passed = (project/PAGE).read_bytes()==expected
        except (ValueError,KeyError):
            pass
        print(json.dumps(dict(arm=label,passed=passed,calls=list(server.counts),
                              total=sum(u['total_tokens'] for u in server.counts))),flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('model',type=Path)
    args = parser.parse_args()
    if os.getenv('CI') or not args.model.is_file() or args.model.suffix.lower()!='.gguf':
        parser.error('Run locally with a GGUF file')
    from llama_cpp import Llama
    model = Llama(model_path=str(args.model),chat_format='chatml',n_ctx=8192,verbose=False,
                  n_threads=min(6,os.cpu_count() or 1))
    with args.model.open('rb') as stream:
        print(json.dumps(dict(model_sha256=hashlib.file_digest(stream,'sha256').hexdigest())),flush=True)
    ticket,prompt = cord_patch.focus(SHOP,'Shop',TASK,find=RULE,slot='3')
    full = prompt.replace(RULE+'\n',(SHOP/PAGE).read_text(encoding='utf8'))
    with endpoint(model) as server:
        thread = Thread(target=server.serve_forever,daemon=True)
        thread.start()
        try:
            for label,text in [('full',full),('focused',prompt),('focused-agent',prompt)]:
                trial(server,label,text,ticket)
        finally:
            server.shutdown()
            thread.join()


if __name__=='__main__':
    main()

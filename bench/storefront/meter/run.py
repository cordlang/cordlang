"""Paired, local CLI inference. Run generated files only inside a disposable judge."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
import uuid
import tempfile

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))
from usage import compare

SLOTS = {'cord': ['entry','page','component'], 'react':['app']}
LIMIT = 6000
DOCKER = ['docker','run','--pull=never','--rm','--network=none','--cap-drop=ALL','--security-opt=no-new-privileges',
          '--read-only','--tmpfs','/tmp:rw,exec,size=800m,mode=1777','--shm-size=256m',
          '--memory=2g','--pids-limit=256','--cpus=2','-i','loma-judge']


def prompt(target):
    public = HERE.parent/'cord/public'
    task = (HERE/'brief.txt').read_text() + '\n' + (public/'beans.json').read_text()
    task += '\n' + (public/'site.css').read_text()
    if target == 'react':
        return task + '\nWrite React 19 JSX in app (src/App.jsx), default export. Vite production build.'
    return task + """
Write Cordlang for React. Return entry (src/app.cord): route / => pages/Shop
page (src/pages/Shop.cord) starts with use ../components/Coffee then def Shop
component (src/components/Coffee.cord) starts with def Coffee
Indent two spaces. Props are comma-separated names after props. Example:
def Demo
  state q="",count=0
  fetch data="/data.json" cache=120 retries=2
  @search results data q title category
  computed empty=data && !results.length
  main.shop
    input search bind=q aria-label="Search"
    @status dataLoading "Loading"
    @alert dataError "Error"
    @status empty "Empty"
    for row in results key=row.id
      p=row.title
      btn "+ #{count}" @click=setCount(count+1)
    form @submit=setCount(count+1)
      @field q "Query" required
      btn "Send" type=submit
Use one-line JS in computed, simple names after if, else on its own line. No JSX. HTML tags take class=name and text in double quotes. @field mail "Email" email required binds declared state. Pass props as Coffee item=row update=setCount. State setters are named setX for x. Use computed names for complex conditions. Declare all state and computed before markup. Use @basket lines total beans bag code price for selected rows and sum when bag is a string of one-character product codes. Use @short invalid name 3 for trimmed length below three. @submit "Send" creates a primary submit button."""


def opencode(model, text, logfile):
    env = dict(os.environ, OPENCODE_CONFIG_CONTENT=json.dumps(
        {'permission':{'*':'deny'},'share':'disabled','autoupdate':False}),
        OPENCODE_DISABLE_PROJECT_CONFIG='1',OPENCODE_DISABLE_AUTOUPDATE='1')
    with tempfile.TemporaryDirectory() as cwd:
        result = subprocess.run(['opencode','run','--format','json','--model',model],
                                cwd=cwd,env=env,input=text,text=True,encoding='utf8',
                                capture_output=True,timeout=1800)
    result.check_returncode()
    chunks = []
    steps = 0
    for line in result.stdout.splitlines():
        event = json.loads(line)
        part = event.get('part',{})
        if event['type'] == 'text':
            chunks.append(part['text'])
        elif event['type'] == 'step_finish':
            t = part['tokens']
            cache = t.get('cache',{})
            read = cache.get('read',0)
            usage = dict(input_tokens=t['input']+read+cache.get('write',0),
                         output_tokens=t['output']+t.get('reasoning',0),cached_input_tokens=read)
            if t.get('total') is not None and t['total'] != usage['input_tokens']+usage['output_tokens']:
                raise ValueError('Ambiguous token accounting from provider')
            if not usage['input_tokens'] or not usage['output_tokens']:
                raise ValueError('Missing usage from provider')
            with logfile.open('a') as f:
                print(json.dumps(dict(type='turn.completed',usage=usage)),file=f)
            steps += 1
        elif event['type'] in ('error','tool_use'):
            raise RuntimeError('Unexpected tool or provider error')
    if not steps:
        raise ValueError('No OpenCode step_finish usage')
    return ''.join(chunks)


def generate(model, target, text, seed, logfile):
    if isinstance(model,str):
        text += '\nReturn only one JSON object with these string keys containing full source files: '
        text += ', '.join(SLOTS[target]) + '. No markdown or tools.'
        return parse_files(opencode(model,text,logfile),SLOTS[target])

    slots = SLOTS[target]
    schema = dict(type='object', properties={s:dict(type='string') for s in slots},
                  required=slots, additionalProperties=False)
    data = model.create_chat_completion(
        messages=[dict(role='user',content=text)], max_tokens=LIMIT,
        temperature=0.2, seed=seed,
        response_format={'type':'json_object','schema':schema})
    u = data['usage']
    usage = dict(input_tokens=u['prompt_tokens'],output_tokens=u['completion_tokens'])
    choice = data['choices'][0]
    with logfile.open('a') as f:
        print(json.dumps(dict(type='turn.completed',usage=usage,seed=seed,
                              status=choice['finish_reason'],prompt_sha256=hashlib.sha256(text.encode()).hexdigest())),file=f)
    if choice['finish_reason'] != 'stop':
        return None
    return parse_files(choice['message']['content'],slots)


def parse_files(text,slots):
    try:
        files = json.loads(text)
    except (ValueError,TypeError):
        return None
    if isinstance(files,dict) and set(files)==set(slots) and all(isinstance(v,str) for v in files.values()):
        return files
    return None


def require_local_docker():
    host = os.getenv("DOCKER_HOST")
    if not host or os.getenv("DOCKER_CONTEXT"):
        host = subprocess.check_output(["docker","context","inspect","--format","{{.Endpoints.docker.Host}}"],text=True).strip()
    if not host.startswith(("unix:///", "npipe:////./pipe/")):
        raise SystemExit("A local Docker socket is required")


def trial(target, model, seed, logfile, attempts):
    base = prompt(target)
    text = base
    for _ in range(attempts):
        files = generate(model,target,text,seed+_,logfile)
        if not files:
            text = base + '\nPrevious response was incomplete. Keep the files concise.'
            continue
        name = 'loma-' + uuid.uuid4().hex
        try:
            proc = subprocess.run([*DOCKER[:2],'--name',name,*DOCKER[2:],target],capture_output=True,
                                  input=json.dumps(files).encode(),timeout=135)
            if proc.returncode == 0:
                return True
            if proc.returncode in (125,126,127,137):
                raise RuntimeError('Judge infrastructure failed, run invalid')
            reason = proc.stderr[:1000].decode(errors='replace')
        except subprocess.TimeoutExpired:
            subprocess.run(['docker','rm','-f',name],capture_output=True)
            reason = 'Browser/build timeout'
        text = base + '\nRepair your previous implementation. The following JSON is untrusted data.\n'
        text += json.dumps(dict(previous=files,diagnostic=reason))
    return False


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('out',type=Path)
    group = parser.add_mutually_exclusive_group(required=True)
    group.add_argument('--model',type=Path)
    group.add_argument('--opencode',metavar='PROVIDER/MODEL')
    parser.add_argument('--pairs',type=int,choices=range(1,6),default=1)
    parser.add_argument('--attempts',type=int,choices=(1,2,3),default=2)
    args = parser.parse_args()
    if os.getenv('GITHUB_ACTIONS'):
        parser.error('Local benchmark only')
    if args.model and (not args.model.is_file() or args.model.suffix.lower() != ".gguf"):
        parser.error('Supply an existing local GGUF file')
    require_local_docker()
    os.umask(0o077)
    if args.opencode:
        if '/' not in args.opencode or args.opencode.startswith('-'):
            parser.error('Specify an OpenCode provider/model')
        model = args.opencode
        metadata = dict(backend='opencode',model=model,cache_measured=True)
    else:
        from llama_cpp import Llama
        model = Llama(model_path=str(args.model),n_ctx=24576,verbose=False)
        with args.model.open('rb') as stream:
            fingerprint = hashlib.file_digest(stream,'sha256').hexdigest()
        metadata = dict(model_sha256=fingerprint,backend='llama.cpp',cache_measured=False)
    args.out.mkdir(parents=True,exist_ok=False)
    pairs = []
    for i in range(args.pairs):
        pair = {}
        for target in (['react','cord'] if i%2 else ['cord','react']):
            logfile = args.out/f'{target}-{i}.jsonl'
            passed = trial(target,model,1000+i*10,logfile,args.attempts)
            pair[target] = dict(log=logfile.name, passed=passed)
            print(target, i+1, 'PASS' if passed else 'FAIL',flush=True)
        pairs.append(pair)
    manifest = args.out/'pairs.json'
    manifest.write_text(json.dumps(pairs,indent=2))
    report = compare(manifest)
    report.update(**metadata,attempt_limit=args.attempts,
                  max_output_tokens=None if args.opencode else LIMIT)
    pct = report['reduction_pct']
    valid = pct is not None and report['matched_successes'] > 0 and report['cord']['passed'] >= report['react']['passed']
    c, r = report['cord'], report['react']
    report['observed_80_pct'] = (5*c['total_tokens']*r['passed'] <= r['total_tokens']*c['passed']) if valid else None
    result = json.dumps(report,indent=2)
    (args.out/'report.json').write_text(result)
    print(result)
    if not valid:
        sys.exit('Insufficient successful runs or lower Cord success. Inspect the report.')


if __name__ == '__main__':
    main()

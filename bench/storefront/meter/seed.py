"""Stage only the trusted build harness, never the reference application sources."""
from pathlib import Path
import json
import shutil
import sys

HERE = Path(__file__).resolve().parent
SHOP = HERE.parent / 'cord'
REACT = SHOP / 'dist/react'
out = Path(sys.argv[1])
out.mkdir(parents=True, exist_ok=False)
for file in (HERE/'Dockerfile', HERE/'judge.py', HERE.parent/'check.py', HERE.parents[2]/'Makefile'):
    shutil.copy2(file, out)
shutil.copytree(HERE.parents[2]/'src', out/'src')
seed = out/'seed'
shutil.copytree(SHOP/'public', seed/'public')
shutil.copy2(SHOP/'cordlang.json', seed)
react = seed/'dist/react'
shutil.copytree(SHOP/'public', react/'public')
for file in ('package.json','package-lock.json','index.html','vite.config.js',
             'postcss.config.js','tailwind.config.js','src/main.jsx','src/ErrorBoundary.jsx',
             'src/index.css','src/theme.css'):
    dest = react/file
    dest.parent.mkdir(parents=True, exist_ok=True)
    shutil.copy2(REACT/file, dest)
for target, files in [('cord',dict(entry=SHOP/'src/app.cord', page=SHOP/'src/pages/Shop.cord',
                                    component=SHOP/'src/components/Coffee.cord')),
                      ('react',dict(app=HERE.parent/'react/App.jsx'))]:
    # Replay files live outside the Docker build context.
    (out.parent/(target+'.json')).write_text(json.dumps({k:p.read_text() for k,p in files.items()}))

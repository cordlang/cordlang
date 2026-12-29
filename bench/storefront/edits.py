"""Paired maintenance fixtures. Validate changed sources without running model code."""
import hashlib
import json
from pathlib import Path
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parent
sys.path.insert(0,str(HERE.parents[1]/'scripts'))
from cord_edit import CLI, edit, snapshot

# Each edit starts from the unmodified reference, independently.
CASES = [
    ('title','De la finca a tu taza.','Directo del productor.'),
    ('subtitle','Tueste en lotes pequeños.','Tostado esta semana.'),
    ('collection','Cafés de origen','Cafés disponibles'),
    ('search','Buscar región o sabor','Región, nombre o sabor'),
    ('accessible-name','Buscar café','Filtrar cafés'),
    ('pending','Cargando cafés…','Consultando inventario…'),
    ('network','Recarga la página.','Intenta nuevamente.'),
    ('empty','Sin resultados','Prueba con otra región'),
    ('cart','Tu bolsa','Mi pedido'),
    ('remove','Quitar','Quitar unidad'),
    ('address','Dirección','Dirección de entrega'),
    ('name-error','Escribe tu nombre completo','Falta tu apellido'),
    ('address-error','Completa tu dirección','Faltan datos de envío'),
    ('submit','Confirmar pedido','Finalizar compra'),
    ('success','Pedido de prueba confirmado','Gracias por tu compra'),
    ('restart','Volver a empezar','Nueva compra'),
    ('min-name','@short short name 3','@short short name 4','name.trim().length < 3','name.trim().length < 4'),
    ('min-address','@short badAddress address 8','@short badAddress address 10','address.trim().length < 8','address.trim().length < 10'),
    ('remove-notes','beans q name region notes','beans q name region','b.region+" "+b.notes','b.region'),
    ('hide-details','Coffee variant=full','Coffee variant=compact','Coffee variant="full"','Coffee variant="compact"')
]


def digest(data):
    return hashlib.sha256(data).hexdigest()


def main():
    _, files = snapshot(HERE/'cord')
    jsx = (HERE/'react/App.jsx').read_text(encoding='utf8')
    esbuild = HERE/'cord/dist/react/node_modules/.bin'/('esbuild.cmd' if sys.platform=='win32' else 'esbuild')
    assert len(set(c[0] for c in CASES))==len(CASES)==20
    with tempfile.TemporaryDirectory() as tmp:
        for case,old,new,*react in CASES:
            left,right = react or (old,new)
            assert jsx.count(left)==1,case
            js = jsx.replace(left,right).encode()
            changed = edit(files,'Shop',dict(before=old,after=new))
            for rel,content in changed.items():
                dest = Path(tmp)/rel
                dest.parent.mkdir(parents=True,exist_ok=True)
                dest.write_bytes(content)
            subprocess.run([CLI,'check','--json'],cwd=tmp,check=True,stdout=subprocess.DEVNULL)
            for target in ('esm','react','svelte','vue'):
                subprocess.run([CLI,'compile','src/app.cord','--backend',target],
                               cwd=tmp,check=True,stdout=subprocess.DEVNULL)
            subprocess.run([esbuild,'--loader=jsx'],cwd=tmp,input=js,check=True,stdout=subprocess.DEVNULL)
            print(json.dumps(dict(case=case,react=digest(js),cord=digest(changed[Path('src/pages/Shop.cord')]))))


if __name__=='__main__':
    main()

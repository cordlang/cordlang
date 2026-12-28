import {useEffect, useState} from "react";

async function loadBeans(signal) {
  const key = "loma:beans";
  try {
    const hit = JSON.parse(sessionStorage.getItem(key));
    if (hit && hit.until > Date.now()) return hit.data;
  } catch {}
  for (let n = 0; ; n++) {
    let r;
    try { r = await fetch("/beans.json", {signal}); }
    catch (e) { if (signal.aborted || n === 2) throw e; }
    if (r?.ok) {
      const data = await r.json();
      if (!/no-store|private/i.test(r.headers.get("cache-control") || "")) {
        try { sessionStorage.setItem(key, JSON.stringify({data, until: Date.now()+120000})); }
        catch {}
      }
      return data;
    }
    if (r && (r.status < 500 || n === 2)) throw new Error(String(r.status));
    await new Promise(resolve => setTimeout(resolve, 150 * 2**n));
  }
}

function Coffee({bean, bag, update, variant}) {
  const count = bag.split(bean.code).length-1;
  return <article className="coffee">
    <div className="art" aria-hidden="true">
      <div className="pouch"><b>loma.</b><span>{bean.name}</span></div>
    </div>
    <small>{bean.region}</small>
    <h3>{bean.name}</h3>
    {variant==="full" && <p>{bean.notes}</p>}
    <div className="buy">
      <strong>${bean.price}</strong>
      <button className={count ? "btn btn-primary" : "btn btn-outline"}
              onClick={() => update(bag+bean.code)}>
        Añadir{count ? ' ('+count+')' : ''}
      </button>
    </div>
  </article>;
}

export default function Shop() {
  const [beans,setBeans] = useState(null);
  const [error,setError] = useState(false);
  const [q,setQ] = useState("");
  const [bag,setBag] = useState("");
  const [name,setName] = useState("");
  const [email,setEmail] = useState("");
  const [address,setAddress] = useState("");
  const [status,setStatus] = useState(0);

  useEffect(() => {
    const controller = new AbortController();
    loadBeans(controller.signal).then(setBeans).catch(() => {
      if (!controller.signal.aborted) setError(true);
    });
    return () => controller.abort();
  }, []);

  const visible = (beans || []).filter(b =>
    (b.name+" "+b.region+" "+b.notes).toLowerCase().includes(q.trim().toLowerCase()));
  const lines = (beans || []).filter(b => bag.includes(b.code));
  const units = b => bag.split(b.code).length-1;
  const total = lines.reduce((sum,b) => sum+b.price*units(b), 0);
  const short = name.trim().length < 3;
  const badAddress = address.trim().length < 8;
  return <main className="shop">
    <header>
      <b>loma.</b><span>Café de Colombia</span>
      <a href="#bolsa">Bolsa ({bag.length})</a>
    </header>
    <section className="hero">
      <small>COSECHA  01    /    2026</small>
      <h1>De la finca a tu taza.</h1>
      <p>Seis cafés de origen. Tueste en lotes pequeños.</p>
    </section>
    <div className="workspace">
      <section className="collection">
        <div className="tools">
          <h2>Cafés de origen</h2>
          <input type="search" value={q} onChange={e=>setQ(e.target.value)}
                 aria-label="Buscar café" placeholder="Buscar región o sabor"/>
        </div>
        {!beans && !error && <p role="status">Cargando cafés…</p>}
        {error && <p role="alert">No pudimos cargar el catálogo. Recarga la página.</p>}
        {beans && !visible.length && <p role="status">Sin resultados</p>}
        <div className="catalog">
          {visible.map(bean => <Coffee variant="full" key={bean.code} bean={bean} bag={bag} update={setBag}/>)}
        </div>
      </section>
      <aside id="bolsa">
        <h2>Tu bolsa</h2>
        {status === 2 ? <>
          <p role="status">Pedido de prueba confirmado</p>
          <a href="/">Volver a empezar</a>
        </> : total ? <>
          {lines.map(b => <div key={b.code} className="line">
            <span>{b.name} × {units(b)}</span>
            <button className="btn" onClick={()=>setBag(bag.replace(b.code,""))}>Quitar</button>
          </div>)}
          <strong aria-live="polite">Total ${total}</strong>
          <form onSubmit={e=>{e.preventDefault(); setStatus(short || badAddress ? 1 : 2);}}>
            <label>Nombre<input value={name} onChange={e=>setName(e.target.value)} required/></label>
            <label>Correo<input type="email" value={email} onChange={e=>setEmail(e.target.value)} required/></label>
            <label>Dirección<input value={address} onChange={e=>setAddress(e.target.value)} required/></label>
            {status===1 && short && <p role="alert">Escribe tu nombre completo</p>}
            {status===1 && badAddress && <p role="alert">Completa tu dirección</p>}
            <button className="btn btn-primary" type="submit">Confirmar pedido</button>
          </form>
        </> : <p>Elige un café para empezar.</p>}
      </aside>
    </div>
    <footer>Loma · 250 g por bolsa · Precios en COP · Tienda de demostración</footer>
  </main>;
}

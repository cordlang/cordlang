import { useState, useEffect } from "react";

export default function Catalog() {
  const [open, setOpen] = useState(true);
  const [notice] = useState(0);
  const [chosen, setChosen] = useState("");
  const [products, setProducts] = useState(null);
  const [error, setError] = useState(null);
  const [loading, setLoading] = useState(true);

  useEffect(() => {
    let active = true;
    fetch("/api/products.json")
      .then(r => {
        if (!r.ok) throw new Error(String(r.status));
        return r.json();
      })
      .then(data => { if (active) setProducts(data); })
      .catch(err => { if (active) setError(err); })
      .finally(() => { if (active) setLoading(false); });
    return () => { active = false; };
  }, []);

  return (
    <div className="flex flex-col gap-16 p-24">
      <h1 className="font-bold">Catalog</h1>
      <button className="btn" onClick={() => setOpen(!open)}>Toggle</button>
      {!!notice && <p>Offer</p>}
      {open ? (
        <>
          {loading && <p>Loading</p>}
          {error && <p>Try again</p>}
          {products?.map(item => item.active ? (
            <div key={item.id} className="card p-16">
              <h2 className="font-bold">{item.name}</h2>
              <p>{item.description}</p>
              <span className="text-muted">{item.price}</span>
              <button className="btn" onClick={() => setChosen(item.name)}>Choose</button>
            </div>
          ) : <p key={item.id}>Unavailable</p>)}
        </>
      ) : <p>Closed</p>}
      {chosen && <h3>{chosen}</h3>}
    </div>
  );
}

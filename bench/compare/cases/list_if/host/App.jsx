import { useEffect, useState } from "react";
import ListIf from "./components/ListIf.jsx";

export default function App() {
  const [items, setItems] = useState([]);
  const [selected, setSelected] = useState("none");

  useEffect(() => {
    fetch("/rows.json").then((r) => r.json()).then(setItems);
  }, []);

  return (
    <main>
      <ListIf items={items} selectItem={setSelected} />
      <p role="status">Selected: {selected}</p>
    </main>
  );
}

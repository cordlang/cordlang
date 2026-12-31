<script>
  import { onMount } from "svelte";
  import ListIf from "./components/ListIf.svelte";

  let items = $state([]);
  let selected = $state("none");
  onMount(async () => {
    const response = await fetch("/rows.json");
    items = await response.json();
  });
</script>

<main>
  <ListIf {items} selectItem={(id) => selected = id} />
  <p role="status">Selected: {selected}</p>
</main>

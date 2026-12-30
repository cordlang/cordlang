<script setup>
import { onMounted, ref } from "vue";
import ListIf from "./components/ListIf.vue";

const items = ref([]);
const selected = ref("none");
onMounted(async () => {
  const response = await fetch("/rows.json");
  items.value = await response.json();
});
</script>

<template>
  <main>
    <ListIf :items="items" :select-item="(id) => selected = id" />
    <p role="status">Selected: {{ selected }}</p>
  </main>
</template>

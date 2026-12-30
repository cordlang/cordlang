<script setup>
import { ref } from "vue";

defineProps({
  title: { type: String, default: "Items" },
  items: { type: Array, default: () => [] },
  selectItem: { type: Function, required: true },
});
const showHint = ref(1);
</script>

<template>
  <div class="flex flex-col gap-4 p-6">
    <h1 class="text-2xl font-bold">{{ title }}</h1>
    <p v-if="showHint" class="text-gray-500">Hint: click items</p>
    <div v-for="item in items" :key="item.id" class="flex gap-2 items-center">
      <span class="font-bold">{{ item.name }}</span>
      <button class="btn outline" @click="selectItem(item.id)">Select</button>
    </div>
  </div>
</template>

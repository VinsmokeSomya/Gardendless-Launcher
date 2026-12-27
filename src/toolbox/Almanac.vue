<!-- SPDX-License-Identifier: Apache-2.0 -->
<!-- The makers' Almanac: a list of all plants or zombies, and a page for each. -->
<template>
  <div ref="root" class="almanac">
    <KeepAlive><DirectoryPage v-if="!entity" /></KeepAlive>
    <EntityPage v-if="entity && active" :key="place.path" />
  </div>
</template>

<script setup lang="ts">
import { computed, nextTick, onActivated, onDeactivated, ref, watch } from 'vue';
import DirectoryPage from '@site/components/almanac-v2/AlmanacDirectoryPage.vue';
import EntityPage from '@site/components/almanac-v2/AlmanacEntityPage.vue';
import { buildAlmanacCatalog, getAlmanacDirectoryPath, getDerivedDirectoryEntities } from '@site/.vuepress/lib/almanac-data.mjs';
import { pages, place } from './Website';

const locale = { lang: 'en', pathPrefix: '/en' }, all = new Map<string, any>();
const directories = Object.fromEntries(['plant', 'zombie'].map(kind => {
  const catalog = buildAlmanacCatalog(kind, locale);
  for (const one of catalog) all.set(one.path, one);
  return [getAlmanacDirectoryPath(kind, '/en'), { kind, locale: 'en', entities: catalog.filter((one: any) => one.catalogRole === 'official'), derivedEntities: getDerivedDirectoryEntities(catalog) }];
}));

// The list stays as it was while one of its entries is shown, so its page is always there too.
let list = Object.values(directories)[0];
pages.find = path => {
  const almanacEntity = all.get(path);
  list = directories[path] ?? (almanacEntity && directories[almanacEntity.directoryPath]) ?? list;
  return { almanacDirectory: list, almanacEntity };
};
const entity = computed(() => all.get(place.path));

// A moving plant stops while another tool is shown.
const active = ref(true);
onActivated(() => { active.value = true; });
onDeactivated(() => { active.value = false; });

const root = ref<HTMLElement>();
let before = 0;   // where the list was scrolled to
watch(() => place.path, async (_, from) => {
  const box = root.value?.closest('.tool');
  if (!box) return;
  if (!all.has(from)) before = box.scrollTop;
  await nextTick();
  box.scrollTop = entity.value || directories[from] ? 0 : before;
}, { flush: 'pre' });
</script>

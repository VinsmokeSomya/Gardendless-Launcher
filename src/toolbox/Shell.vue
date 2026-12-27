<!-- SPDX-License-Identifier: Apache-2.0 -->
<!-- The frame of the Toolbox: the list of tools, the buttons above them, and Get Ready. The tools themselves are the makers' own. -->
<template>
  <aside>
    <button v-for="tool in TOOLS" :key="tool.id" :class="{ on: tool.id === current }" :disabled="!tool.page || !ready" @click="current = tool.id">{{ tool.name }}</button>
    <p v-if="version">For Gardendless {{ version }}</p>
  </aside>
  <main>
    <template v-if="ready">
      <header>
        <b>{{ TOOLS.find(tool => tool.id === current)!.name }}</b>
        <span role="status">{{ said }}</span>
        <template v-if="current === 'level'">
          <button @click="tell({ kind: 'open' })">Open...</button>
          <button @click="give('save')">Save</button>
          <button @click="give('save-as')">Save As...</button>
          <button class="go" @click="give('play')">Save and Play</button>
        </template>
      </header>
      <div class="tool"><component :is="page" v-if="page" :key="current" ref="shown" /></div>
    </template>
    <section v-else-if="asked" class="start">
      <h1>Get Ready</h1>
      <p>The Toolbox Takes the Plants, the Zombies and Their Pictures from Your Own Game, So That Everything Fits Your Version. For This, the Game Starts Once in the
        Background, without a Window or Sound. It Takes about a Minute.</p>
      <p>Your Save Is Not Touched. After That, the Toolbox Works without Internet and without the Game.</p>
      <p v-if="why" class="why">{{ why }}</p>
      <template v-if="part < 0"><button class="go" @click="begin">Get Ready</button></template>
      <template v-else>
        <div class="bar" role="progressbar" :aria-valuenow="Math.round(part * 100)" aria-valuemin="0" aria-valuemax="100"><i :style="{ width: `${part * 100}%` }" /></div>
        <p>{{ part ? `${Math.round(part * 100)} %` : 'Starting the Game...' }}</p>
        <button @click="tell({ kind: 'stop' })">Cancel</button>
      </template>
    </section>
  </main>
</template>

<script setup lang="ts">
import { defineAsyncComponent, ref, shallowRef, watch } from 'vue';
import { message } from 'ant-design-vue';
import { hear, tell } from './Host';
import { PICTURES } from './GameLists';

const TOOLS = [
  { id: 'level', name: 'Level Editor', page: defineAsyncComponent(() => import('@site/components/level-editor/App.vue')) },
  { id: 'keys', name: 'Keybind Editor' },
  { id: 'decoding', name: 'Plant Decoding Assistant' },
  { id: 'save', name: 'Save Editor' },
  { id: 'almanac', name: 'Almanac' }
] as { id: string; name: string; page?: object }[];

const current = ref('level'), ready = ref(false), asked = ref(false), version = ref(''), said = ref(''), why = ref(''), part = ref(-1);
const page = shallowRef<object>(), shown = ref<any>();

function begin() { why.value = ''; part.value = 0; tell({ kind: 'prepare' }); }

// The tools read the game's lists while they load, so the lists come first.
function start() {
  const lists = document.createElement('script');
  lists.src = new URL('../Lists.js', PICTURES).href;
  lists.onload = () => { ready.value = true; page.value = TOOLS.find(tool => tool.id === current.value)!.page; };
  lists.onerror = () => { asked.value = true; why.value = 'The Game\'s Lists Could Not Be Read. Please Get Ready Again.'; };
  document.head.append(lists);
}

function give(kind: 'save' | 'save-as' | 'play') {
  const { editor } = shown.value;
  if (editor.validationSummary.value.errors) { message.warning('The Level Still Has Mistakes. They Are Listed under Level.'); return; }
  tell({ kind, name: editor.draft.value.name || 'My Level', text: JSON.stringify(editor.serializeLevel(), null, 2) });
}

// A new level must not be saved over the one before. The editor begins a new document without anything to undo; a change or an Undo keeps it.
let opening = 0;   // until when a new document is the file that was opened: the editor may refuse a file
watch(() => shown.value?.editor?.draft.value, (now, before) => {
  const { canUndo, canRedo } = shown.value?.editor ?? {};
  if (!now || !before || canUndo.value || canRedo.value) return;
  tell({ kind: Date.now() < opening ? 'opened' : 'new' });
  opening = 0;
}, { flush: 'post' });

let forget = 0;
function say(text: string) { said.value = text; clearTimeout(forget); forget = window.setTimeout(() => { said.value = ''; }, 8000); }

hear(heard => {
  switch (heard.kind) {
    case 'state':
      version.value = heard.version;
      if (heard.tool) current.value = heard.tool;
      if (heard.ready && !ready.value) start();
      asked.value = !heard.ready;
      part.value = -1;
      break;
    case 'progress': part.value = Math.min(1, heard.at / heard.of); break;
    case 'failed': part.value = -1; why.value = heard.why; break;
    case 'opened': opening = Date.now() + 3000; shown.value.editor.handleUpload(new File([heard.text], heard.name)); break;
    case 'saved': say(`Saved: ${heard.name}`); break;
    case 'told': say(heard.text); break;
  }
});
tell({ kind: 'hello' });
</script>

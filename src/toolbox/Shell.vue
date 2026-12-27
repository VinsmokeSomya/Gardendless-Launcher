<!-- SPDX-License-Identifier: Apache-2.0 -->
<!-- The frame of the Toolbox: the list of tools, the buttons above them, and Get Ready. The tools themselves are the makers' own. -->
<template>
  <aside>
    <button v-for="tool in TOOLS" :key="tool.id" :class="{ on: tool.id === current }" :disabled="!tool.page || !ready" @click="go(tool.id)">{{ tool.name }}</button>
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
        <template v-if="current === 'keys' || current === 'save'">
          <button v-if="current === 'save'" @click="tell({ kind: 'my-save' })">Open My Save</button>
          <button @click="tell({ kind: 'open' })">Open...</button>
          <button :disabled="!texts[current]" @click="give('save-as')">Save As...</button>
          <button class="go" :disabled="!texts[current]" @click="give('play')">Use and Play</button>
        </template>
      </header>
      <!-- A tool keeps its work while another one is shown. -->
      <div class="tool"><KeepAlive><component :is="page" v-if="page" :key="current" :ref="hold" /></KeepAlive></div>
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
import { computed, defineAsyncComponent, ref, shallowReactive, watch } from 'vue';
import { message } from 'ant-design-vue';
import { hear, tell } from './Host';
import { PICTURES } from './GameLists';
import { visit } from './Website';

const TOOLS = [
  { id: 'level', name: 'Level Editor', page: defineAsyncComponent(() => import('@site/components/level-editor/App.vue')) },
  { id: 'keys', name: 'Keybind Editor', page: defineAsyncComponent(() => import('@site/components/keybind-editor/App.vue')) },
  { id: 'decoding', name: 'Plant Decoding Assistant', page: defineAsyncComponent(() => import('@site/components/plant-decoding/App.vue')) },
  { id: 'save', name: 'Save Editor', page: defineAsyncComponent(() => import('@site/components/save-editor/App.vue')) },
  { id: 'almanac', name: 'Almanac', page: defineAsyncComponent(() => import('./Almanac.vue')) }
] as { id: string; name: string; page?: object }[];

const current = ref('level'), ready = ref(false), asked = ref(false), version = ref(''), said = ref(''), why = ref(''), part = ref(-1);
const page = computed(() => ready.value ? TOOLS.find(tool => tool.id === current.value)!.page : undefined);
const made = shallowReactive<Record<string, any>>({});   // the tools that were shown already
// While a tool is still loading, something else stands in its place. What it gives us shows that it is there.
function hold(tool: any) { for (const [id, part] of [['level', 'editor'], ['keys', 'keys'], ['save', 'save']]) if (tool?.[part]) made[id] = tool; }

function go(id: string) { if (TOOLS.some(tool => tool.id === id && tool.page)) { current.value = id; tell({ kind: 'tool', tool: id }); } }

// The Almanac's own links, and those to it from the other tools.
document.addEventListener('click', event => {
  const path = (event.target as Element).closest?.('a')?.getAttribute('href');
  if (!path?.startsWith('/en/almanac/')) return;
  event.preventDefault();
  visit(path);
  if (current.value !== 'almanac') go('almanac');
}, true);

function begin() { why.value = ''; part.value = 0; tell({ kind: 'prepare' }); }

// The tools read the game's lists while they load, so the lists come first.
function start() {
  const lists = document.createElement('script');
  lists.src = new URL('../Lists.js', PICTURES).href;
  lists.onload = () => { (globalThis as any).GAME.version = version.value; ready.value = true; };
  lists.onerror = () => { asked.value = true; why.value = 'The Game\'s Lists Could Not Be Read. Please Get Ready Again.'; };
  document.head.append(lists);
}

// ----------------------------------------------------------------- the keys and the save

// What is in the two editors now, as it would be in a file; '' when nothing is open. And what of it is used or saved already.
const texts = computed<Record<string, string>>(() => {
  const { keys } = made.keys ?? {}, { save } = made.save ?? {}, player = { ...save?.finalData.value };
  for (const key of save?.legacySaveKeys ?? []) delete player[key];
  return { keys: keys ? JSON.stringify(keys.keybinds.value, null, '\t') : '', save: player.plantProps ? JSON.stringify(player, null, 2) : '' };
});
const kept = shallowReactive<Record<string, string>>({ keys: '', save: '' });
let mine: Record<string, string> = {};   // the player's keys, as the game has them

const unsaved = computed(() => ({
  keys: !!texts.value.keys && texts.value.keys !== kept.keys,
  save: !!texts.value.save && texts.value.save !== kept.save && made.save.save.history.value.length > 0
}));
watch(() => unsaved.value.keys || unsaved.value.save, is => tell({ kind: 'unsaved', is }));
function keep(tool: string) { kept[tool] = texts.value[tool]; if (tool === 'save') made.save.save.kept(); }

watch(() => !!made.keys, is => { if (is) tell({ kind: 'my-keys' }); });
watch(() => !!made.save, is => { if (is) tell({ kind: 'my-save' }); });

function openKeys(text: string) {
  const { actions, defaults, applyBindings } = made.keys.keys;
  let found: any;
  try { found = JSON.parse(text); } catch { /* said below */ }
  const used = actions.filter((action: string) => typeof found?.[action] === 'string');
  if (used.length) applyBindings({ ...defaults, ...Object.fromEntries(used.map((action: string) => [action, found[action]])) });
  else message.error('These Are No Keys of the Game.');
}

// ------------------------------------------------------------------------- the files

let asked_for = '';   // Save As or Use, until it is done
function give(kind: 'save' | 'save-as' | 'play') {
  if (current.value === 'level') {
    const { editor } = made.level;
    if (editor.validationSummary.value.errors) { message.warning('The Level Still Has Mistakes. They Are Listed under Level.'); return; }
    tell({ kind, name: editor.draft.value.name || 'My Level', text: JSON.stringify(editor.serializeLevel(), null, 2) });
    return;
  }
  const { save } = made.save ?? {}, { keys } = made.keys ?? {};
  let name = 'KeyBinds', text = texts.value[current.value];
  if (current.value === 'save') {
    const player = JSON.parse(text);
    save.validationErrors.value = save.checkSave(player);
    if (save.validationErrors.value.length) { message.error('This Save Still Has Mistakes. They Are Listed Above.'); return; }
    name = player.name || 'New Player';
  } else if (kind === 'play') {
    // Only what is different: the game may know keys that are not here.
    const now = keys.keybinds.value, before = { ...keys.defaults, ...mine };
    text = JSON.stringify(Object.fromEntries(keys.actions.filter((action: string) => now[action] !== before[action]).map((action: string) => [action, now[action]])));
  }
  asked_for = current.value;
  tell({ kind, name, text });
}

// A new level must not be saved over the one before. The editor begins a new document without anything to undo; a change or an Undo keeps it.
let opening = 0;   // until when a new document is the file that was opened: the editor may refuse a file
watch(() => made.level?.editor.draft.value, (now, before) => {
  const { canUndo, canRedo } = made.level?.editor ?? {};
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
    case 'opened': {
      const text = heard.text.replace(/^\uFEFF/, '');
      if (heard.tool === 'keys') openKeys(text);
      else if (heard.tool === 'save') made.save.save.handleUpload(new File([text], heard.name));
      else { opening = Date.now() + 3000; made.level.editor.handleUpload(new File([text], heard.name)); }
      break;
    }
    case 'keys': {
      const { keybinds, actions, defaults } = made.keys.keys;
      if (unsaved.value.keys && kept.keys) break;   // the player is still at work
      mine = heard.keys;
      keybinds.value = Object.fromEntries(actions.map((action: string) => [action, mine[action] ?? defaults[action]]));
      kept.keys = texts.value.keys;
      break;
    }
    case 'tool': if (ready.value) go(heard.tool); break;
    case 'used': say('Starting the Game...'); if (heard.tool !== 'level') keep(heard.tool); break;
    // The game may have changed both. What is used already is read again.
    case 'played':
      if (made.keys) tell({ kind: 'my-keys' });
      if (made.save && !unsaved.value.save && texts.value.save) tell({ kind: 'my-save' });
      break;
    case 'saved': say(`Saved: ${heard.name}`); if (asked_for && current.value !== 'level') keep(asked_for); asked_for = ''; break;
    case 'told': say(heard.text); break;
  }
});
tell({ kind: 'hello' });
</script>

// SPDX-License-Identifier: Apache-2.0
// Builds the page of the Toolbox: our frame and the makers' tools, without the lists and pictures of the game. scripts/build/Build-Toolbox.ps1 runs it in a folder where
// `site` is the makers' website.
import vue from '@vitejs/plugin-vue';
import { readFileSync, readdirSync } from 'node:fs';
import { resolve } from 'node:path';

const site = resolve(import.meta.dirname, 'site/src');
const change = (code, from, to, file) => {
  if (!code.includes(from)) throw new Error(`${file} has changed: "${from}" is not in it any more`);
  return code.replaceAll(from, to);
};

const theirs = {
  name: 'the-makers-tools',
  enforce: 'pre',
  resolveId: id => ({ 'virtual:template-names': '\0template-names', 'vuepress/client': '\0website' })[id],
  load(id) {
    if (id === '\0template-names') {
      const { templates } = JSON.parse(readFileSync(`${site}/components/game-data/raw/Levels/specials/templates.json`, 'utf8'));
      return `export default ${JSON.stringify(templates.map(({ level, ...name }) => name))}`;
    }
    // A part of their website: it shows what is in it.
    if (id === '\0website') return 'export const ClientOnly = (_, { slots }) => slots.default?.();';
    // The names of the keys for plants begin with "Plant_" in 0.16.31 and with "Game_" in later versions.
    if (/keybind-editor[\\/]locales[\\/]en\.json$/.test(id)) {
      const names = JSON.parse(readFileSync(id, 'utf8'));
      names.groups.Plant = 'Plants';
      for (const plant of ['BananaLauncher', 'MissileToe', 'Bamboozle', 'HollyKnight', 'IceShroom']) names.actions[`Plant_${plant}`] = names.actions[`Game_${plant}`];
      return JSON.stringify(names);
    }
    const own = { 'keybind-editor/KeyBinds.json': 'keys', 'plant-decoding/decoding-plants.json': 'puzzle', 'components/version.json': 'version' };
    const list = own[id.replaceAll('\\', '/').split('/').slice(-2).join('/')] ?? /game-data[\\/]((?:raw|indexes)[\\/].+)\.json$/.exec(id.split('?')[0])?.[1].replaceAll('\\', '/');
    if (list) return { code: `import { gameList } from ${JSON.stringify(resolve(import.meta.dirname, 'GameLists.ts'))};\nexport default gameList(${JSON.stringify(list)});`, moduleType: 'js' };
    // Their web statistics.
    if (/components[\\/]analytics\.ts$/.test(id)) return 'export const trackEvent = () => {};';
  },
  transform(code, id) {
    const file = id.split('?')[0].replaceAll('\\', '/');
    if (!file.startsWith(site.replaceAll('\\', '/')) || !/\.(ts|vue|mjs)$/.test(file)) return;
    // Pictures come from the game's folder. Those of objects are .webp there.
    code = code.replaceAll('/assets/image/', 'https://game.toolbox.example/image/').replace(/(objects\/object_[^`'"]*)\.png/g, '$1.webp').replace(/quiz-plants\/(\w+)\.png/g, 'plants/plants_$1_c.webp');
    code = code.replaceAll('./locales/*.json', './locales/en.json');   // the Toolbox is in English, like the launcher
    // Our Open, Save and Save and Play need the editor's own functions.
    if (file.endsWith('/level-editor/App.vue') && !id.includes('?')) code = change(code, 'const editor = useLevelEditor();', 'const editor = useLevelEditor();\ndefineExpose({ editor });', file);
    if (file.endsWith('/keybind-editor/App.vue') && !id.includes('?')) {
      const last = 'onMounted(() => window.addEventListener(';
      code = change(code, last, `defineExpose({ keys: { keybinds, actions, defaults, applyBindings } });\n${last}`, file);
    }
    if (file.endsWith('/save-editor/App.vue') && !id.includes('?')) {
      const last = 'const saveArchive = () => {', kept = 'kept: () => { cleanSnapshot = snapshot(); }';
      code = change(code, last, `defineExpose({ save: { handleUpload, checkSave, finalData, history, validationErrors, legacySaveKeys, ${kept} } });\n${last}`, file);
      code = change(code, "getAlmanacEntityPath('plant', selectPlantValue.value, String(i18nLanguage))", 'null', file);   // a page of their website
      code = change(code, "code === 'chooser' ?", "code === 'chooser' || code === 'epic' ?", file);   // the extra worlds have no lawn of their own
      // Without a value it says what to choose.
      code = change(code, 'v-model:value="selectPlantValue" show-search', `:value="selectPlantValue || undefined" @update:value="value => selectPlantValue = value ?? ''" show-search`, file);
      // As many coins and gems as the cheat window allows, and only whole numbers.
      code = change(code, 'v-model:value="archiveData[field]" :min="0"', `v-model:value="archiveData[field]" :min="0" :max="field === 'gem' ? 9999999 : 999999999" :precision="0"`, file);
    }
    return code;
  },
  // The licenses of all packages that are really in the page.
  generateBundle() {
    const packages = new Set([...this.getModuleIds()].map(id => /.*[\\/]node_modules[\\/](?:@[^\\/]+[\\/])?[^\\/]+/.exec(id)?.[0]).filter(Boolean));
    const texts = [...packages].sort().map(folder => {
      const { name, version, license } = JSON.parse(readFileSync(`${folder}/package.json`, 'utf8')), file = readdirSync(folder).find(f => /^licen[sc]e/i.test(f));
      return `${'='.repeat(100)}\n${name} ${version} (${license})\n\n${file ? readFileSync(`${folder}/${file}`, 'utf8').trim() : ''}\n`;
    });
    const head = 'The tools are from the website of PvZ2 Gardendless, https://github.com/Gzh0821/pvzg_site, Apache License 2.0. We changed how they get their lists and pictures.\nThey use these packages:\n\n';
    this.emitFile({ type: 'asset', fileName: 'Licenses.txt', source: head + texts.join('\n') });
  }
};

export default {
  base: './',
  plugins: [theirs, vue()],
  resolve: { alias: { '@site': site } },
  worker: { format: 'es', rolldownOptions: { output: { entryFileNames: '[name].js' } } },
  build: {
    outDir: 'page', target: 'chrome120', modulePreload: false, chunkSizeWarningLimit: 5000,
    rolldownOptions: { output: { entryFileNames: '[name].js', chunkFileNames: '[name].js', assetFileNames: '[name][extname]' } }
  }
};

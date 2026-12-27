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

// Their Almanac takes its lists from files and its icons from their website. Ours are from the game.
const LISTS = JSON.stringify(resolve(import.meta.dirname, 'GameLists.ts'));
function almanac(code, file, id) {
  const name = file.split('/').at(-1), swap = (...pairs) => pairs.reduce((all, [from, to]) => change(all, from, to, file), code);
  if (name === 'almanac-data.mjs') return swap(
    ["import { createHash } from 'node:crypto';\nimport { readFileSync, existsSync } from 'node:fs';\nimport { fileURLToPath } from 'node:url';",
      `import { gameList, familyIcon, statIcon } from ${LISTS};\nimport plantNames from '../../components/plantsAlmanac/i18n.json';\nimport zombieNames from '../../components/zombiesAlmanac/i18n.json';`],
    ["const readJson = (relativePath) => JSON.parse(readFileSync(new URL(relativePath, import.meta.url), 'utf8'));", "const readJson = path => gameList(/raw.*(?=\\.json)/.exec(path)[0]);"],
    ["readJson('../../components/plantsAlmanac/i18n.json')", 'plantNames'], ["readJson('../../components/zombiesAlmanac/i18n.json')", 'zombieNames'],
    // Only their view for developers needs these.
    ['const DEVELOPER_PAYLOAD_CATALOG = createDeveloperPayloadCatalog();', "const DEVELOPER_PAYLOAD_CATALOG = { entryMap: { get: () => ({ url: '' }) } };"],
    ['imageExists: existsSync(getImageFile(image)),', ''],
    ["icon: labelEntry?.icon ?? '',", 'icon: statIcon(kind, type),'],
    ["icon: `/assets/wikicon/${familyIconName || 'None'}_familyicon.webp`,", 'icon: familyIcon(familyCode),']);
  if (name === 'AlmanacDirectoryPage.vue') return id.includes('?') ? code : swap(['<img src="/assets/wikicon/All_familyicon.webp" alt="" width="42" height="42">', `<img src="https://game.toolbox.example/image/stat/FAMILY.webp" alt="" width="42" height="42">`]);
  if (name === 'plant-animation-player.js') return swap(
    ["import lightTextureUrl from './assets/plant-food-light/texture.png';", `import { figureFolder } from ${LISTS};`],
    ['`${assetRoot}/${name}`', 'figureFolder(name)'], ['/texture.png`', '/texture.webp`'],
    ['readImage(lightTextureUrl, signal)', "loadRigAssets('plant-food-light')"],
    // The game's figures are made with 30 pictures a second. More only costs power.
    ['app.ticker.add(ticker => {', 'app.ticker.maxFPS = 30;\n    app.ticker.add(ticker => {']);
  if (name === 'plant-snow-pea-ice.js') return swap(["import baseUrl from './assets/snow-pea-ice/base.png';", "const baseUrl = 'https://game.toolbox.example/image/control/ice-ground.webp';"],
    ["import iceUrl from './assets/snow-pea-ice/ice.png';", "const iceUrl = 'https://game.toolbox.example/image/control/ice.webp';"]);
  if (name === 'plant-animation-effects.js') return swap(['factory.parseDragonBonesData(lightSkeleton, key);', 'factory.parseDragonBonesData(light[0], key);'], ['factory.parseTextureAtlasData(lightAtlas, texture, key);', 'factory.parseTextureAtlasData(light[1], texture, key);'],
    ['createPlantFoodLight(PIXI, factory, stage, image, position, scale) {', 'createPlantFoodLight(PIXI, factory, stage, light, position, scale) {\n  const image = light[2];']);
  // The pictures on their buttons: the game has the same ones.
  if (name === 'PlantAnimation.vue' || name === 'AlmanacEntityPage.vue') {
    const same = { attack: 'stat/DAMAGE', block: 'stat/TOUGHNESS' }, wiki = { 'Special2I': 'stat/SPECIAL', 'Fila-mint_familyicon': 'family/Electricity', 'Appease-mint_familyicon': 'family/Peashooter' };
    return code.replace(/controlsPath \+ '([\w-]+)\.(?:png|webp)'/g, (_, button) => `controlsPath + '${same[button] ?? `control/${button}`}.webp'`)
      .replace("const controlsPath = '/assets/almanac-animation/controls/';", "const controlsPath = 'https://game.toolbox.example/image/';")
      .replace(/\/assets\/almanac-animation\/controls\/(\w+)\.webp(?=')/g, (all, button) => button === 'action' ? all : `https://game.toolbox.example/image/control/${button}.webp`)
      .replace(/\/assets\/wikicon\/([\w-]+)\.webp(?=')/g, (_, icon) => `https://game.toolbox.example/image/${wiki[icon]}.webp`)
      .replace('class="form-cycle" :aria-label="formLabel"', 'class="form-cycle" :aria-label="formLabel" :title="formLabel"');
  }
  return code;
}

const theirs = {
  name: 'the-makers-tools',
  enforce: 'pre',
  resolveId: id => id === 'virtual:template-names' ? '\0template-names' : null,
  load(id) {
    if (id === '\0template-names') {
      const { templates } = JSON.parse(readFileSync(`${site}/components/game-data/raw/Levels/specials/templates.json`, 'utf8'));
      return `export default ${JSON.stringify(templates.map(({ level, ...name }) => name))}`;
    }
    // The advertisements of their website, and its view for developers, which has a switch of its own.
    if (/almanac-v2[\\/](AdSenseUnit|AlmanacDeveloperPanel)\.vue$/.test(id)) return '<template><!-- --></template>';
    // A picture that is part of their code. Ours is cut out of the game too.
    if (/plant-food-light[\\/](atlas|skeleton)\.json$/.test(id)) return { code: 'export default null;', moduleType: 'js' };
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
    if (!file.startsWith(site.replaceAll('\\', '/')) || !file.includes('/components/') && !file.endsWith('/almanac-data.mjs') || !/\.(ts|vue|m?js)$/.test(file)) return;
    code = code.replaceAll('\r\n', '\n');   // Git may have written them the Windows way
    // Pictures come from the game's folder. Those of objects are .webp there.
    code = code.replaceAll('/assets/image/', 'https://game.toolbox.example/image/').replace(/(objects\/object_[^`'"]*)\.png/g, '$1.webp').replace(/quiz-plants\/(\w+)\.png/g, 'plants/plants_$1_c.webp');
    code = code.replaceAll('./locales/*.json', './locales/en.json');   // the Toolbox is in English, like the launcher
    code = almanac(code, file, id);
    // Our Open, Save and Save and Play need the editor's own functions.
    if (file.endsWith('/level-editor/App.vue') && !id.includes('?')) code = change(code, 'const editor = useLevelEditor();', 'const editor = useLevelEditor();\ndefineExpose({ editor });', file);
    if (file.endsWith('/keybind-editor/App.vue') && !id.includes('?')) {
      const last = 'onMounted(() => window.addEventListener(';
      code = change(code, last, `defineExpose({ keys: { keybinds, actions, defaults, applyBindings } });\n${last}`, file);
    }
    if (file.endsWith('/save-editor/App.vue') && !id.includes('?')) {
      const last = 'const saveArchive = () => {', kept = 'kept: () => { cleanSnapshot = snapshot(); }';
      code = change(code, last, `defineExpose({ save: { handleUpload, checkSave, finalData, history, validationErrors, legacySaveKeys, ${kept} } });\n${last}`, file);
      code = change(code, "code === 'chooser' ?", "code === 'chooser' || code === 'epic' ?", file);   // the extra worlds have no lawn of their own
      // Without a value it says what to choose.
      code = change(code, 'v-model:value="selectPlantValue" show-search', `:value="selectPlantValue || undefined" @update:value="value => selectPlantValue = value ?? ''" show-search`, file);
      // As many coins and gems as the cheat window allows, and only whole numbers.
      code = change(code, 'v-model:value="archiveData[field]" :min="0"', `v-model:value="archiveData[field]" :min="0" :max="field === 'gem' ? 9999999 : 999999999" :precision="0"`, file);
    }
    return code;
  },
  // The licenses of all packages that are really in the page.
  generateBundle(_, bundle) {
    // The ring around their buttons is a picture on their website; Toolbox.css draws one.
    for (const file of Object.values(bundle)) if (file.fileName.endsWith('.css')) file.source = String(file.source).replace(/url\([^)]*action-ring\.webp['"]?\)[^,;}]*,?/g, '');
    const packages = new Set([...this.getModuleIds()].map(id => /.*[\\/]node_modules[\\/](?:@[^\\/]+[\\/])?[^\\/]+/.exec(id)?.[0]).filter(Boolean));
    const texts = [...packages].sort().map(folder => {
      const { name, version, license } = JSON.parse(readFileSync(`${folder}/package.json`, 'utf8')), file = readdirSync(folder).find(f => /^licen[sc]e/i.test(f));
      return `${'='.repeat(100)}\n${name} ${version} (${license})\n\n${file ? readFileSync(`${folder}/${file}`, 'utf8').trim() : ''}\n`;
    });
    const head = 'The tools are from the website of PvZ2 Gardendless, https://github.com/Gzh0821/pvzg_site, Apache License 2.0. We changed how they get their lists and pictures.\nThey use these packages:\n\n';
    texts.push(`${'='.repeat(100)}\nPixiJS 8.9.2 and DragonBonesJS (MIT)\n\n${readFileSync(`${site}/.vuepress/public/assets/almanac-animation/vendor/LICENSE.txt`, 'utf8').trim()}\n`);
    this.emitFile({ type: 'asset', fileName: 'Licenses.txt', source: head + texts.join('\n') });
  }
};

export default {
  base: './',
  plugins: [theirs, vue()],
  resolve: { alias: { '@site': site, 'vuepress/client': resolve(import.meta.dirname, 'Website.ts') } },
  worker: { format: 'es', rolldownOptions: { output: { entryFileNames: '[name].js' } } },
  build: {
    outDir: 'page', target: 'chrome120', modulePreload: false, chunkSizeWarningLimit: 5000,
    rolldownOptions: { output: { entryFileNames: '[name].js', chunkFileNames: '[name].js', assetFileNames: '[name][extname]' } }
  }
};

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
  resolveId: id => id === 'virtual:template-names' ? '\0template-names' : null,
  load(id) {
    if (id === '\0template-names') {
      const { templates } = JSON.parse(readFileSync(`${site}/components/game-data/raw/Levels/specials/templates.json`, 'utf8'));
      return `export default ${JSON.stringify(templates.map(({ level, ...name }) => name))}`;
    }
    const list = /game-data[\\/]((?:raw|indexes)[\\/].+)\.json$/.exec(id.split('?')[0])?.[1].replaceAll('\\', '/');
    if (list) return { code: `import { gameList } from ${JSON.stringify(resolve(import.meta.dirname, 'GameLists.ts'))};\nexport default gameList(${JSON.stringify(list)});`, moduleType: 'js' };
    // Their web statistics.
    if (/components[\\/]analytics\.ts$/.test(id)) return 'export const trackEvent = () => {};';
  },
  transform(code, id) {
    const file = id.split('?')[0].replaceAll('\\', '/');
    if (!file.startsWith(site.replaceAll('\\', '/')) || !/\.(ts|vue|mjs)$/.test(file)) return;
    // Pictures come from the game's folder. Those of objects are .webp there.
    code = code.replaceAll('/assets/image/', 'https://game.toolbox.example/image/').replace(/(objects\/object_[^`'"]*)\.png/g, '$1.webp');
    // Our Open, Save and Save and Play need the editor's own functions.
    if (file.endsWith('/level-editor/App.vue') && !id.includes('?')) code = change(code, 'const editor = useLevelEditor();', 'const editor = useLevelEditor();\ndefineExpose({ editor });', file);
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
  build: {
    outDir: 'page', target: 'chrome120', modulePreload: false, chunkSizeWarningLimit: 5000,
    rolldownOptions: { output: { entryFileNames: '[name].js', chunkFileNames: '[name].js', assetFileNames: '[name][extname]' } }
  }
};

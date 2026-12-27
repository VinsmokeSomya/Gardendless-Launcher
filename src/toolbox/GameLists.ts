// SPDX-License-Identifier: Apache-2.0
// The makers' tools import lists of the game as files. Ours come from the player's own game (src/look/Read.js), so that they always fit its version. The build
// lets each of those imports ask here (vite.config.mjs). A few lists are not in the game as they are; they are made here from those that are.
import objectNames from '@site/components/game-data/overrides/board-object-overrides.json';
import templateNames from 'virtual:template-names';

type List = any;
const game = () => (globalThis as any).GAME as { version: string; lists: Record<string, List>; levels: Record<string, List>; keys: List; puzzle: List; figures: Record<string, string> };
export const PICTURES = 'https://game.toolbox.example/image/';
const FIGURES = 'https://game.toolbox.example/figure';
// Some plants share a figure: then it is in the folder of the first one.
export const figureFolder = (name: string) => `${FIGURES}/${game().figures[name] ?? game().figures[name.replace('-', '_')] ?? name}`;

// What can stand on the board, as scripts/build-level-editor-board-objects.mjs of the makers' website does it.
function boardObjects() {
  const sources: Record<string, [string, string]> = { TilesFeatures: ['Tiles', 'InitialGridItemProperties'], TombstonesFeatures: ['Tombstones', 'GravestoneProperties'] };
  return (objectNames as List).items.flatMap(({ code, name, category, source, advanced }: List) => {
    const image = `${PICTURES}objects/object_${code}.webp`, more = advanced === undefined ? {} : { advanced };
    if (!sources[source]) return [{ code, name, category, exportClass: source, source, ...more, image }];
    const [list, exportClass] = sources[source], feature = game().lists[`Features/${source}`][list].find((f: List) => f.CODENAME === code);
    return feature ? [{ code, name, category, exportClass, props: feature.PROPS, res: feature.RES, source, ...more, image }] : [];
  });
}

// The icon beside a value in the Almanac. The game's sheet has fewer icons than there are values.
const STATS = ['AREA', 'ARMINGTIME', 'COOLDOWN', 'DAMAGE', 'FAMILY', 'PLANTFOOD', 'RANGE', 'SPEED', 'SUNCOST', 'SUNPRODUCTION', 'TOUGHNESS'];
export function statIcon(kind: string, type: string) {
  const name = ({ RECHARGE: 'COOLDOWN', DURATION: 'COOLDOWN', GROWTIME: 'ARMINGTIME' } as Record<string, string>)[type] ?? type;
  return `${PICTURES}stat/${kind === 'zombie' && name === 'TOUGHNESS' ? 'TOUGHNESS_ZOMBIE' : STATS.includes(name) ? name : 'SPECIAL'}.webp`;
}
// "Nope" is a plant without a family.
const NO_FAMILY = `data:image/svg+xml,${encodeURIComponent('<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 40 40"><circle cx="20" cy="20" r="17" fill="#3b3327" stroke="#a99f86" stroke-width="3"/><path d="M12 20h16" stroke="#a99f86" stroke-width="4"/></svg>')}`;
export const familyIcon = (code: string) => code === 'Nope' ? NO_FAMILY : `${PICTURES}family/${code}.webp`;

function specialOptions() {
  const all = (list: string) => game().lists[`Objects/${list}`].objects as List[];
  return {
    bossTypes: all('ZombieTypes').filter(o => o.objclass === 'ZombieType' && /^(zombossmech|kongfu_boss)/.test(o.objdata.ZombieBasedOn ?? '')),
    plantTypes: all('PlantTypes').filter(o => o.objclass === 'PlantType').map(o => ({ aliases: o.aliases, base: o.objdata.PlantBasedOn })),
    sharedObjects: all('LevelModules').filter(o => o.aliases?.includes('SkyCityShipDefault'))
  };
}

export function gameList(path: string): List {
  if (path === 'version') return { gameVersion: game().version };
  if (path === 'keys') return game().keys;
  if (path === 'puzzle') return game().puzzle;
  const endless = /^raw\/Levels\/endless\/(.+)$/.exec(path)?.[1];
  if (endless === 'version') return {};
  if (endless) return game().levels[`${endless}_dangerroom`];
  if (path === 'raw/Levels/specials/templates') return { templates: templateNames.map((t: List) => ({ ...t, level: game().levels[t.id.replace('.json', '')] })).filter((t: List) => t.level) };
  if (path === 'raw/Levels/specials/options') return specialOptions();
  if (path === 'indexes/board-objects') return boardObjects();
  return game().lists[path.replace('raw/', '')];
}

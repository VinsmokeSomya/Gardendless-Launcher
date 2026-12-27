// SPDX-License-Identifier: Apache-2.0
// The save, inside the game. It runs before the game's own code, so the game reads what is written here:
//
//   1. puts the player's wishes from the cheat window into the save, once, after sending the launcher a copy of the old one,
//   2. sends the launcher the save whenever it has changed, for the cheat window and the copies,
//   3. the first time a version of the game runs: sends its worlds, plants and pictures, so that the launcher needs none of its own.
//
//   4. gives the game the keys from the Keybind Editor, once,
//   5. opens the game in full screen, when the player chose that in the Options.
//
// The launcher writes these lines above this file:   const WISH = ... or null;   const KEYS = ... or null;   const WANTS_DATA = true or false;
//                                              const FULL_SCREEN = true or false;
(() => {
    if (!location.href.includes('renderer/index.html') || typeof tellLauncher !== 'function') return;
    const SAVE = 'PvZ2_PlayerProperties', SETTINGS = 'PvZ2_Settings', DONE = 'GardendlessLauncher_Done', KEYS_DONE = 'GardendlessLauncher_Keys';
    const LOCKED = 0, FINISHED = 4, OBTAINED = 2;   // the game's own numbers for a level, and for a plant or an upgrade
    const tell = message => tellLauncher(JSON.stringify(message));
    const read = (name, otherwise) => { try { return JSON.parse(localStorage.getItem(name)) ?? otherwise; } catch { return otherwise; } };

    const players = () => { const list = read(SAVE, []); return Array.isArray(list) ? list : []; };
    const index = list => { const i = Number(read(SETTINGS, {}).PlayerIndex); return i >= 0 && i < list.length ? i : 0; };

    // The game leaves full screen once before its first picture. That one time it stays as it is. When the game loads its page again, the player
    // may have chosen the window in the meantime, so full screen is asked for only once.
    if (FULL_SCREEN) {
        const ASKED = 'GardendlessLauncher_FullScreen';
        if (!sessionStorage.getItem(ASKED)) window.electronAPI?.fullScreen?.();
        sessionStorage.setItem(ASKED, '1');
        const waiting = setInterval(() => {
            if (typeof cc === 'undefined' || !cc.director || !cc.Director) return;
            clearInterval(waiting);
            cc.director.once(cc.Director.EVENT_BEFORE_SCENE_LAUNCH, () => {
                const api = cc.js.getClassByName('ElectronAPI'), leave = api?.window;
                if (leave) api.window = () => { api.window = leave; };
            });
        }, 5);
    }

    // ------------------------------------------------------------------ the wishes

    function grant(player, wish) {
        const set = (list, name, progress) => {
            const all = player[list] ??= {};
            (all[name] ??= {}).progress = progress;
        };
        for (const [level, won] of Object.entries(wish.levels ?? {})) set('levelProps', level, won ? FINISHED : LOCKED);
        for (const [plant, has] of Object.entries(wish.plants ?? {})) set('plantProps', plant, has ? OBTAINED : LOCKED);
        for (const [upgrade, has] of Object.entries(wish.upgrades ?? {})) set('player_upgrades', upgrade, has ? OBTAINED : LOCKED);
        for (const [world, open] of Object.entries(wish.worlds ?? {})) ((player.worldProps ??= {})[world] ??= {}).unlocked = open;
        if (Number.isSafeInteger(wish.coins)) player.coin = wish.coins;
        if (Number.isSafeInteger(wish.gems)) player.gem = wish.gems;
        if (wish.worlds && Object.values(wish.worlds).some(Boolean)) {
            // A player who has not finished the tutorial would be sent back into it from every world.
            for (const level of ['tutorial1', 'tutorial2', 'tutorial3', 'tutorial4']) set('levelProps', level, FINISHED);
            Object.assign(player.features ??= {}, { feature_worldmap: true, feature_coins: true, feature_plantfood: true, feature_almanac: true });
            player.forceLevel = '';
        }
    }

    // A wish has a number, and the save remembers the last one: when the game loads its page again, or the launcher was ended too early, it is
    // not granted twice.
    if (WISH && localStorage.getItem(DONE) !== WISH.id) {
        try {
            const list = players(), i = index(list);
            if (list[i] || WISH.replace) {
                if (list[i]) tell({ kind: 'before', player: list[i] });
                if (WISH.replace) list[i] = WISH.replace;   // an old copy that the player brings back
                grant(list[i], WISH);
                localStorage.setItem(SAVE, JSON.stringify(list));
                localStorage.setItem(DONE, WISH.id);
            }
        } catch (error) { console.warn(`[save] ${error.message}`); tell({ kind: 'failed', why: error.message }); }
    }
    // The game's program writes the save to the disk some seconds later. Until then the launcher keeps the wish: after a power cut it is granted again.
    if (WISH && localStorage.getItem(DONE) === WISH.id) {
        const granted = () => tell({ kind: 'granted', id: WISH.id });
        setTimeout(granted, 10000);
        addEventListener('beforeunload', granted);
    }

    // ------------------------------------------------------------------- the copies

    // The game writes its save very often, mostly without a change.
    let sent = '';
    function send() {
        const keys = read(SETTINGS, {}).KeyBinds, text = localStorage.getItem(SAVE) + JSON.stringify(keys), list = text === sent ? [] : players();
        if (!list.length) return;
        sent = text;
        tell({ kind: 'save', index: index(list), players: list, keys });
    }
    send();
    setInterval(send, 5000);
    addEventListener('beforeunload', send);
    addEventListener('pagehide', send);

    // ------------------------------------------------------- worlds, plants, pictures

    // How many main levels PvZ2 itself has in each of its worlds. "Skip the Original Game" counts these as won. Later levels, such as the
    // expansion of Ancient Egypt after level 25, and the worlds that are not here are left to be played.
    // The numbers are those of the table in the PvZ wiki (plantsvszombies.wiki.gg, "Plants vs. Zombies 2"), read on December 27, 2026.
    const ORIGINAL = { egypt: 25, pirate: 25, cowboy: 25, future: 25, dark: 20, beach: 32, iceage: 30, lostcity: 32, eighties: 32, dino: 32, modern: 34 };

    const get = async name => System.import(`chunks:///_virtual/${name}.ts`);

    // The way through a world is a tree of places: levels, plants, upgrades, gift boxes and doors to a quest. For each place, the one before it.
    function readWay(places, begin) {
        const find = node => places.findIndex(place => place === node || place.islandNode === node);
        const from = new Map([[begin, -1]]), queue = [begin];
        while (queue.length) {
            const i = queue.shift();
            for (const next of [places[i].nextIsland, ...places[i].otherNextIslands ?? []]) {
                const k = next ? find(next) : -1;
                if (k >= 0 && !from.has(k)) { from.set(k, i); queue.push(k); }
            }
        }
        return from;
    }

    // Main levels are the ones with a plain number on the map. For each plant and upgrade we need the last main level on the way to it, or the
    // side level right before it. Side levels are extra levels such as "20-1", and those of the plant quests: a door in the world leads to
    // them, and they are on a map of their own.
    function readWorld(map, quests, Kind, Upgrade) {
        const places = map.levelIslands, from = readWay(places, 0), doors = [];
        const number = place => place.islandDisplay === Kind.level && place.levelJsonsID?.length && /^\d+$/.test(place.levelNodeName.trim()) ? +place.levelNodeName : 0;
        const world = { levels: [], sides: [], plants: [], upgrades: [] }, side = new Map();   // a place's number in `sides`
        const add = (place, after) => world.sides.push({ ids: place.levelJsonsID ?? [], after }) - 1;
        const before = (way, i, good) => { for (let k = way.get(i); k >= 0; k = way.get(k)) if (good(k)) return k; return -1; };
        const main = i => { const k = before(from, i, k => number(places[k])); return k < 0 ? 0 : number(places[k]); };
        for (const i of from.keys()) {   // in the order of the way, so what is before a place is known already
            const place = places[i], own = number(place), level = place.islandDisplay === Kind.level;
            if (own) { world.levels[own - 1] = place.levelJsonsID; continue; }
            if (level) { side.set(i, add(place, main(i))); continue; }
            const k = before(from, i, k => number(places[k]) || side.has(k)), comes = side.has(k) ? { level: 0, after: main(i), side: side.get(k) } : { level: main(i) };
            if (place.islandDisplay === Kind.plant) world.plants.push({ id: place.plantDisplayed, ...comes });
            else if (place.islandDisplay === Kind.upgrade) world.upgrades.push({ id: Upgrade[place.upgradeDisplayed], level: comes.level });
            else if (place.islandDisplay === Kind.epicPortal) doors.push([place.epicLevelJsonsID ?? [], main(i)]);
        }
        for (const [first, after] of doors) {
            const begin = quests?.levelIslands.findIndex(place => place.levelJsonsID?.some(id => first.includes(id))) ?? -1;
            if (begin < 0) { console.warn(`[save] no quest for ${first}`); continue; }
            const way = readWay(quests.levelIslands, begin), won = new Map();
            for (const i of way.keys()) {
                const place = quests.levelIslands[i];
                if (place.islandDisplay === Kind.level) won.set(i, add(place, after));
                else if (place.islandDisplay === Kind.plant) world.plants.push({ id: place.plantDisplayed, level: 0, after, side: won.get(before(way, i, k => won.has(k))) ?? 0 });
            }
        }
        if (!world.levels.length || Array.from(world.levels).some(level => !level)) throw new Error('its main levels are not all there');
        return world;
    }

    async function readData() {
        const [{ plants }, { AllPlayerProperties, WorldMapSceneDisplayEnum: Worlds }, { islandDisplayEnum: Kind }, { MultiLanguage }, { UpgradeEnum }] =
            await Promise.all(['Plants', 'PlayerProperties', 'WorldMap', 'MultiLanguage', 'Trophies'].map(get));
        const load = path => new Promise(done => cc.resources.load(path, (error, asset) => done(error ? null : asset)));
        const names = MultiLanguage.lyrics?.WorldMapScene?.World ?? {}, data = { kind: 'data', worlds: [], plants: [], sheet: '' };

        // Every world of the map except the first page and the extra ones ("epic"), in the game's order.
        for (const code of Object.keys(Worlds).filter(key => isNaN(key) && !/^(chooser|epic|amount)/.test(key))) {
            const file = { iceage: 'Iceage', lostcity: 'LostCity' }[code] ?? code[0].toUpperCase() + code.slice(1);
            const prefab = await load(`worldmaps/${file}WORLDMAP`);
            if (!prefab) continue;
            const questPrefab = await load(`worldmaps/epic/Epic${file}WORLDMAP`), node = cc.instantiate(prefab), questNode = questPrefab && cc.instantiate(questPrefab);
            try {
                const world = readWorld(node.getComponent('WorldMap'), questNode?.getComponent('WorldMap'), Kind, UpgradeEnum);
                const known = Object.keys(names).find(key => key.toLowerCase() === code);
                data.worlds.push({ id: Worlds[code], name: names[known]?.Name?.en ?? file, always: AllPlayerProperties.StartingWorlds.includes(Worlds[code]), original: ORIGINAL[code] ?? 0, ...world });
            } catch (error) { console.warn(`[save] ${code}: ${error.message}`); }
            node.destroy();
            questNode?.destroy();
        }

        // The plants in the game's order, and a sheet with their pictures, 56 by 48 each, 16 in a row.
        const WIDE = 56, HIGH = 48, ROW = 16, order = plants.defaultPlantChooserOrder;
        const icon = plants.getPlantIcon(cc.director.getScene().getChildByName('Canvas')), atlas = icon.plantDB.dragonAtlasAsset;
        icon.node.destroy();
        const parts = new Map(JSON.parse(atlas.atlasJson).SubTexture.map(part => [part.name.toLowerCase(), part]));
        const canvas = Object.assign(document.createElement('canvas'), { width: WIDE * ROW, height: HIGH * Math.ceil(order.length / ROW) }), pen = canvas.getContext('2d');
        pen.imageSmoothingQuality = 'high';
        const other = { blastberry: 'blastberryvine', darkmatterdragonfruit: 'darkmatter' };   // two pictures have a name of their own
        order.forEach((code, i) => {
            const plant = plants.getPlantFeature(plants.getPlantEnumByCodename(code));
            const part = parts.get(plant._CARDSPRITENAME?.toLowerCase()) ?? parts.get(code.toLowerCase()) ?? parts.get(other[code]);
            data.plants.push({ id: plant.ID, code, name: plant.NAME?.en ?? code, start: plant.OBTAINWORLD === 'frontyard' });
            if (!part) return;
            const scale = Math.min((WIDE - 2) / part.width, (HIGH - 2) / part.height, 1), w = part.width * scale, h = part.height * scale;
            pen.drawImage(atlas.texture.image.data, part.x, part.y, part.width, part.height, i % ROW * WIDE + (WIDE - w) / 2, Math.floor(i / ROW) * HIGH + (HIGH - h) / 2, w, h);
        });
        data.sheet = canvas.toDataURL('image/png').split(',')[1];
        tell(data);
    }

    // The keys are set in the running game: a new player has no settings before that, and the game would not make good ones out of ours.
    async function useKeys() {
        const { KeyListener } = await get('KeyListener'), settings = read(SETTINGS, {});
        KeyListener.KeyBinds = settings.KeyBinds = { ...KeyListener.KeyBinds, ...settings.KeyBinds, ...KEYS.keys };
        localStorage.setItem(SETTINGS, JSON.stringify(settings));
        localStorage.setItem(KEYS_DONE, KEYS.id);
        send();
    }
    if (KEYS && localStorage.getItem(KEYS_DONE) !== KEYS.id) {
        const waiting = setInterval(() => {
            if (typeof cc === 'undefined' || cc.director?.getScene()?.name !== 'mainScene' || !localStorage.getItem(SETTINGS)) return;
            clearInterval(waiting);
            useKeys().catch(error => tell({ kind: 'failed', why: `keys: ${error.message}` }));
        }, 100);
    }

    if (WANTS_DATA) {
        const waiting = setInterval(() => {
            if (typeof cc === 'undefined' || cc.director?.getScene()?.name !== 'mainScene') return;
            clearInterval(waiting);
            readData().catch(error => { console.warn(`[save] ${error.message}`); tell({ kind: 'failed', why: error.message }); });
        }, 500);
    }
})();

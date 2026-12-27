/* SPDX-License-Identifier: Apache-2.0 */
/* Runs in a hidden start of the game (Get Ready). It takes the lists and pictures that the Toolbox needs from the game itself, so that our download has none of
 * them, and gives them to the launcher as files. This start has a save folder of its own and nobody plays in it, because a part that the game cannot draw alone
 * would stop its drawing. */
(() => {
    if (!location.href.includes('renderer/index.html') || typeof tellLauncher !== 'function') return;
    const tell = message => tellLauncher(JSON.stringify(message));
    const get = name => System.import(`chunks:///_virtual/${name}.ts`);
    const load = (path, type) => new Promise(done => cc.resources.load(path, type, (error, asset) => done(error ? null : asset)));
    const picture = (path, canvas, quality) => tell({ kind: 'file', path, base64: canvas.toDataURL('image/webp', quality).split(',')[1] });
    const failed = [];

    // The levels that the editor offers as a start: the endless ones, and those with a boss or a match in the air.
    const WORLDS = ['egypt', 'pirate', 'cowboy', 'future', 'dark', 'beach', 'iceage', 'lostcity', 'eighties', 'dino', 'modern', 'kongfu', 'sky'];
    const TEMPLATES = (
        'beach32 beach42 cowboy25 cowboy35 dark20 dark30 dino32 dino42 egypt25 egypt35 eighties32 eighties42 future25 future35 iceage30 iceage40 kongfu16 kongfu32 kongfu48 lod_226 ' +
        'lostcity32 lostcity42 modern44 modern_zomboss_01_egypt modern_zomboss_02_pirate modern_zomboss_03_cowboy modern_zomboss_04_future modern_zomboss_05_dark modern_zomboss_06_beach modern_zomboss_07_iceage modern_zomboss_08_lostcity modern_zomboss_09_eighties ' +
        'modern_zomboss_10_dino pirate25 pirate35 sky32 arma8 sky19 sky28 sky8').split(' ');
    // The picture behind the editor's board, for each of its names. The front yard is the game's tutorial.
    const LAWNS = { frontyard: 'Tutorial', egypt: 'Egypt', pirate: 'Pirate', cowboy: 'Cowboy', future: 'Future', dark: 'Dark', beach: 'Beach', iceage: 'Iceage', lostcity: 'LostCity',
        eighties: 'Eighties', dino: 'Dino', modern: 'Modern', kongfu: 'Kongfu', sky: 'Sky' };
    // Parts of a lawn that the game shows only at times, or uses to cut something off.
    const HIDDEN = /^(lit|Mask|ShadeClipper.*|Buttons|Guide|tide)$/;
    const RACKS = ['torch', 'blade', 'bomb', 'flag', 'nunchaku', 'hammer', 'helmet', 'fan', '3section_staff'];

    // The rules of the plant code puzzle belong to a part of its own scene.
    async function readPuzzle() {
        const { scene } = await new Promise((done, error) => cc.resources.loadScene('arcadePlantDecoding', (e, asset) => e ? error(e) : done(asset)));
        const rules = scene.getComponentsInChildren(cc.Component).map(part => part?.FeatureJson?.json).find(json => json?.MERGES);
        if (!rules) throw new Error('the plant code puzzle has no rules');
        return rules;
    }

    async function readLists() {
        const lists = {}, levels = {}, { KeyListener } = await get('KeyListener');
        for (const { path } of cc.resources.getDirWithPath('json', cc.JsonAsset)) {
            if (/^json\/(Objects|Features)\//.test(path)) lists[path.slice(5)] = (await load(path, cc.JsonAsset))?.json;
        }
        for (const name of [...WORLDS.map(world => `${world}_dangerroom`), ...TEMPLATES]) levels[name] = (await load(`levels/${name}`, cc.JsonAsset))?.json;
        for (const [name, list] of [...Object.entries(lists), ...Object.entries(levels)]) if (!list) throw new Error(`${name} is not there`);
        tell({ kind: 'file', path: 'Lists.js', text: `globalThis.GAME = ${JSON.stringify({ lists, levels, keys: KeyListener.DefaultKeyBinds, puzzle: await readPuzzle() })};` });
        return lists;
    }

    /* ------------------------------------------------------------------- the cards */

    // A sheet of the game: its figures, where each part is in the picture, and the picture.
    const sheet = display => ({ figures: JSON.parse(display.dragonAsset.dragonBonesJson).armature, image: display.dragonAtlasAsset.texture.image.data,
        parts: new Map(JSON.parse(display.dragonAtlasAsset.atlasJson).SubTexture.map(part => [part.name, part])) });

    // One still picture of a figure: each slot shows one part, moved by its own place and by the one of its bone.
    function drawFigure(pen, { figures, parts, image }, name, moment) {
        const figure = figures.find(f => f.name === name), animation = figure?.animation.find(a => a.name === moment);
        if (!animation) return false;
        const RAD = Math.PI / 180;
        let drawn = false;
        for (const slot of figure.slot ?? []) {
            const at = animation.slot?.find(s => s.name === slot.name)?.displayFrame?.[0]?.value ?? slot.displayIndex ?? 0;
            const shown = at < 0 ? null : figure.skin?.[0]?.slot.find(s => s.name === slot.name)?.display?.[at], part = shown && parts.get(shown.path ?? shown.name);
            if (!part) continue;
            const bone = figure.bone?.find(b => b.name === slot.parent)?.transform ?? {}, moved = animation.bone?.find(b => b.name === slot.parent);
            const by = moved?.translateFrame?.[0] ?? {}, turn = moved?.rotateFrame?.[0]?.rotate ?? 0, size = moved?.scaleFrame?.[0] ?? {}, own = shown.transform ?? {}, pivot = shown.pivot ?? { x: .5, y: .5 };
            pen.save();
            pen.translate((bone.x ?? 0) + (by.x ?? 0), (bone.y ?? 0) + (by.y ?? 0));
            pen.rotate(((bone.skX ?? 0) + turn) * RAD);
            pen.scale((bone.scX ?? 1) * (size.x ?? 1), (bone.scY ?? 1) * (size.y ?? 1));
            pen.translate(own.x ?? 0, own.y ?? 0);
            pen.rotate((own.skX ?? 0) * RAD);
            pen.scale(own.scX ?? 1, own.scY ?? 1);
            pen.drawImage(image, part.x, part.y, part.width, part.height, -(part.frameWidth ?? part.width) * pivot.x - (part.frameX ?? 0),
                -(part.frameHeight ?? part.height) * pivot.y - (part.frameY ?? 0), part.width, part.height);
            pen.restore();
            drawn = true;
        }
        return drawn;
    }

    // The zombies' cards belong to the game's sandbox, which is a part of its level scene.
    async function zombieCard() {
        const { CardFeatureZombie } = await get('CardFeatureZombie');
        const { scene } = await new Promise((done, error) => cc.resources.loadScene('inGameScene', (e, asset) => e ? error(e) : done(asset)));
        for (const part of scene.getComponentsInChildren(cc.Component)) {
            for (const key of Object.keys(part ?? {})) {
                let value;
                try { value = part[key]; } catch { continue; }
                const card = value instanceof cc.Prefab && value.data?.getComponentsInChildren(CardFeatureZombie)[0];
                if (card) return card.ca._plantDB;
            }
        }
        throw new Error('the zombies have no cards');
    }

    async function readCards(lists, step) {
        const { plants } = await get('Plants');
        const icon = plants.getPlantIcon(cc.director.getScene().getChildByName('Canvas')), plantSheet = sheet(icon.plantDB), zombieSheet = sheet(await zombieCard());
        icon.node.destroy();
        const back = plantSheet.figures.find(f => f.name === 'background'), worlds = new Set(back.animation.map(a => a.name)), first = back.skin[0].slot[0].display[0];
        const { width, height } = plantSheet.parts.get(first.path ?? first.name);
        const canvas = Object.assign(document.createElement('canvas'), { width, height }), pen = canvas.getContext('2d');
        pen.imageSmoothingQuality = 'high';
        const features = [...lists['Features/PlantFeatures'].PLANTS.map(f => [plantSheet, 'plants', f, `plants/plants_${f.CODENAME}_c`]),
            ...lists['Features/ZombieFeatures'].ZOMBIES.map(f => [zombieSheet, 'Zombie', f, `zombies/Zombie_${f._CARDSPRITENAME}_0`])];
        const done = new Set();
        for (const [from, figure, feature, path] of features) {
            step();
            if (done.has(path)) continue;
            done.add(path);
            pen.setTransform(1, 0, 0, 1, 0, 0);
            pen.clearRect(0, 0, width, height);
            pen.translate(width / 2, height / 2);
            const world = { water: 'beach', market: 'prenium' }[feature.OBTAINWORLD] ?? feature.OBTAINWORLD;
            drawFigure(pen, plantSheet, 'background', worlds.has(world) ? world : 'homeless');
            if (drawFigure(pen, from, figure, feature._CARDSPRITENAME)) picture(`image/${path}.webp`, canvas, .9);
            else failed.push(path);
            if (done.size % 20 === 0) await new Promise(next => setTimeout(next));
        }
    }

    /* ------------------------------------------------------ what only the game can draw */

    const frame = () => new Promise(done => cc.director.once(cc.Director.EVENT_AFTER_DRAW, done));
    const each = (node, act) => { act(node); node.children.forEach(child => each(child, act)); };

    // A camera of our own, far away from everything, that sees only our layer.
    function makeCamera(size) {
        const LAYER = 1 << 19, Figure = cc.js.getClassByName('dragonBones.ArmatureDisplay'), keep = [cc.UITransform, cc.Sprite, cc.UIOpacity, Figure].filter(Boolean);
        const node = name => { const n = new cc.Node(name); n.layer = LAYER; return n; };
        const root = node('Toolbox'), eye = node('eye'), stage = node('stage'), film = new cc.RenderTexture();
        cc.director.getScene().addChild(root);
        root.setPosition(90000, 90000, 0);
        root.addChild(eye);
        eye.setPosition(0, 0, 1000);
        const camera = eye.addComponent(cc.Camera);
        Object.assign(camera, { projection: cc.Camera.ProjectionType.ORTHO, near: 1, far: 2000, visibility: LAYER, clearFlags: cc.Camera.ClearFlag.SOLID_COLOR, clearColor: new cc.Color(0, 0, 0, 0),
            priority: 99 });
        film.reset({ width: size, height: size });
        camera.targetTexture = film;
        const canvas = stage.addComponent(cc.Canvas);
        canvas.alignCanvasWithScreen = false;   // or it would set the camera to the size of the game's window
        canvas.cameraComponent = camera;
        root.addChild(stage);
        camera.orthoHeight = size / 2;

        // An error while drawing would end the game's loop. Here it only takes the part away that made it.
        const tick = cc.director.tick;
        let now = null, broken = false;
        cc.director.tick = function (time) { try { return tick.call(this, time); } catch (error) { if (!now) throw error; now.active = false; broken = true; } };

        return {
            async shoot(path, prepare) {
                const prefab = await load(path, cc.Prefab);
                if (!prefab) return null;
                now = cc.instantiate(prefab);
                broken = false;
                each(now, n => {
                    n.layer = LAYER;
                    // Without the game's scripts: they expect a level around them.
                    for (const part of [...n.components]) {
                        const empty = part instanceof cc.Sprite ? !part.spriteFrame?.texture : part instanceof Figure && !(part.dragonAsset && part.dragonAtlasAsset);
                        if (empty || !keep.some(type => part instanceof type)) n._components.splice(n._components.indexOf(part), 1);
                    }
                });
                now.active = true;
                stage.addChild(now);
                now.setPosition(0, 0, 0);
                prepare(now, Figure);
                for (let i = 0; i < 3; i++) await frame();
                const pixels = broken ? null : film.readPixels(0, 0, size, size);
                now.destroy();
                now = null;
                await frame();
                cc.assetManager.releaseAsset(prefab);
                return pixels;
            },
            end() { cc.director.tick = tick; root.destroy(); }
        };
    }

    // The camera's lines begin at the bottom.
    function toCanvas(pixels, size, [left, top, right, bottom]) {
        const width = right - left, height = bottom - top, image = new ImageData(width, height);
        for (let y = 0; y < height; y++) { const from = ((size - 1 - top - y) * size + left) * 4; image.data.set(pixels.subarray(from, from + width * 4), y * width * 4); }
        const canvas = Object.assign(document.createElement('canvas'), { width, height });
        canvas.getContext('2d').putImageData(image, 0, 0);
        return canvas;
    }

    async function readObjects(lists, step) {
        const SIZE = 400, camera = makeCamera(SIZE);
        const all = [...lists['Features/TilesFeatures'].Tiles.map(f => [f, `tiles/${f.RES}TILE`]), ...lists['Features/TombstonesFeatures'].Tombstones.map(f => [f, `tombstones/${f.RES}TOMB`])];
        for (const [{ CODENAME: code }, path] of all) {
            step();
            // All racks are one figure, and the game's script chooses the weapon on it.
            const weapon = RACKS.indexOf(code.replace('kongfu_rack_', ''));
            const pixels = await camera.shoot(path, (node, Figure) => {
                if (weapon >= 0) node.getComponentInChildren(Figure).armature().getSlots().filter(slot => slot.name.includes('DISPLAY')).forEach(slot => slot._setDisplayIndex(weapon));
            });
            let left = SIZE, right = 0, top = SIZE, bottom = 0;
            for (let y = 0; pixels && y < SIZE; y++) for (let x = 0; x < SIZE; x++) {
                if (pixels[((SIZE - 1 - y) * SIZE + x) * 4 + 3] < 12) continue;
                left = Math.min(left, x); right = Math.max(right, x + 1); top = Math.min(top, y); bottom = Math.max(bottom, y + 1);
            }
            if (right > left) picture(`image/objects/object_${code}.webp`, toCanvas(pixels, SIZE, [left, top, right, bottom]), .9);
            else failed.push(`object ${code}`);
        }
        camera.end();
    }

    async function readLawns(step) {
        const SIZE = 1100, camera = makeCamera(SIZE);
        // Three columns and rows from the middle, and a bit around them: the editor expects this part and lays it side by side, mirrored.
        const BOARD = [456, 396, 698, 634];
        for (const [name, lawn] of Object.entries(LAWNS)) {
            step();
            const pixels = await camera.shoot(`lawns/${lawn}LAWN`, node => each(node, n => { if (HIDDEN.test(n.name)) n.active = false; }));
            if (pixels) picture(`image/almanac/backgrounds/${name}.webp`, toCanvas(pixels, SIZE, BOARD), .85);
            else failed.push(`lawn ${name}`);
        }
        camera.end();
    }

    async function read() {
        const lists = await readLists();
        const of = lists['Features/PlantFeatures'].PLANTS.length + lists['Features/ZombieFeatures'].ZOMBIES.length + 5 * (lists['Features/TilesFeatures'].Tiles.length + lists['Features/TombstonesFeatures'].Tombstones.length
            + 2 * Object.keys(LAWNS).length);
        let at = 0;
        const step = by => () => { at += by; if (at % 25 < by) tell({ kind: 'progress', at, of }); };
        await readCards(lists, step(1));
        await readObjects(lists, step(5));
        await readLawns(step(10));
        tell({ kind: 'done', failed });
    }

    const waiting = setInterval(() => {
        if (typeof cc === 'undefined' || cc.director?.getScene()?.name !== 'mainScene') return;
        clearInterval(waiting);
        read().catch(error => tell({ kind: 'failed', why: String(error?.message ?? error) }));
    }, 250);
})();

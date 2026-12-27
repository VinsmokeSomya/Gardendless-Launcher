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
    const RACKS = ['torch', 'blade', 'bomb', 'flag', 'nunchaku', 'hammer', 'helmet', 'fan', '3section_staff'];
    // Peas, suns, fire and the like fly around the moving plants. Each of these is a few figures of the game, cut out of the large sheets that they are in.
    const PARTS = {
        'pea-projectiles': [['projectiles/Pea0PRJ', 'pea0', 'pea_g'], ['projectiles/PeaFireBluePRJ', 'BluePeaPrj', 'YellowPeaPrj']],
        'ground-fire': [['zombies/SportzGargantuarZOMBIE', 'groundFire', 'fire']],
        'plant-food-light': [['zombies/SportzGargantuarZOMBIE', 'plant_food_light']],
        'plant-food-drop': [['zombies/SportzGargantuarZOMBIE', 'plant_food_light', 'groundFire', 'fire', 'shade', 'dirt', 'plantfood', 'trophyLight', 'prizeLight', 'dirtSpawn', 'PFLightning', 'butter', 'PeaBuff', 'PeaBuffWing', 'ShadowBuff', 'PlantHeat', 'Deadplant', 'PlantStrengthen', '_plant_str_rays', 'Icetrap', 'MowerWater', 'PlantEvolve', '_plant_weak_rays', 'PlantWeaken', 'PlantUnevolve', 'AquaVineEffect']],
        'torpedo-wake': [['zombies/SportzGargantuarZOMBIE', 'MowerWater']],
        'sun-drop': [['vases/TutorialZombieVASE', 'Sun']],
        'sun-bomb': [['vases/TutorialZombieVASE', 'Sun', 'Ray', 'Foot', 'Blast', '_ele']],
        'coin-drop': [['CoinGoldDP', 'CoinGolden', 'CoinSilver']],
        'gold-tile': [['tiles/GoldTILE', 'GoldTile']],
        'power-tile': [['tiles/PowerBetaTILE', 'Alpha', 'Beta', 'Delta', 'Gamma', 'Turnip', 'Alpha_link', 'Delta_link', 'Beta_link', 'Gamma_link', 'Turnip_link', 'light']],
        'water-splash': [['plants/AquaVinePLANT', 'splash', 'plantWave', 'splash_pop', 'splash_pop1', 'splash_pop2']],
        'garlic-fart': [['plants/ChiliBeanDIS', 'FartParticle']],
        bucket: [['zombies/BasicRallyZOMBIE', 'BasicZombie', 'DuckyTube', 'FlagZombie', 'head', 'arm', 'Cone', 'Bucket', 'Bricks', 'RallyZombie', 'DuckyTubeFlag', 'DuckyTubeRally', 'BricksDrop']],
        zoybean: [['armors/ZoybeanBucketARMOR', 'BasicZombie', 'head', 'arm', 'Cone', 'Bucket', 'Splat']],
        'zoybean-gargantuar': [['zombies/ZoybeanGargantuarZOMBIE', 'Gargantuar', 'head', 'Splat']]
    };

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
        return { lists, levels, keys: KeyListener.DefaultKeyBinds, puzzle: await readPuzzle() };
    }

    /* ------------------------------------------------------------------- the cards */

    // A sheet of the game: its figures, where each part is in the picture, and the picture.
    const sheet = display => ({ figures: JSON.parse(display.dragonAsset.dragonBonesJson).armature, image: display.dragonAtlasAsset.texture.image.data,
        parts: new Map(JSON.parse(display.dragonAtlasAsset.atlasJson).SubTexture.map(part => [part.name, part])) });

    // Which of its parts a slot shows at the beginning of an animation; -1: none. A 0 is left out in the file.
    function shownAt(animation, slot) { const frame = animation.slot?.find(s => s.name === slot.name)?.displayFrame?.[0]; return frame ? frame.value ?? 0 : slot.displayIndex ?? 0; }

    // One still picture of a figure: each slot shows one part, moved by its own place and by the one of its bone.
    function drawFigure(pen, { figures, parts, image }, name, moment) {
        const figure = figures.find(f => f.name === name), animation = figure?.animation.find(a => a.name === moment);
        if (!animation) return false;
        const RAD = Math.PI / 180;
        let drawn = false;
        for (const slot of figure.slot ?? []) {
            const at = shownAt(animation, slot);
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

    // What a loaded part of the game holds, but no list names.
    function loaded(type, fits) { let found; cc.assetManager.assets.forEach(asset => { if (!found && asset instanceof type && fits(asset)) found = asset; }); return found; }
    const displays = prefab => prefab.data.getComponentsInChildren(cc.js.getClassByName('dragonBones.ArmatureDisplay')).filter(display => display.dragonAsset && display.dragonAtlasAsset?.texture);

    // The icons of the plant families and of sun cost, damage and so on, and the backgrounds of the game's own almanac.
    // The colors of the families are those of the makers' website; the game's own are harsher.
    const FAMILY = { Cold: [44, 130, 214], Defence: [180, 137, 71], Electricity: [72, 180, 161], Explosive: [255, 126, 37], Fire: [222, 40, 38], Lobber: [134, 82, 67], Magic: [250, 71, 193], Melee: [50, 157, 70],
        Peashooter: [122, 189, 72], Poison: [146, 62, 172], Shadow: [130, 104, 147], Sharp: [74, 74, 74], Slow: [171, 171, 171], Sun: [255, 205, 14] };
    async function readIcons() {
        const { plants } = await get('Plants');
        await new Promise(done => cc.resources.loadScene('almanacScene', done));
        for (const [name, icon, folder] of [['family', 'mintfam_cold', 'family'], ['elements', 'E', 'stat']]) {
            let from, figure;
            loaded(cc.Prefab, prefab => prefab.data && displays(prefab).some(display => {
                figure = JSON.parse(display.dragonAsset.dragonBonesJson).armature.find(f => f.name === name && f.slot.some(s => s.name === icon));
                if (figure) from = sheet(display);
                return figure;
            }));
            for (const animation of figure?.animation ?? []) {
                const part = slot => {
                    const shown = figure.skin[0].slot.find(s => s.name === slot).display[shownAt(animation, figure.slot.find(s => s.name === slot))], rect = shown && from.parts.get(shown.path ?? shown.name);
                    return rect && cutOut({ rect, texture: { image: { data: from.image } } });
                };
                const drawn = part(icon);
                if (folder === 'stat') { if (drawn) picture(`image/stat/${animation.name}.webp`, drawn, .9); continue; }
                // A family is a white sign on a white circle that gets a color. "Nope", no family, is the circle alone.
                const circle = colored(cutOut({ rect: from.parts.get('a_family/mintfam_banner'), texture: { image: { data: from.image } } }), ...FAMILY[animation.name] ?? [255, 255, 255]);
                const { width, height } = circle, size = 1.07;   // the sign is drawn that much larger than the circle
                if (drawn) circle.getContext('2d').drawImage(drawn, (width - drawn.width * size) / 2, (height - drawn.height * size) / 2, drawn.width * size, drawn.height * size);
                picture(`image/family/${animation.name}.webp`, circle, .9);
            }
            if (!figure) failed.push(folder);
        }
        for (const frame of plants.bgSprites) if (frame) picture(`image/almanac/backgrounds/${frame.name}.webp`, cutOut(frame), .85);
    }

    // The pictures on the buttons of a moving plant. The game has them in many places.
    async function readButtons() {
        const FRAMES = { 'change-form': 'BeghouledShuffleUp', coin: 'CoinIcon', 'costume-roller': 'costume_roller', play: 'DeltaArrow', preview: 'DecksIcon', 'reset-food': 'ReloadMemoryCards', 'scene-ship': 'shipIcon' };
        const SHEETS = { butter: 'butter', 'plant-food': 'plantFoodIcon', 'watering-can': 'water_pour/bucket', freeze: 'prj/iceburg' };
        const send = (name, canvas) => canvas ? picture(`image/control/${name}.webp`, canvas, .9) : failed.push(`button ${name}`);
        await new Promise(done => cc.resources.loadScene('zenGardenScene', done));
        await Promise.all(['plants/SnowPeaDIS', 'plants/SnowPeaPLANT'].map(path => load(path, cc.Prefab)));
        for (const [name, frame] of Object.entries(FRAMES)) { const found = loaded(cc.SpriteFrame, f => f.name === frame); send(name, found && cutOut(found)); }
        for (const [name, path] of Object.entries(SHEETS)) {
            let part;
            const atlas = loaded(cc.js.getClassByName('dragonBones.DragonBonesAtlasAsset'), a => a.texture && a.atlasJson.includes(path) && (part = JSON.parse(a.atlasJson).SubTexture.find(p => p.name === path)));
            send(name, atlas && cutOut({ rect: part, texture: atlas.texture }));
        }
        // The strip of ice at Snow Pea's Plant Food: a flat ground, and the ice on it.
        const ice = loaded(cc.Prefab, p => p.name === 'SnowPeaFoodIcetilePAR');
        for (const [name, node] of [['ice-ground', 'bg'], ['ice', 'face']]) {
            const sprite = ice?.data.getComponentsInChildren(cc.Sprite).find(s => s.node.name === node), { r, g, b } = sprite?.color ?? {};
            send(name, sprite?.spriteFrame && colored(cutOut(sprite.spriteFrame), r, g, b));
        }
        const vase = await load('vases/TutorialZombieVASE', cc.Prefab), from = displays(vase).map(sheet).find(s => s.figures.some(f => f.name === 'Sun'));
        const canvas = Object.assign(document.createElement('canvas'), { width: 214, height: 214 }), pen = canvas.getContext('2d');
        pen.translate(107, 107);
        send('sun', from && drawFigure(pen, from, 'Sun', 'Normal') && canvas);
    }

    // What is white gets this color, as the game does it.
    function colored(canvas, red, green, blue) {
        const pen = canvas.getContext('2d'), shape = whole(canvas);
        pen.globalCompositeOperation = 'multiply';
        pen.fillStyle = `rgb(${red}, ${green}, ${blue})`;
        pen.fillRect(0, 0, canvas.width, canvas.height);
        pen.globalCompositeOperation = 'destination-in';
        pen.drawImage(shape, 0, 0);
        pen.globalCompositeOperation = 'source-over';
        return canvas;
    }

    function cutOut({ rect, rotated, texture }) {
        const canvas = Object.assign(document.createElement('canvas'), { width: rect.width, height: rect.height }), pen = canvas.getContext('2d');
        if (rotated) { pen.translate(0, rect.height); pen.rotate(-Math.PI / 2); pen.drawImage(texture.image.data, rect.x, rect.y, rect.height, rect.width, 0, 0, rect.height, rect.width); }
        else pen.drawImage(texture.image.data, rect.x, rect.y, rect.width, rect.height, 0, 0, rect.width, rect.height);
        return canvas;
    }

    /* ------------------------------------------------------ the moving plants */

    // A figure of the game is a skeleton, a map of its parts, and their picture. The Almanac plays them as they are.
    async function sendFigure(folder, skeleton, atlas, canvas) {
        const blob = await new Promise(done => canvas.toBlob(done, 'image/webp', .9)), reader = new FileReader();
        await new Promise(done => { reader.onload = done; reader.readAsDataURL(blob); });
        tell({ kind: 'file', path: `figure/${folder}/skeleton.json`, text: JSON.stringify(skeleton) });
        tell({ kind: 'file', path: `figure/${folder}/atlas.json`, text: JSON.stringify(atlas) });
        tell({ kind: 'file', path: `figure/${folder}/texture.webp`, base64: reader.result.split(',')[1] });
    }
    const whole = image => { const canvas = Object.assign(document.createElement('canvas'), { width: image.width, height: image.height }); canvas.getContext('2d').drawImage(image, 0, 0); return canvas; };

    // Some figures of one or more sheets, with the figures and pictures that they use, on a sheet of their own.
    function cutFigures(sources) {
        const armature = [], parts = [], WIDE = 1024;
        let skeleton;
        for (const { bones, atlas, image, names } of sources) {
            skeleton ??= bones;
            const wanted = [...names], had = new Set();
            for (const name of wanted) {
                const figure = bones.armature.find(a => a.name === name);
                if (!figure || had.has(name)) continue;
                had.add(name);
                armature.push(figure);
                for (const shown of (figure.skin ?? []).flatMap(skin => skin.slot ?? []).flatMap(slot => slot.display ?? [])) {
                    const path = shown.path ?? shown.name;
                    if (shown.type === 'armature') wanted.push(path);
                    else { const part = atlas.SubTexture.find(p => p.name === path); if (part && !parts.some(p => p.part === part)) parts.push({ part, image }); }
                }
            }
        }
        parts.sort((a, b) => b.part.height - a.part.height);
        let x = 0, y = 0, high = 0;
        const places = parts.map(({ part }) => {
            if (x + part.width > WIDE) { x = 0; y += high + 2; high = 0; }
            const at = { x, y };
            x += part.width + 2;
            high = Math.max(high, part.height);
            return at;
        });
        const width = Math.max(WIDE, ...parts.map(({ part }) => part.width)), canvas = Object.assign(document.createElement('canvas'), { width, height: y + high }), pen = canvas.getContext('2d');
        parts.forEach(({ part, image }, i) => pen.drawImage(image, part.x, part.y, part.width, part.height, places[i].x, places[i].y, part.width, part.height));
        return [{ ...skeleton, armature }, { name: skeleton.name, imagePath: 'texture.webp', width, height: canvas.height, SubTexture: parts.map(({ part }, i) => ({ ...part, ...places[i] })) }, canvas];
    }

    async function readFigures(lists, step) {
        const folders = {}, had = new Map(), sending = new Set();
        const send = async (...figure) => {
            const one = sendFigure(...figure).finally(() => sending.delete(one));
            sending.add(one);
            if (sending.size >= 6) await Promise.race(sending);   // the pictures are packed beside each other, but not all at once
        };
        const read = display => ({ bones: JSON.parse(display.dragonAsset.dragonBonesJson), atlas: JSON.parse(display.dragonAtlasAsset.atlasJson), image: display.dragonAtlasAsset.texture.image.data });
        for (const { CODENAME: code, RES } of lists['Features/PlantFeatures'].PLANTS) {
            step();
            const prefab = await load(`plants/${RES?.Disabled}DIS`, cc.Prefab), display = prefab && displays(prefab)[0];
            if (!display) { failed.push(`figure ${code}`); continue; }
            const own = display.dragonAsset._uuid;
            if (!had.has(own)) { had.set(own, code); const { bones, atlas, image } = read(display); await send(code, bones, atlas, whole(image)); }
            folders[code] = had.get(own);
        }
        for (const [name, sources] of Object.entries(PARTS)) {
            try {
                const all = [];
                for (const [path, ...names] of sources) {
                    const prefab = await load(path, cc.Prefab) ?? loaded(cc.Prefab, p => p.data?.name === path || p.name === path);
                    const display = displays(prefab).find(d => { const { armature } = JSON.parse(d.dragonAsset.dragonBonesJson); return names.every(n => armature.some(a => a.name === n)); });
                    all.push({ ...read(display), names });
                }
                await send(name, ...cutFigures(all));
                folders[name] = name;
            } catch (error) { failed.push(`figure ${name}`); }
        }
        await Promise.all(sending);
        return folders;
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

    async function read() {
        const game = await readLists(), { lists } = game;
        const of = 4 * lists['Features/PlantFeatures'].PLANTS.length + lists['Features/ZombieFeatures'].ZOMBIES.length + 5 * (lists['Features/TilesFeatures'].Tiles.length + lists['Features/TombstonesFeatures'].Tombstones.length);
        let at = 0;
        const step = by => () => { at += by; if (at % 25 < by) tell({ kind: 'progress', at, of }); };
        await readCards(lists, step(1));
        await readIcons();
        await readButtons();
        game.figures = await readFigures(lists, step(3));
        await readObjects(lists, step(5));
        tell({ kind: 'file', path: 'Lists.js', text: `globalThis.GAME = ${JSON.stringify(game)};` });
        tell({ kind: 'done', failed });
    }

    const waiting = setInterval(() => {
        if (typeof cc === 'undefined' || cc.director?.getScene()?.name !== 'mainScene') return;
        clearInterval(waiting);
        read().catch(error => tell({ kind: 'failed', why: String(error?.message ?? error) }));
    }, 250);
})();

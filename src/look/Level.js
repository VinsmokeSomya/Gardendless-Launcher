/* SPDX-License-Identifier: Apache-2.0 */
/* Save and Play in the Toolbox: when the title is there, the game goes into this level, the way its own window for levels from a file does it.
 * The launcher writes one line above this file:   const LEVEL = ...; */
(() => {
    if (!location.href.includes('renderer/index.html')) return;
    const get = name => System.import(`chunks:///_virtual/${name}.ts`), wait = time => new Promise(done => setTimeout(done, time));
    const scene = () => typeof cc === 'undefined' ? undefined : cc.director?.getScene()?.name;

    async function start() {
        while (scene() !== 'mainScene') await wait(100);
        const [{ LevelPlay }, { KeyListener }] = await Promise.all(['levelController', 'KeyListener'].map(get));
        const none = () => { LevelPlay.thisLevelsID = []; LevelPlay.nextLevelsID = []; };   // it belongs to no world
        for (let tries = 0; tries < 5 && scene() === 'mainScene'; tries++) {
            // While the title is still getting brighter, the game ignores every wish to go somewhere. It may also begin with that a moment later.
            for (let calm = 0; calm < 8; calm = !KeyListener.cp || KeyListener.cp.screenColorTweening ? 0 : calm + 1) await wait(50);
            LevelPlay.levelData = LEVEL.objects;
            none();
            await Promise.race([KeyListener.darken(), wait(3000)]);   // when the game brightens the screen again, darken() never ends
            none();
            KeyListener.GoToGame([LevelPlay.levelData]);
            for (let i = 0; i < 80 && scene() === 'mainScene'; i++) await wait(100);
        }
    }
    start().catch(error => tellLauncher(JSON.stringify({ kind: 'failed', why: `level: ${error.message}` })));
})();

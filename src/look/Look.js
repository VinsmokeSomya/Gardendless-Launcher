// SPDX-License-Identifier: Apache-2.0
// The new look, inside the game: the settings page and two buttons on the title. The launcher hands this over before the game's page runs, so
// it waits for the engine and puts the look on each page before that is drawn for the first time.
//
// Everything here is built on the names of the game's own parts. When one of them is missing, that page keeps the game's own look:
// `careful` catches the error and undoes nothing, because every function looks for all its parts before it changes the first.
(() => {
    if (!location.href.includes('renderer/index.html')) return;   // the game's other windows, such as its list of levels
    const TRANSFORM = 'cc.UITransform', GRAPHICS = 'cc.Graphics', SPRITE = 'cc.Sprite', LABEL = 'cc.Label';

    // Measured from the settings page of PvZ2 itself, which this one follows.
    const PAGE = 0xede5c4, BORDER = 0x7b512f, LINE = 0xc0b282, TEXT = 0x483e00;
    const EDGE = [0x505041, 0x737261, 0x98927f, 0xb9b199, 0xd2c9ae, 0xe1d9b8, 0xeae2c1];   // the shadow along the page's edge, outside first
    const EDGE_STEP = 2.1, CORNER = 26;

    const color = (rgb, alpha = 255) => new cc.Color(rgb >> 16, rgb >> 8 & 255, rgb & 255, alpha);
    const careful = (what, work) => { try { work(); } catch (error) { console.warn(`[look] ${what}: ${error.message}`); } };
    const need = (part, name) => { if (!part) throw new Error(`${name} is missing`); return part; };

    function add(parent, name, width, height) {
        const node = new cc.Node(name);
        node.layer = parent.layer;
        parent.addChild(node);
        node.addComponent(TRANSFORM).setContentSize(width, height);
        return node;
    }

    // ------------------------------------------------------------------ the switches

    // The game colors the row of a setting green for on and red for off, and keeps doing it while the row itself is hidden. So the row's color
    // is always the truth, also for a setting that a later version of the game adds.
    function addSwitch(row, colors) {
        const sprite = row.getComponent(SPRITE), graphics = add(row, 'LookSwitch', 152, 80).addComponent(GRAPHICS);
        graphics.node.setPosition(385, 0, 0);
        let shown;
        return () => {
            const on = sprite.color.equals(colors.GREEN);
            if (on === shown) return;
            shown = on;
            const fill = (rgb, draw) => { graphics.fillColor = color(rgb); draw(); graphics.fill(); };
            graphics.clear();
            fill(0x46301c, () => graphics.roundRect(-76, -40, 152, 80, 40));
            fill(on ? 0x60b040 : 0x96866e, () => graphics.roundRect(-69, -33, 138, 66, 33));
            fill(0xfffcf0, () => graphics.circle(on ? 36 : -36, 0, 26));
        };
    }

    // ---------------------------------------------------------------- the scroll bar

    function addScrollBar(window, scroll, height) {
        const STRIP = 58, WIDTH = 42, MIDDLE = -2, MARGIN = 14;
        const bar = add(window, 'LookScrollBar', STRIP, height), graphics = bar.addComponent(GRAPHICS), length = height - 2 * MARGIN;
        const place = () => { const most = scroll.getMaxScrollOffset().y; return most > 0 ? Math.min(1, Math.max(0, scroll.getScrollOffset().y / most)) : 0; };
        const handle = () => {
            const all = scroll.content.getComponent(TRANSFORM).height, seen = scroll.content.parent.getComponent(TRANSFORM).height;
            return Math.max(WIDTH * 2.4, length * Math.min(1, seen / all) * .75);
        };
        const middle = size => (length - size) / 2 - (length - size) * place();
        let grabbed = 0, shown = '';

        const draw = () => {
            const size = handle(), y = middle(size), key = `${size}|${y}`;
            if (key === shown) return;
            shown = key;
            const box = (rgb, x, bottom, width, tall, radius, alpha) => {
                graphics.fillColor = color(rgb, alpha);
                graphics.roundRect(x - width / 2, bottom, width, tall, radius);
                graphics.fill();
            };
            graphics.clear();
            box(0xb5af92, MIDDLE, -length / 2, WIDTH - 2, length, WIDTH / 2 - 1);
            box(0xccc6a8, MIDDLE, -length / 2 + 2, WIDTH - 6, length - 4, WIDTH / 2 - 3);
            box(0x6e6750, MIDDLE, y - size / 2 - 4, WIDTH, size, WIDTH / 2, 110);
            box(0x938c74, MIDDLE, y - size / 2, WIDTH, size, WIDTH / 2);
            // The handle is lighter on its left side: thin upright strips, each as long as the round ends leave room for.
            const STRIPS = 26, radius = WIDTH / 2 - 2.2, left = [0xf4, 0xec, 0xd2], right = [0xe2, 0xda, 0xbe];
            for (let i = 0; i < STRIPS; i++) {
                const part = (i + .5) / STRIPS, x = (2 * part - 1) * radius, cut = radius - Math.sqrt(radius * radius - x * x);
                graphics.fillColor = new cc.Color(...left.map((from, k) => from + (right[k] - from) * part | 0), 255);
                graphics.rect(MIDDLE - radius + 2 * radius * i / STRIPS, y - size / 2 + 2.2 + cut, 2 * radius / STRIPS + .4, size - 4.4 - 2 * cut);
                graphics.fill();
            }
        };
        const at = event => {
            const p = event.getUILocation();
            return bar.getComponent(TRANSFORM).convertToNodeSpaceAR(new cc.Vec3(p.x, p.y, 0)).y;
        };
        const go = y => {
            const room = length - handle();
            if (room <= 0) return;
            scroll.stopAutoScroll();
            scroll.scrollToPercentVertical(1 - Math.min(1, Math.max(0, (room / 2 - y) / room)), 0);
        };
        bar.on(cc.Node.EventType.TOUCH_START, event => {
            const y = at(event), size = handle(), from = y - middle(size);
            grabbed = Math.abs(from) <= size / 2 ? from : 0;   // holding the handle must not make it jump
            if (!grabbed) go(y);
        });
        bar.on(cc.Node.EventType.TOUCH_MOVE, event => go(at(event) - grabbed));
        return { bar, draw, STRIP };
    }

    // ------------------------------------------------------------- the settings page

    function dressSettings(root) {
        const window = need(root.getChildByName('windowCommon'), 'windowCommon');
        if (window.getChildByName('LookPage')) return;
        const area = need(window.getChildByName('ScrollView'), 'ScrollView'), scroll = need(area.getComponent(cc.ScrollView), 'the scrolling');
        const view = need(area.getChildByName('view'), 'view').getComponent(TRANSFORM), colors = root.getComponent('SettingWindow').constructor;
        const arrows = ['ButtonUp', 'ButtonDown'].map(name => need(window.getChildByName(name), name));
        const hidden = ['bottom', 'scrollBar', 'scrollBar/bar'].map(path => need(area.getChildByPath(path), path).getComponent(SPRITE));
        const rows = scroll.content.children.slice();
        need(rows.length > 9 && rows.every(row => row.getComponent(SPRITE)), 'a row');
        need(colors.GREEN && colors.RED, 'the colors of on and off');

        // The page is a little smaller than the game's, so that its border and the scroll bar have room.
        const SCALE = .95, LEFT = 14, STRIP = 58, width = view.width * SCALE + LEFT + STRIP, height = view.height * SCALE;
        const widget = area.getComponent('cc.Widget');
        if (widget) widget.enabled = false;
        area.setScale(SCALE, SCALE, 1);
        area.setPosition((LEFT - STRIP) / 2, area.position.y + 4, 0);
        hidden.forEach(sprite => { sprite.enabled = false; });
        arrows.forEach(arrow => { arrow.active = false; });

        const labels = [], switches = new Map(), ink = color(TEXT);
        rows.forEach((row, i) => {
            row.getComponent(SPRITE).enabled = false;
            labels.push(...row.getComponentsInChildren(LABEL));
            if (i === rows.length - 1) return;
            const lines = add(row, 'LookLine', 10, 10).addComponent(GRAPHICS), isLeft = i % 2 === 0;
            lines.fillColor = color(LINE);
            lines.rect(isLeft ? -497 : -484, -67, 981, 4);
            if (isLeft) lines.rect(481, -67, 4, 134);
            lines.fill();
        });

        const y = area.position.y, page = add(window, 'LookPage', width, height), paper = page.addComponent(GRAPHICS);
        page.setPosition(0, y, 0);
        page.setSiblingIndex(area.getSiblingIndex());
        const box = (rgb, inset) => {
            paper.fillColor = color(rgb);
            paper.roundRect(-width / 2 + inset, -height / 2 + inset, width - 2 * inset, height - 2 * inset, Math.max(2, CORNER - inset));
            paper.fill();
        };
        box(BORDER, -7);
        [...EDGE, PAGE].forEach((rgb, i) => box(rgb, i * EDGE_STEP));

        const { bar, draw } = addScrollBar(window, scroll, height);
        bar.setPosition(width / 2 - STRIP / 2, y, 0);
        bar.setSiblingIndex(area.getSiblingIndex() + 1);

        // The shadow once more above the rows, at the top and at the bottom, where they slide under the edge.
        const edge = add(window, 'LookEdge', width, height), shade = edge.addComponent(GRAPHICS);
        edge.setPosition(0, y, 0);
        edge.setSiblingIndex(bar.getSiblingIndex() + 1);
        EDGE.forEach((rgb, i) => {
            shade.fillColor = color(rgb);
            for (const from of [height / 2 - (i + 1) * EDGE_STEP, -height / 2 + i * EDGE_STEP]) {
                shade.rect(-width / 2 + CORNER, from, width - 2 * CORNER, EDGE_STEP + .2);
                shade.fill();
            }
        });

        const update = () => {
            if (!page.isValid) { cc.director.off(cc.Director.EVENT_AFTER_UPDATE, update); return; }
            if (!root.activeInHierarchy) return;
            draw();
            for (const row of rows) {
                // The game colors some rows only after the page was built. "Quit Game" is red as well, but is no setting.
                const now = row.getComponent(SPRITE).color;
                if (!switches.has(row) && row.name !== 'Quit' && (now.equals(colors.GREEN) || now.equals(colors.RED))) switches.set(row, addSwitch(row, colors));
                switches.get(row)?.();
            }
            // The game gives some of its texts their black outline back.
            for (const label of labels) {
                if (label.enableOutline) label.enableOutline = false;
                if (label.enableShadow) label.enableShadow = false;
                if (!label.color.equals(ink)) label.color = ink;
            }
        };
        cc.director.on(cc.Director.EVENT_AFTER_UPDATE, update);
        update();
    }

    // -------------------------------------------------------- two buttons on the title

    function dressButton(button, paint) {
        if (!button || button.getChildByName('LookFace')) return;
        const size = button.getComponent(TRANSFORM).width, unit = size / 50, graphics = add(button, 'LookFace', size, size).addComponent(GRAPHICS);
        button.getComponent(SPRITE).enabled = false;
        button.children.forEach(child => { if (child.name !== 'LookFace') child.active = false; });
        const plate = (rgb, inset, radius) => {
            graphics.fillColor = color(rgb);
            graphics.roundRect(-size / 2 + inset * unit, -size / 2 + inset * unit, size - 2 * inset * unit, size - 2 * inset * unit, radius * unit);
            graphics.fill();
        };
        plate(0x4a260e, 0, 8);
        plate(0xecdebe, 1.5, 7);
        plate(0x4a260e, 3.5, 6);
        plate(0xb05c22, 5, 5);
        graphics.fillColor = color(0xcd7836);
        graphics.roundRect(-size / 2 + 5 * unit, 0, size - 10 * unit, size / 2 - 5 * unit, 5 * unit);
        graphics.fill();
        graphics.fillColor = graphics.strokeColor = color(0xfffbe8);
        paint(graphics, unit);
    }

    function dressTitle(canvas) {
        dressButton(canvas.getChildByName('InfoButton'), (g, u) => {   // an "i" instead of the green fire: it opens About
            g.circle(0, 10 * u, 3.6 * u);
            g.fill();
            g.roundRect(-3.2 * u, -14 * u, 6.4 * u, 19 * u, 2 * u);
            g.fill();
        });
        dressButton(canvas.getChildByName('ExitButton'), (g, u) => {   // the sign for "off" instead of the red cross
            g.lineWidth = 4.6 * u;
            g.arc(0, -u, 10.5 * u, Math.PI / 2 + .65, Math.PI / 2 - .65, true);
            g.stroke();
            g.roundRect(-2.4 * u, -u, 4.8 * u, 15 * u, 2 * u);
            g.fill();
        });
    }

    // --------------------------------------------------------------------- the start

    let hooked = false;
    function hookSettings() {
        const type = !hooked && cc.js.getClassByName('SettingWindow');
        if (!type) return;
        hooked = true;
        for (const name of ['onLoad', 'onEnable']) {   // both run before the page is drawn, on the title, on the map and in a level
            const original = type.prototype[name];
            type.prototype[name] = function (...values) {
                const result = original?.apply(this, values);
                careful('the settings page', () => dressSettings(this.node));
                return result;
            };
        }
    }
    const waiting = setInterval(() => {
        if (typeof cc === 'undefined' || !cc.director || !cc.Director) return;
        clearInterval(waiting);
        cc.director.on(cc.Director.EVENT_BEFORE_SCENE_LAUNCH, hookSettings);
        cc.director.on(cc.Director.EVENT_AFTER_SCENE_LAUNCH, () => {
            hookSettings();
            const canvas = cc.director.getScene()?.getChildByName('Canvas');
            if (canvas) careful('the title', () => dressTitle(canvas));
        });
    }, 5);
})();

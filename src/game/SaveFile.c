/* SPDX-License-Identifier: Apache-2.0 */
#include "SaveFile.h"
#include "Settings.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wincrypt.h>

enum { DATA_FORMAT = 4 };   /* of Game.json: a new number makes Save.js read the game again */
enum { WON = 3 };   /* in the save: 3 is a level that was just won, 4 one whose place on the map shows it */

static const wchar_t *in_folder(const wchar_t *name, wchar_t path[MAX_PATH + 64])
{
    swprintf(path, MAX_PATH + 64, L"%ls\\%ls", settings_folder(), name);
    return path;
}

typedef struct { char *text; json *root; } json_file;

static json_file open_json(const wchar_t *path)
{
    json_file f = { 0 };
    size_t length = 0;
    const char *from;
    if ((f.text = read_file(path, &length))) {
        from = f.text;
        if (length >= 3 && !memcmp(from, "\xef\xbb\xbf", 3)) { from += 3; length -= 3; }
        f.root = json_read(from, length);
    }
    return f;
}
static json_file open_ours(const wchar_t *name) { wchar_t path[MAX_PATH + 64]; return open_json(in_folder(name, path)); }
static void close_json(json_file *f) { json_free(f->root); free(f->text); *f = (json_file){ 0 }; }

const wchar_t *old_saves_folder(void)
{
    static wchar_t folder[MAX_PATH + 64];
    if (!*folder) { in_folder(L"Old Saves\\", folder); CreateDirectoryW(folder, NULL); }
    return folder;
}

/* ------------------------------------------------------------ worlds and plants */

static void wide(const char *text, wchar_t *out, int size) { if (!MultiByteToWideChar(CP_UTF8, 0, text, -1, out, size)) *out = 0; }

game_data *data_load(void)
{
    game_data *d = calloc(1, sizeof *d);
    json_file f = open_ours(L"Game.json");
    const json *from = json_get(f.root, "data"), *plants = json_get(from, "plants"), *worlds = json_get(from, "worlds");
    if (!d || !plants || !worlds || !worlds->count || json_number(f.root, "format", 1) != DATA_FORMAT) { close_json(&f); free(d); return NULL; }
    d->text = f.text;
    d->root = f.root;
    for (const json *p = plants->first; p && d->plants < MOST_PLANTS; p = p->next) {
        game_plant *g = &d->plant[d->plants++];
        snprintf(g->code, sizeof g->code, "%s", json_string(p, "code"));
        wide(json_string(p, "name"), g->name, 64);
        g->start = json_true(p, "start");
    }
    for (const json *p = worlds->first; p && d->worlds < MOST_WORLDS; p = p->next) {
        game_world *w = &d->world[d->worlds++];
        const json *levels = json_get(p, "levels"), *gains = json_get(p, "plants"), *upgrades = json_get(p, "upgrades");
        w->source = p;
        w->id = (int)json_number(p, "id", -1);
        w->always = json_true(p, "always");
        w->levels = levels ? levels->count : 0;
        w->original = (int)json_number(p, "original", 0);
        if (w->original > w->levels) w->original = w->levels;
        wide(json_string(p, "name"), w->name, 48);
        for (const json *g = gains ? gains->first : NULL; g && w->plants < MOST_GAINS; g = g->next) {
            int id = (int)json_number(g, "id", -1), i = 0;
            for (const json *q = plants->first; q && json_number(q, "id", -2) != id; q = q->next) i++;
            if (i >= d->plants) continue;
            w->plant[w->plants++] = (gain){ i, (int)json_number(g, "level", 0), (int)json_number(g, "after", 0), (int)json_number(g, "side", 0) };
            d->plant[i].by_world = true;
        }
        const json *sides = json_get(p, "sides");
        for (const json *side = sides ? sides->first : NULL; side && w->sides < MOST_SIDES; side = side->next) w->side_after[w->sides++] = (int)json_number(side, "after", 0);
        for (const json *u = upgrades ? upgrades->first : NULL; u && w->upgrades < MOST_GAINS; u = u->next) w->upgrade[w->upgrades++] = (int)json_number(u, "level", 0);
        /* In the order in which they come; those behind an extra level last. */
        for (int i = 1; i < w->plants; i++) for (int k = i; k && (w->plant[k].level ? w->plant[k].level : 999) < (w->plant[k - 1].level ? w->plant[k - 1].level : 999); k--) {
            gain g = w->plant[k];
            w->plant[k] = w->plant[k - 1];
            w->plant[k - 1] = g;
        }
    }
    return d;
}

void data_free(game_data *d)
{
    if (!d) return;
    json_free(d->root);
    free(d->text);
    free(d);
}

BYTE *data_pictures(const game_data *d, DWORD *size)
{
    const char *text = json_string(json_get(d->root, "data"), "sheet");
    BYTE *out = NULL;
    *size = 0;
    if (CryptStringToBinaryA(text, 0, CRYPT_STRING_BASE64, NULL, size, NULL, NULL) && *size && (out = malloc(*size)) &&
        !CryptStringToBinaryA(text, 0, CRYPT_STRING_BASE64, out, size, NULL, NULL)) { free(out); out = NULL; }
    return out;
}

static bool comes(const game_world *w, int after, int level) { return level >= 0 && (after ? after <= level : level >= w->levels); }

void progress_set_world(const game_data *d, progress *p, int world, int level)
{
    const game_world *w = &d->world[world];
    if (level > w->levels) level = w->levels;
    if (level < 0 && w->always) level = 0;
    p->level[world] = level;
    for (int i = 0; i < w->sides; i++) p->side[world][i] = p->side[world][i] && level >= w->side_after[i];
    for (int i = 0; i < w->plants; i++) {
        const gain *g = &w->plant[i];
        bool *has = &p->plant[g->plant];
        /* The prize of a side level is not given by a main level. Who has it keeps it as long as the way to it is won. */
        *has = d->plant[g->plant].start || (g->level ? comes(w, g->level, level) : *has && level >= g->after);
    }
}

int progress_sides(const game_data *d, const progress *p, int world)
{
    int n = 0;
    for (int i = 0; i < d->world[world].sides; i++) n += p->side[world][i];
    return n;
}

void progress_set_sides(const game_data *d, progress *p, const progress *now, int world, bool won)
{
    const game_world *w = &d->world[world];
    if (won && p->level[world] < w->levels) return;
    bool none = !won && progress_sides(d, now, world) == w->sides;
    for (int i = 0; i < w->sides; i++) p->side[world][i] = won || (!none && now->side[world][i]);
    for (int i = 0; i < w->plants; i++) if (!w->plant[i].level) p->plant[w->plant[i].plant] = won || (!none && now->plant[w->plant[i].plant]) || d->plant[w->plant[i].plant].start;
}

int progress_skip_original(const game_data *d, progress *p)
{
    int changed = 0;
    for (int i = 0; i < d->worlds; i++) if (d->world[i].original && p->level[i] < d->world[i].original) { progress_set_world(d, p, i, d->world[i].original); changed++; }
    return changed;
}

/* ------------------------------------------------------------ reading a player */

/* A value in the save, unless the wish has another one. */
static bool has(const json *player, const char *list, const char *name, double least, const json *wish, const char *wishes)
{
    const json *w = json_get(json_get(wish, wishes), name);
    if (w) return w->type == JSON_TRUE;
    return json_number(json_get(json_get(player, list), name), "progress", 0) >= least;
}

static void read_player(const game_data *d, const json *player, const json *wish, progress *p)
{
    memset(p, 0, sizeof *p);
    p->coins = (long long)json_number(wish, "coins", json_number(player, "coin", 0));
    p->gems = (long long)json_number(wish, "gems", json_number(player, "gem", 0));
    for (int i = 0; i < d->plants; i++) p->plant[i] = d->plant[i].start || has(player, "plantProps", d->plant[i].code, 1, wish, "plants");
    for (int i = 0; i < d->worlds; i++) {
        const game_world *w = &d->world[i];
        const json *levels = json_get(w->source, "levels");
        char id[16];
        int n = 0;
        for (const json *places = levels ? levels->first : NULL; places; places = places->next, n++) {
            bool won = false;   /* a place with more than one level needs only one of them, as on the map */
            for (const json *l = places->first; l && !won; l = l->next) won = l->text && has(player, "levelProps", l->text, WON, wish, "levels");
            if (!won) break;
        }
        const json *sides = json_get(w->source, "sides");
        n = n < 0 ? 0 : n;
        int k = 0;
        for (const json *side = sides ? sides->first : NULL; side && k < w->sides; side = side->next, k++) {
            const json *ids = json_get(side, "ids");
            for (const json *l = ids ? ids->first : NULL; l && !p->side[i][k]; l = l->next) p->side[i][k] = l->text && has(player, "levelProps", l->text, WON, wish, "levels");
        }
        snprintf(id, sizeof id, "%d", w->id);
        const json *wished = json_get(json_get(wish, "worlds"), id);
        bool open = w->always || n || (wished ? wished->type == JSON_TRUE : json_true(json_get(json_get(player, "worldProps"), id), "unlocked"));
        if (wished && wished->type == JSON_FALSE && !w->always) open = false;
        p->level[i] = open ? n : -1;
    }
}

/* A player's part of the save. The game exports exactly this. */
static bool is_player(const json *p) { return json_get(p, "levelProps") && json_get(p, "plantProps") && json_get(p, "coin"); }

static const json *current_player(const json *save)
{
    const json *p = json_get(save, "players");
    int i = (int)json_number(save, "index", 0);
    for (p = p ? p->first : NULL; p && i > 0; i--) p = p->next;
    return is_player(p) ? p : NULL;
}

bool save_load(const game_data *d, progress *now, progress *then)
{
    json_file save = open_ours(L"Save.json"), wish = open_ours(L"Wishes.json");
    const json *player = current_player(save.root), *other = json_get(wish.root, "replace");
    if (other) player = other;
    if (player) { read_player(d, player, NULL, now); read_player(d, player, wish.root, then); }
    close_json(&wish);
    close_json(&save);
    return player != NULL;
}

bool save_describe(const game_data *d, const wchar_t *file, wchar_t *text, int size)
{
    json_file f = open_json(file);
    bool ok = is_player(f.root);
    if (ok) {
        int won = 0, plants = 0;
        const json *levels = json_get(f.root, "levelProps");
        for (const json *l = levels->first; l; l = l->next) won += json_number(l, "progress", 0) >= WON;
        progress p;
        if (d) read_player(d, f.root, NULL, &p);
        for (int i = 0; d && i < d->plants; i++) plants += p.plant[i];
        if (d) swprintf(text, (size_t)size, L"%d Levels Won, %d Plants", won, plants);
        else swprintf(text, (size_t)size, L"%d Levels Won", won);
    }
    close_json(&f);
    return ok;
}

/* ------------------------------------------------------------------ the wishes */

/* Each wish has its own number, so that the game grants it only once. */
static void begin_wish(text_buffer *t)
{
    FILETIME now;
    GetSystemTimePreciseAsFileTime(&now);
    text_print(t, "{\"id\":\"%08lx%08lx\"", now.dwHighDateTime, now.dwLowDateTime);
}

static bool end_wish(text_buffer *t, const wchar_t *name)
{
    wchar_t path[MAX_PATH + 64];
    text_add(t, "}", 1);
    bool ok = !t->failed && write_file(in_folder(name, path), t->data, t->length);
    text_free(t);
    return ok;
}

typedef struct { text_buffer text; int count; } wish_list;
static void wish_for(wish_list *l, const char *name, bool value)
{
    text_print(&l->text, l->count++ ? "," : "");
    text_quote(&l->text, name);
    text_print(&l->text, value ? ":true" : ":false");
}

bool wish_save(const game_data *d, const progress *now, const progress *then)
{
    wish_list levels = { 0 }, plants = { 0 }, upgrades = { 0 }, worlds = { 0 };
    json_file old = open_ours(L"Wishes.json");
    const json *other = json_get(old.root, "replace");
    for (int i = 0; i < d->worlds; i++) {
        const game_world *w = &d->world[i];
        int n = then->level[i], at = 0;
        char id[16];
        const json *list = json_get(w->source, "sides");
        for (const json *side = list ? list->first : NULL; side && at < w->sides; side = side->next, at++) {
            const json *ids = json_get(side, "ids");
            if (then->side[i][at] != now->side[i][at]) for (const json *l = ids ? ids->first : NULL; l; l = l->next) if (l->text) wish_for(&levels, l->text, then->side[i][at]);
        }
        at = 0;
        if (n == now->level[i]) continue;
        snprintf(id, sizeof id, "%d", w->id);
        wish_for(&worlds, id, n >= 0);
        list = json_get(w->source, "levels");
        for (const json *place = list ? list->first : NULL; place; place = place->next, at++)
            for (const json *l = place->first; l; l = l->next) if (l->text) wish_for(&levels, l->text, at < n);
        list = json_get(w->source, "upgrades");
        for (const json *u = list ? list->first : NULL; u; u = u->next) wish_for(&upgrades, json_string(u, "id"), comes(w, (int)json_number(u, "level", 0), n));
    }
    for (int i = 0; i < d->plants; i++) if (then->plant[i] != now->plant[i]) wish_for(&plants, d->plant[i].code, then->plant[i]);

    bool coins = then->coins != now->coins, gems = then->gems != now->gems, ok = true;
    if (!levels.count && !plants.count && !worlds.count && !coins && !gems && !other) wish_forget();
    else {
        text_buffer t = { 0 };
        begin_wish(&t);
        if (other) { text_print(&t, ",\"replace\":"); text_add(&t, other->raw, other->raw_length); }
        if (coins) text_print(&t, ",\"coins\":%lld", then->coins);
        if (gems) text_print(&t, ",\"gems\":%lld", then->gems);
        struct { const char *name; wish_list *list; } all[] = { { "levels", &levels }, { "plants", &plants }, { "upgrades", &upgrades }, { "worlds", &worlds } };
        for (int i = 0; i < 4; i++) if (all[i].list->count) {
            text_print(&t, ",\"%s\":{", all[i].name);
            text_add(&t, all[i].list->text.data, all[i].list->text.length);
            text_add(&t, "}", 1);
            t.failed |= all[i].list->text.failed;
        }
        ok = end_wish(&t, L"Wishes.json");
    }
    text_free(&levels.text);
    text_free(&plants.text);
    text_free(&upgrades.text);
    text_free(&worlds.text);
    close_json(&old);
    return ok;
}

bool wish_forget(void)
{
    wchar_t path[MAX_PATH + 64];
    return DeleteFileW(in_folder(L"Wishes.json", path));
}

static bool wish_replace(const json *player)
{
    if (!is_player(player)) return false;
    text_buffer t = { 0 };
    begin_wish(&t);
    text_print(&t, ",\"replace\":");
    text_add(&t, player->raw, player->raw_length);
    return end_wish(&t, L"Wishes.json");
}

bool save_bring_back(const wchar_t *file)
{
    json_file f = open_json(file);
    bool ok = wish_replace(f.root);
    close_json(&f);
    return ok;
}

/* ------------------------------------------------------- for the Toolbox */

bool save_replace(const char *text)
{
    json *player = json_read(text, strlen(text));
    bool ok = wish_replace(player);
    json_free(player);
    return ok;
}

static char *copy_raw(const json *j)
{
    char *text = j ? malloc(j->raw_length + 1) : NULL;
    if (text) { memcpy(text, j->raw, j->raw_length); text[j->raw_length] = 0; }
    return text;
}

char *save_text(void)
{
    json_file save = open_ours(L"Save.json"), wish = open_ours(L"Wishes.json");
    const json *other = json_get(wish.root, "replace");
    char *text = copy_raw(other ? other : current_player(save.root));
    close_json(&wish);
    close_json(&save);
    return text;
}

bool wish_waits(void) { wchar_t path[MAX_PATH + 64]; return GetFileAttributesW(in_folder(L"Wishes.json", path)) != INVALID_FILE_ATTRIBUTES; }

FILETIME save_time(void)
{
    wchar_t path[MAX_PATH + 64];
    WIN32_FILE_ATTRIBUTE_DATA a = { 0 };
    GetFileAttributesExW(in_folder(L"Save.json", path), GetFileExInfoStandard, &a);
    return a.ftLastWriteTime;
}

char *keys_text(void)
{
    json_file save = open_ours(L"Save.json");
    char *text = copy_raw(json_get(save.root, "keys"));
    close_json(&save);
    return text;
}

bool keys_use(const char *keys)
{
    json *k = json_read(keys, strlen(keys));   /* it goes into a script, so it has to be what it says */
    text_buffer t = { 0 };
    begin_wish(&t);
    text_print(&t, ",\"keys\":");
    if (k) text_add(&t, k->raw, k->raw_length);
    else t.failed = true;
    json_free(k);
    return end_wish(&t, L"Keys.json");
}

static void keep(const json *player, const wchar_t *before)
{
    wchar_t path[MAX_PATH + 128];
    SYSTEMTIME t;
    GetLocalTime(&t);
    swprintf(path, MAX_PATH + 128, L"%ls%04d-%02d-%02d %02d.%02d.%02d.json", old_saves_folder(), t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
    log_line(L"the save from before the %ls: %ls", before, player && write_file(path, player->raw, player->raw_length) ? path : L"NOT KEPT");
}

void save_keep(void)
{
    json_file save = open_ours(L"Save.json");
    if (save.root) keep(current_player(save.root), L"new version");
    close_json(&save);
}

bool save_export(const wchar_t *file)
{
    json_file save = open_ours(L"Save.json");
    const json *p = current_player(save.root);
    bool ok = p && write_file(file, p->raw, p->raw_length);
    close_json(&save);
    return ok;
}

/* --------------------------------------------------------- talking to Save.js */

void save_script_head(text_buffer *script, const wchar_t *version, bool full_screen)
{
    wchar_t path[MAX_PATH + 64], known[24] = L"";
    json_file wish = open_ours(L"Wishes.json"), keys = open_ours(L"Keys.json"), data = open_ours(L"Game.json");
    wide(json_string(data.root, "version"), known, 24);
    text_print(script, "const WISH = ");
    if (wish.root) text_add(script, wish.root->raw, wish.root->raw_length);
    else text_print(script, "null");
    text_print(script, ";\nconst KEYS = ");
    if (keys.root) text_add(script, keys.root->raw, keys.root->raw_length);
    else text_print(script, "null");
    text_print(script, ";\nconst FULL_SCREEN = %s", full_screen ? "true" : "false");
    text_print(script, ";\nconst WANTS_DATA = %s;\n", json_get(data.root, "data") && json_number(data.root, "format", 1) == DATA_FORMAT && !wcscmp(known, version) ? "false" : "true");
    if (wish.text && !wish.root) log_line(L"%ls cannot be read and is left out", in_folder(L"Wishes.json", path));
    close_json(&wish);
    close_json(&keys);
    close_json(&data);
}

static bool begins(const char *text, const char *with) { return !strncmp(text, with, strlen(with)); }

void save_hear(const char *message, size_t length, const wchar_t *version)
{
    wchar_t path[MAX_PATH + 64];
    if (begins(message, "{\"kind\":\"save\"")) { write_file(in_folder(L"Save.json", path), message, length); return; }
    json *m = json_read(message, length);
    const char *kind = json_string(m, "kind");
    if (!strcmp(kind, "before")) keep(json_get(m, "player"), L"change");
    else if (!strcmp(kind, "granted")) {
        json_file wish = open_ours(L"Wishes.json");
        if (!strcmp(json_string(wish.root, "id"), json_string(m, "id")) && wish_forget()) log_line(L"the wishes are in the save");
        close_json(&wish);
    } else if (!strcmp(kind, "data")) {
        text_buffer t = { 0 };
        text_print(&t, "{\"version\":\"%ls\",\"format\":%d,\"data\":", version, DATA_FORMAT);
        text_add(&t, message, length);
        text_add(&t, "}", 1);
        if (!t.failed && write_file(in_folder(L"Game.json", path), t.data, t.length)) log_line(L"the worlds and plants of %ls are known", version);
        text_free(&t);
    } else if (!strcmp(kind, "failed")) log_line(L"Save.js: %hs", json_string(m, "why"));
    json_free(m);
}

/* SPDX-License-Identifier: Apache-2.0 */
/* The player's save, as far as the launcher knows it, and what the player wishes to change (docs/Architecture.md, "The Save").
 *
 * In our folder:  Game.json    worlds, plants and pictures of the installed version, read by Save.js at its first start
 *                 Save.json    the newest copy of the save, from the last time the game ran
 *                 Wishes.json  what the next Play puts into the save
 *                 Keys.json    the keys from the Keybind Editor, which the game takes over once
 *                 Old Saves\   a copy from before each change, in the format of the game's own Export */
#pragma once
#include "Json.h"
#include <windows.h>

enum { MOST_WORLDS = 40, MOST_PLANTS = 512, MOST_GAINS = 24, MOST_SIDES = 96 };

/* A plant's place in `plant`, and the main level after which it comes; 0: the prize of side level number `side`, behind main level `after`. */
typedef struct { int plant, level, after, side; } gain;
typedef struct {
    int id;
    wchar_t name[48];
    bool always;                             /* open from the start, as Ancient Egypt */
    int original;                            /* so many of its first main levels are from PvZ2 itself; 0: a new world */
    int levels, sides, plants, upgrades;     /* side levels are extra ones such as 20-1, and those of the plant quests */
    int side_after[MOST_SIDES];              /* the main level that opens each */
    gain plant[MOST_GAINS];
    int upgrade[MOST_GAINS];                 /* the main level after which each comes */
    const json *source;
} game_world;
typedef struct {
    char code[48];
    wchar_t name[64];
    bool start, by_world;                    /* the player always has it; a world gives it */
} game_plant;
typedef struct {
    char *text;
    json *root;
    int worlds, plants;
    game_world world[MOST_WORLDS];
    game_plant plant[MOST_PLANTS];
} game_data;

typedef struct {
    int level[MOST_WORLDS];                  /* the main levels won without a gap, or -1 for a locked world */
    bool side[MOST_WORLDS][MOST_SIDES];      /* the side levels won */
    bool plant[MOST_PLANTS];
    long long coins, gems;
} progress;

/* NULL until the game has run once with this version. */
game_data *data_load(void);
void data_free(game_data *d);
/* The pictures of all plants: a PNG, 16 in a row, 56 by 48 each. The caller frees it. */
BYTE *data_pictures(const game_data *d, DWORD *size);

/* Changes a world to so many levels won, with its plants: what comes on the way is unlocked, what comes later is not. */
void progress_set_world(const game_data *d, progress *p, int world, int level);

/* All side levels of a finished world, with their plants: won, or as they were in `now`, or none when all were won there. */
void progress_set_sides(const game_data *d, progress *p, const progress *now, int world, bool won);
/* How many of them are won. */
int progress_sides(const game_data *d, const progress *p, int world);

/* The levels of PvZ2 itself count as won. Later levels, new worlds, extra levels and quests stay, and nobody loses what is won already.
 * The number of worlds that changed. */
int progress_skip_original(const game_data *d, progress *p);

/* What the player has, and what it becomes at the next Play: the same when nothing is wished. False: no copy of the save yet. */
bool save_load(const game_data *d, progress *now, progress *then);
/* Keeps the difference as the wish for the next Play. No difference takes the wish away. */
bool wish_save(const game_data *d, const progress *now, const progress *then);
/* Takes everything back that has not been played yet. False: there was nothing. */
bool wish_forget(void);

/* An old copy, or a file that the game exported, for the next Play. False: it is no save. */
bool save_bring_back(const wchar_t *file);
/* For the Save Editor: the player's save as the next Play would find it, without the wishes of the cheat window. Free it; NULL: no copy of it yet. */
char *save_text(void);
/* The same as save_bring_back, from a text. */
bool save_replace(const char *text);
/* True when the next Play changes the save. */
bool wish_waits(void);
/* When the game last changed the save, for a comparison. */
FILETIME save_time(void);
/* For the Keybind Editor: the player's keys as {"Game_Pause":"SPACE",...}; free it. NULL: not known yet. */
char *keys_text(void);
/* The next Play gives these to the game, {"Game_Pause":"KEY_P"}. The others stay as they are. */
bool keys_use(const char *keys);
/* Puts the newest copy into the old ones, before a change of the game. */
void save_keep(void);
/* Writes the newest copy in the format of the game's Export. */
bool save_export(const wchar_t *file);
/* "12 Levels Won, 8 Plants". False: it is no save. */
bool save_describe(const game_data *d, const wchar_t *file, wchar_t *text, int size);
/* The folder of the old copies, with a \ at its end. */
const wchar_t *old_saves_folder(void);

/* The lines above Save.js. */
void save_script_head(text_buffer *script, const wchar_t *version, bool full_screen);
/* A message from Save.js. It comes on the game's thread, while the launcher's windows are hidden. */
void save_hear(const char *message, size_t length, const wchar_t *version);

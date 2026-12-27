/* SPDX-License-Identifier: Apache-2.0 */
/* What the launcher's windows share. */
#pragma once
#include "../game/Json.h"
#include "../game/Settings.h"
#include "../game/Versions.h"

#define LAUNCHER_NAME L"Gardendless Launcher"

enum { IDR_LOGO = 10, IDR_LOOK, IDR_SAVE, IDR_READ, IDR_LEVEL, IDI_LAUNCHER = 1 };

extern settings g_settings;
extern wchar_t g_game[MAX_PATH];    /* PvZ2_GE.exe, or "" */
extern wchar_t g_version[24];       /* the game's */

/* Adds one of our scripts for the game, from the resources. */
void launcher_script(text_buffer *to, int id);
/* Looks for the game again and shows what was found. */
void launcher_refresh(void);
/* Asks for the game's folder. False: cancelled, or it has no game, which the player has been told. */
bool launcher_choose_game(HWND owner, wchar_t program[MAX_PATH]);
/* The game's state in words: "0.16.31, Tested with This Launcher". */
void launcher_game_text(const wchar_t *program, const wchar_t *version, wchar_t *text, int size);
/* A size for 96 dpi, for this window. */
int launcher_scale(HWND h, int v);
HFONT launcher_font(HWND h, int size, int weight);
/* 7:43 PM. */
const wchar_t *launcher_time(const SYSTEMTIME *t, wchar_t out[16]);
/* 1234567 as 1,234,567. */
const wchar_t *launcher_number(long long n, wchar_t out[32]);

/* Downloads this version of the game and opens its Setup. */
void launcher_get(const download *d);
/* Gets the new launcher's Setup and lets it replace this one. A portable launcher only opens the page. */
void launcher_update_self(const download *d);
bool launcher_is_installed(void);
/* Asks which versions are out. An open Options window hears of the answer too, with OPTIONS_VERSIONS. */
void launcher_ask_versions(bool now);
enum { OPTIONS_VERSIONS = WM_APP + 20 };
/* The start screen's picture, as it is behind this child window of it. */
void launcher_background(HWND child, HDC dc);
/* A message with OK. */
void launcher_tell(HWND owner, const wchar_t *title, const wchar_t *text);

/* A question with this answer or Cancel. */
bool launcher_ask(HWND owner, const wchar_t *title, const wchar_t *text, const wchar_t *yes);

/* The windows above the start screen: one at a time, and the one below waits. The size is at 96 dpi, without the frame. */
void launcher_register(const wchar_t *kind, WNDPROC proc);
void launcher_modal(HWND owner, const wchar_t *kind, const wchar_t *title, int width, int height, int focus);
void launcher_close_modal(HWND h);
/* A white page for their tabs. It passes commands on to its window. */
HWND launcher_page(HWND parent, int x, int y, int w, int h, bool visible);

void options_open(HWND owner);
void cheats_open(HWND owner);
/* Asks, and keeps the wish for the next Play. False: nothing was changed. */
bool cheats_skip_original(HWND owner);

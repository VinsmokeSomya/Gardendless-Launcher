/* SPDX-License-Identifier: Apache-2.0 */
/* What the launcher's windows share. */
#pragma once
#include "../game/Settings.h"

#define LAUNCHER_NAME L"Gardendless Launcher"

enum { IDR_LOGO = 10, IDR_LOOK = 11, IDI_LAUNCHER = 1 };

extern settings g_settings;
extern wchar_t g_game[MAX_PATH];    /* PvZ2_GE.exe, or "" */
extern wchar_t g_version[24];       /* the game's */

/* Looks for the game again and shows what was found. */
void launcher_refresh(void);
/* Asks for the game's folder. False: cancelled, or it has no game, which the player has been told. */
bool launcher_choose_game(HWND owner, wchar_t program[MAX_PATH]);
/* The game's state in words: "0.16.31, Tested with This Launcher". */
void launcher_game_text(const wchar_t *program, const wchar_t *version, wchar_t *text, int size);
/* A size for 96 dpi, for this window. */
int launcher_scale(HWND h, int v);
HFONT launcher_font(HWND h, int size, int weight);

void options_open(HWND owner);

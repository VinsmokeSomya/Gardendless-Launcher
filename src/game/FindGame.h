/* SPDX-License-Identifier: Apache-2.0 */
/* Finds the installed game and its version. */
#pragma once
#include <windows.h>
#include <stdbool.h>

#define GAME_PROGRAM L"PvZ2_GE.exe"

/* Looks at the place the player chose, then at what Windows knows about installed programs, then at the usual folder. */
bool find_game(const wchar_t *chosen, wchar_t program[MAX_PATH]);
/* True for a PvZ2_GE.exe that has the game's files beside it. */
bool is_game(const wchar_t *program);
/* "0.16.31", or "" when it cannot be read. */
void game_version(const wchar_t *program, wchar_t version[24]);
/* Is this copy running, no matter who started it? */
bool game_runs(const wchar_t *program);

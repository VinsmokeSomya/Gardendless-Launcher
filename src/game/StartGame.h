/* SPDX-License-Identifier: Apache-2.0 */
/* Starts the game and hands it our script, before its page has drawn anything (docs/Architecture.md). */
#pragma once
#include <windows.h>
#include <stdbool.h>

/* What the window gets as `message`, with one of these in wParam. */
enum {
    GAME_SHOWN,        /* its window is there: the launcher can hide */
    GAME_ENDED,        /* the player closed it */
    GAME_NOT_STARTED   /* it could not be started, or ended before its page was there; lParam is Windows' error or the exit code */
};

/* Starts it on a thread of its own, which lives as long as the game does. `script` is UTF-8 and is copied. What it gives to tellLauncher() comes
 * to `hear`, on that thread and sometimes twice. The game ends when this process ends: only we hold the other end of its pipe. */
typedef void (*hear_message)(const char *message, size_t length);
bool start_game(const wchar_t *program, const char *script, hear_message hear, HWND window, UINT message);

/* The same, but nobody sees or hears it, and its save is in `folder`, not the player's. There is no GAME_SHOWN. One at a time. */
bool start_quiet_game(const wchar_t *program, const wchar_t *folder, const char *script, hear_message hear, HWND window, UINT message);
/* Ends the quiet one at once; GAME_ENDED comes when it is gone. */
void stop_quiet_game(void);

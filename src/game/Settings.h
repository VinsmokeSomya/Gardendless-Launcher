/* SPDX-License-Identifier: Apache-2.0 */
/* Where our own things are kept, and what the player chose. An installed launcher uses %APPDATA%\Gardendless Launcher; a portable one, with a file
 * "portable" beside it, uses the folder "Data" there. */
#pragma once
#include <windows.h>
#include <stdbool.h>

typedef struct {
    wchar_t game[MAX_PATH];   /* PvZ2_GE.exe, chosen by the player; empty: look for it */
    bool show_launcher;       /* false: starting the launcher starts the game */
    bool look;                /* our new look */
    bool full_screen;         /* the game opens in full screen */
    bool betas;               /* tell about beta versions of the game too */
} settings;

void settings_load(settings *s);
bool settings_save(const settings *s);
/* The folder with settings.ini and the launcher's log, made when it is missing. */
const wchar_t *settings_folder(void);
/* The same for what is large and can be made again: downloads, and what the Toolbox took from the game. It is not in the roaming folder. */
const wchar_t *cache_folder(void);
/* A whole file, with a zero behind it; free it. NULL: not there, or larger than 64 MB. */
char *read_file(const wchar_t *path, size_t *length);
/* All or nothing: half a file never takes the place of a good one. */
bool write_file(const wchar_t *path, const char *text, size_t length);
/* The Toolbox is a program of its own and has its own log. */
void log_to(const wchar_t *name);
/* One line in the log. */
void log_line(const wchar_t *format, ...);

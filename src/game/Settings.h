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
    bool betas;               /* tell about beta versions of the game too */
} settings;

void settings_load(settings *s);
bool settings_save(const settings *s);
/* The folder with settings.ini and the launcher's log, made when it is missing. */
const wchar_t *settings_folder(void);
/* One line in the launcher's log. */
void log_line(const wchar_t *format, ...);

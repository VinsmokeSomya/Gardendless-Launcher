/* SPDX-License-Identifier: Apache-2.0 */
/* The Toolbox: a window of its own, in a process of its own, with the tools of the game's makers (docs/Architecture.md). */
#pragma once
#include <windows.h>
#include <stdbool.h>

/* Opens it, or brings an open one to the front. `tool` is one of the names in src/toolbox/Shell.vue. */
void toolbox_open(HWND owner, const wchar_t *tool);
bool toolbox_is_open(void);
/* The program that was started with --toolbox=... runs this instead of the launcher. */
int toolbox_run(HINSTANCE self, const wchar_t *line, int show);

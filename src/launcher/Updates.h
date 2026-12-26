/* SPDX-License-Identifier: Apache-2.0 */
/* The small window above the update icon: which version is installed, which is out, and whether we tested it. */
#pragma once
#include <windows.h>
#include <stdbool.h>

void updates_toggle(HWND parent, int right, int bottom);
void updates_close(void);
/* Shows it again after something has changed. `answered`: the makers' page could be reached. */
void updates_refresh(bool answered);
/* The icon's orange dot: there is something to read here. */
bool updates_has_news(void);
/* The newest version in words, for the Options: "0.16.31 Is the Newest Stable Version". */
void updates_newest_text(wchar_t *text, int size, bool answered);

/* SPDX-License-Identifier: Apache-2.0 */
/* Which versions of the game are out, which one we tested, and whether there is a newer launcher. */
#pragma once
#include "Download.h"

typedef struct {
    download stable, beta;      /* the newest of each; an empty version: there is none */
    bool known;
    SYSTEMTIME when;            /* of the last answer, in the player's time */
    download launcher;          /* the newest launcher, from a file that is signed with our key; an empty version: no answer */
    wchar_t launcher_notes[300];
} versions;

/* The one this launcher was tested with. */
extern const download tested_version;

/* Asks the makers' page in the background, at most once an hour unless `now`. The window gets `message` when something is known, wParam: whether
 * the page answered. Without a connection the last answer counts. */
void versions_ask(bool now, HWND window, UINT message);
versions versions_get(void);

/* Below 0 when a is older than b, 0 when they are the same. */
int version_order(const wchar_t *a, const wchar_t *b);

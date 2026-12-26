/* SPDX-License-Identifier: Apache-2.0 */
/* Downloads one large file in the background, and checks it. A stopped download goes on where it was. */
#pragma once
#include <windows.h>
#include <stdbool.h>
#include "Json.h"

typedef struct {
    wchar_t url[512];
    wchar_t version[24];
    long long size;
    char sha256[65];
} download;

/* What the window gets as `message`: one of these in wParam. */
enum {
    DOWNLOAD_RUNS,      /* lParam: kilobytes that are here */
    DOWNLOAD_CHECKS,    /* all is here and is compared with its checksum */
    DOWNLOAD_READY,
    DOWNLOAD_STOPPED    /* lParam: why */
};
enum { STOPPED_BY_PLAYER, STOPPED_NO_CONNECTION, STOPPED_NO_ROOM, STOPPED_DAMAGED, STOPPED_NOT_WRITTEN };

bool download_begin(const download *d, HWND window, UINT message);
/* Stops it soon; DOWNLOAD_STOPPED comes when it has. What is here already stays. */
void download_cancel(void);
/* Where the file is, or will be. */
void download_path(const download *d, wchar_t path[MAX_PATH + 128]);
/* Is it completely here? Its checksum was right when it got this name. */
bool download_is_here(const download *d);
void download_delete(const download *d);
/* Deletes the Setup that brought this launcher. One that is still running stays until the next time. */
void download_delete_own(void);

/* A small text file, at most 4 MB. False: no connection, or the server says no. Our addresses are https; only tests may use another one. */
bool download_text(const wchar_t *url, text_buffer *text);
/* SHA-256 as 64 small letters and numbers. */
bool file_checksum(const wchar_t *path, char sha256[65]);

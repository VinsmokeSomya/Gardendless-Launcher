/* SPDX-License-Identifier: Apache-2.0 */
#include "Versions.h"
#include "Settings.h"
#include "Signature.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define RELEASES L"https://api.github.com/repos/NanGarden31415926/PvZ2-Gardendless-GitHubLevels/releases?per_page=30"
#define LAUNCHER_FILE L"https://github.com/VinsmokeSomya/Gardendless-Launcher/releases/latest/download/Update.txt"

const download tested_version = { GAME_SETUP_URL, GAME_TESTED, GAME_SETUP_SIZE, GAME_SETUP_SHA256 };

static versions g_versions;
static SRWLOCK g_lock = SRWLOCK_INIT;

int version_order(const wchar_t *a, const wchar_t *b)
{
    for (;;) {
        wchar_t *x, *y;
        long i = wcstol(a, &x, 10), k = wcstol(b, &y, 10);
        if (i != k) return i < k ? -1 : 1;
        if (!*x && !*y) return 0;
        a = *x ? x + 1 : x;
        b = *y ? y + 1 : y;
    }
}

versions versions_get(void)
{
    AcquireSRWLockShared(&g_lock);
    versions v = g_versions;
    ReleaseSRWLockShared(&g_lock);
    return v;
}

/* "v0.16.31" is a plain number. "0.16.28-beta" is not, and neither is "v0.16.26-pre", which GitHub does not mark as a pre-release. */
static bool read_tag(const char *tag, wchar_t version[24], bool *plain)
{
    if (*tag == 'v' || *tag == 'V') tag++;
    int n = 0, dots = 0;
    while ((tag[n] >= '0' && tag[n] <= '9') || (tag[n] == '.' && n && tag[n + 1] >= '0' && tag[n + 1] <= '9')) dots += tag[n++] == '.';
    if (!dots || n > 20) return false;
    for (int i = 0; i < n; i++) version[i] = (wchar_t)tag[i];
    version[n] = 0;
    *plain = !tag[n];
    return true;
}

static bool read_releases(const char *text, size_t length, versions *v)
{
    json *root = json_read(text, length);
    if (!root || root->type != JSON_LIST) { json_free(root); return false; }
    for (const json *r = root->first; r; r = r->next) {
        download d = { 0 };
        bool plain;
        if (json_true(r, "draft") || !read_tag(json_string(r, "tag_name"), d.version, &plain)) continue;
        download *best = plain && !json_true(r, "prerelease") ? &v->stable : &v->beta;
        if (*best->version && version_order(d.version, best->version) <= 0) continue;
        const json *assets = json_get(r, "assets");
        for (const json *a = assets ? assets->first : NULL; a; a = a->next) {
            const char *name = json_string(a, "name"), *sum = json_string(a, "digest");
            size_t n = strlen(name);
            if (!strstr(name, "Setup") || n < 4 || _stricmp(name + n - 4, ".exe") || strncmp(sum, "sha256:", 7) || strlen(sum) != 71) continue;
            MultiByteToWideChar(CP_UTF8, 0, json_string(a, "browser_download_url"), -1, d.url, 512);
            strcpy(d.sha256, sum + 7);
            d.size = (long long)json_number(a, "size", 0);
        }
        *best = d;
    }
    json_free(root);
    return *v->stable.version || *v->beta.version;
}

/* The value of a line "name=value". */
static bool read_line(const char *text, const char *name, char *out, size_t size)
{
    size_t n = strlen(name);
    for (const char *p = text; p; p = strchr(p, '\n'), p = p ? p + 1 : NULL) {
        if (strncmp(p, name, n) || p[n] != '=') continue;
        size_t length = strcspn(p + n + 1, "\r\n");
        if (length >= size) return false;
        memcpy(out, p + n + 1, length);
        out[length] = 0;
        return true;
    }
    return false;
}

/* scripts/release/Make-Update-File.ps1 writes this file. Everything above its last line is signed. */
static bool read_launcher(char *text, versions *v)
{
    char signature[140], version[24], url[512], size[24], notes[900];
    char *last = strstr(text, "signature=");
    if (!last || !read_line(last, "signature", signature, sizeof signature) || !signed_by_us(text, (size_t)(last - text), signature)) { log_line(L"the launcher's update file is not signed by us"); return false; }
    *last = 0;
    download d = { 0 };
    if (!read_line(text, "version", version, sizeof version) || !read_line(text, "setup", url, sizeof url) || !read_line(text, "size", size, sizeof size) ||
        !read_line(text, "sha256", d.sha256, sizeof d.sha256) || !read_line(text, "notes", notes, sizeof notes)) return false;
    MultiByteToWideChar(CP_UTF8, 0, version, -1, d.version, 24);
    MultiByteToWideChar(CP_UTF8, 0, url, -1, d.url, 512);
    MultiByteToWideChar(CP_UTF8, 0, notes, -1, v->launcher_notes, 300);
    d.size = _strtoi64(size, NULL, 10);
    v->launcher = d;
    return true;
}

typedef struct { HWND window; UINT message; bool now; } question;

static DWORD WINAPI ask(void *p)
{
    question q = *(question *)p;
    wchar_t path[MAX_PATH + 32];
    text_buffer text = { 0 };
    versions v = { 0 };
    WIN32_FILE_ATTRIBUTE_DATA a;
    FILETIME now, kept = { 0 };
    bool answered = false;
    free(p);
    swprintf(path, MAX_PATH + 32, L"%ls\\Releases.json", settings_folder());
    GetSystemTimeAsFileTime(&now);
    if (GetFileAttributesExW(path, GetFileExInfoStandard, &a)) kept = a.ftLastWriteTime;
    ULONGLONG age = (((ULONGLONG)now.dwHighDateTime << 32 | now.dwLowDateTime) - ((ULONGLONG)kept.dwHighDateTime << 32 | kept.dwLowDateTime)) / 10000000;

    /* GitHub answers a PC only sixty times an hour. */
    if ((q.now || age > 3600) && download_text(RELEASES, &text) && read_releases(text.data, text.length, &v)) {
        answered = true;
        kept = now;
        HANDLE f = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
        DWORD n;
        if (f != INVALID_HANDLE_VALUE) { WriteFile(f, text.data, (DWORD)text.length, &n, NULL); CloseHandle(f); }
    } else {
        text_free(&text);
        v = (versions){ 0 };
        HANDLE f = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
        char part[8192];
        DWORD n;
        while (f != INVALID_HANDLE_VALUE && ReadFile(f, part, sizeof part, &n, NULL) && n) text_add(&text, part, n);
        if (f != INVALID_HANDLE_VALUE) CloseHandle(f);
        if (!text.length || !read_releases(text.data, text.length, &v)) v = (versions){ 0 };
        answered = !q.now && age <= 3600 && *v.stable.version;
    }
    text_free(&text);
    if (download_text(LAUNCHER_FILE, &text)) read_launcher(text.data, &v);
    text_free(&text);
    if (*v.stable.version || *v.beta.version || *v.launcher.version) {
        SYSTEMTIME utc;
        v.known = *v.stable.version || *v.beta.version;
        FileTimeToSystemTime(&kept, &utc);
        SystemTimeToTzSpecificLocalTime(NULL, &utc, &v.when);
        AcquireSRWLockExclusive(&g_lock);
        g_versions = v;
        ReleaseSRWLockExclusive(&g_lock);
        log_line(L"versions of the game: stable %ls, beta %ls%ls", v.stable.version, v.beta.version, answered ? L"" : L" (an older answer)");
    }
    PostMessageW(q.window, q.message, answered, 0);
    return 0;
}

void versions_ask(bool now, HWND window, UINT message)
{
    question *q = malloc(sizeof *q);
    if (!q) return;
    *q = (question){ window, message, now };
    HANDLE thread = CreateThread(NULL, 0, ask, q, 0, NULL);
    if (thread) CloseHandle(thread);
    else free(q);
}

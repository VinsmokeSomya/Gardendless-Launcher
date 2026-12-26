/* SPDX-License-Identifier: Apache-2.0 */
#include "Download.h"
#include "Settings.h"
#include <bcrypt.h>
#include <shlobj.h>
#include <stdio.h>
#include <stdlib.h>
#include <winhttp.h>

enum { BLOCK = 1 << 18, TRIES = 6 };

static volatile LONG g_cancel;

typedef struct { HINTERNET session, connection, request; } line;

static void hang_up(line *l)
{
    if (l->request) WinHttpCloseHandle(l->request);
    if (l->connection) WinHttpCloseHandle(l->connection);
    if (l->session) WinHttpCloseHandle(l->session);
    *l = (line){ 0 };
}

/* The tests keep everything in folders of their own. */
static bool testing(void) { return GetEnvironmentVariableW(L"GARDENDLESS_LAUNCHER_DATA", NULL, 0) != 0; }

/* Asks for a file from this place on. The answer's status, or 0 without a connection. */
static DWORD call(line *l, const wchar_t *url, long long from)
{
    wchar_t host[256], path[1024], range[64], server[600];
    URL_COMPONENTSW u = { .dwStructSize = sizeof u, .lpszHostName = host, .dwHostNameLength = 256, .lpszUrlPath = path, .dwUrlPathLength = 1024 };
    DWORD status = 0, size = sizeof status;
    *l = (line){ 0 };
    /* Instead of GitHub they ask a server on this PC, which has bad days on purpose. */
    if (testing() && GetEnvironmentVariableW(L"GARDENDLESS_SERVER", server, 60)) { wcsncat(server, wcsrchr(url, L'/'), 500); url = server; }
    if (!WinHttpCrackUrl(url, 0, 0, &u) || (u.nScheme != INTERNET_SCHEME_HTTPS && !testing())) return 0;
    if (!(l->session = WinHttpOpen(L"Gardendless-Launcher/" LAUNCHER_VERSION, WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, NULL, NULL, 0))) return 0;
    WinHttpSetTimeouts(l->session, 15000, 15000, 15000, 20000);
    if (!(l->connection = WinHttpConnect(l->session, host, u.nPort, 0)) ||
        !(l->request = WinHttpOpenRequest(l->connection, L"GET", path, NULL, NULL, NULL, u.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0))) return 0;
    swprintf(range, 64, L"Range: bytes=%lld-", from);
    if (!WinHttpSendRequest(l->request, from ? range : WINHTTP_NO_ADDITIONAL_HEADERS, from ? (DWORD)-1 : 0, NULL, 0, 0, 0) || !WinHttpReceiveResponse(l->request, NULL) ||
        !WinHttpQueryHeaders(l->request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, NULL, &status, &size, NULL)) return 0;
    return status;
}

bool download_text(const wchar_t *url, text_buffer *text)
{
    line l;
    char part[8192];
    DWORD n = 0;
    DWORD status = call(&l, url, 0);
    bool ok = status == 200;
    while (ok && (ok = WinHttpReadData(l.request, part, sizeof part, &n)) && n) { text_add(text, part, n); if (text->failed || text->length > 4 << 20) ok = false; }
    if (!ok) log_line(L"no answer from %ls, status %lu", url, status);
    hang_up(&l);
    return ok && text->length;
}

/* ------------------------------------------------------------------ the file */

/* Not in the roaming folder: this can be more than a gigabyte. */
static const wchar_t *folder(void)
{
    static wchar_t path[MAX_PATH + 32];
    if (*path) return path;
    PWSTR local = NULL;
    wchar_t mark[MAX_PATH + 32];
    swprintf(mark, MAX_PATH + 32, L"%ls\\..\\portable", settings_folder());
    if (!testing() && GetFileAttributesW(mark) == INVALID_FILE_ATTRIBUTES && SUCCEEDED(SHGetKnownFolderPath(&FOLDERID_LocalAppData, 0, NULL, &local)))
        swprintf(path, MAX_PATH + 32, L"%ls\\Gardendless Launcher", local);
    else wcscpy(path, settings_folder());
    CoTaskMemFree(local);
    CreateDirectoryW(path, NULL);
    wcscat(path, L"\\Downloads");
    CreateDirectoryW(path, NULL);
    return path;
}

void download_path(const download *d, wchar_t path[MAX_PATH + 128])
{
    const wchar_t *name = wcsrchr(d->url, L'/');
    swprintf(path, MAX_PATH + 128, L"%ls\\%ls", folder(), name ? name + 1 : L"Setup.exe");
}
static void part_path(const download *d, wchar_t path[MAX_PATH + 128]) { download_path(d, path); wcscat(path, L".part"); }

static long long size_of(const wchar_t *path)
{
    WIN32_FILE_ATTRIBUTE_DATA a;
    return GetFileAttributesExW(path, GetFileExInfoStandard, &a) ? (long long)a.nFileSizeHigh << 32 | a.nFileSizeLow : -1;
}
bool download_is_here(const download *d) { wchar_t path[MAX_PATH + 128]; download_path(d, path); return d->size > 0 && size_of(path) == d->size; }
void download_delete(const download *d)
{
    wchar_t path[MAX_PATH + 128];
    download_path(d, path);
    DeleteFileW(path);
    part_path(d, path);
    DeleteFileW(path);
}
void download_delete_own(void)
{
    wchar_t path[MAX_PATH + 300];
    WIN32_FIND_DATAW found;
    swprintf(path, MAX_PATH + 300, L"%ls\\Gardendless-Launcher-*-Setup.exe", folder());
    HANDLE list = FindFirstFileW(path, &found);
    if (list == INVALID_HANDLE_VALUE) return;
    do { swprintf(path, MAX_PATH + 300, L"%ls\\%ls", folder(), found.cFileName); DeleteFileW(path); } while (FindNextFileW(list, &found));
    FindClose(list);
}

bool file_checksum(const wchar_t *path, char sha256[65])
{
    BCRYPT_ALG_HANDLE kind = NULL;
    BCRYPT_HASH_HANDLE hash = NULL;
    HANDLE f = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, NULL);
    BYTE *block = malloc(BLOCK), sum[32];
    DWORD n = 0;
    bool ok = f != INVALID_HANDLE_VALUE && block && !BCryptOpenAlgorithmProvider(&kind, BCRYPT_SHA256_ALGORITHM, NULL, 0) && !BCryptCreateHash(kind, &hash, NULL, 0, NULL, 0, 0);
    while (ok && (ok = ReadFile(f, block, BLOCK, &n, NULL)) && n) ok = !BCryptHashData(hash, block, n, 0) && !g_cancel;
    ok = ok && !BCryptFinishHash(hash, sum, 32, 0);
    for (int i = 0; ok && i < 32; i++) sprintf(sha256 + i * 2, "%02x", sum[i]);
    if (hash) BCryptDestroyHash(hash);
    if (kind) BCryptCloseAlgorithmProvider(kind, 0);
    if (f != INVALID_HANDLE_VALUE) CloseHandle(f);
    free(block);
    return ok;
}

/* ---------------------------------------------------------------- downloading */

typedef struct { download d; HWND window; UINT message; } job;

/* Reads on from where the file ends. True when it is complete; otherwise `why`, with NO_CONNECTION when it is worth another try. */
static bool fetch(const job *j, HANDLE f, long long *here, int *why)
{
    line l;
    BYTE *block = malloc(BLOCK);
    DWORD n = 0, done;
    LARGE_INTEGER to;
    ULONGLONG told = 0;
    DWORD status = block ? call(&l, j->d.url, *here) : 0;
    bool ok = status == 206 || status == 200;
    if (!ok) log_line(L"the download from byte %lld: status %lu", *here, status);
    if (status == 200) *here = 0;   /* the server cannot go on in the middle: from the start */
    to.QuadPart = *here;
    *why = STOPPED_NO_CONNECTION;
    if (ok && (!SetFilePointerEx(f, to, NULL, FILE_BEGIN) || !SetEndOfFile(f))) { ok = false; *why = STOPPED_NOT_WRITTEN; }
    while (ok && *here < j->d.size) {
        if (g_cancel) { *why = STOPPED_BY_PLAYER; ok = false; break; }
        if (!WinHttpReadData(l.request, block, BLOCK, &n) || !n) { ok = false; break; }
        if (*here + n > j->d.size) { *why = STOPPED_DAMAGED; ok = false; break; }
        if (!WriteFile(f, block, n, &done, NULL) || done != n) { *why = GetLastError() == ERROR_DISK_FULL ? STOPPED_NO_ROOM : STOPPED_NOT_WRITTEN; ok = false; break; }
        *here += n;
        if (GetTickCount64() - told > 200) { told = GetTickCount64(); PostMessageW(j->window, j->message, DOWNLOAD_RUNS, (LPARAM)(*here / 1024)); }
    }
    if (block) hang_up(&l);
    free(block);
    return ok;
}

static DWORD WINAPI run(void *p)
{
    job *j = p;
    wchar_t part[MAX_PATH + 128], whole[MAX_PATH + 128];
    char sum[65];
    int why = STOPPED_NOT_WRITTEN;
    ULARGE_INTEGER room;
    part_path(&j->d, part);
    download_path(&j->d, whole);
    HANDLE f = CreateFileW(part, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ, NULL, OPEN_ALWAYS, 0, NULL);
    long long here = max(0, size_of(part));
    if (here > j->d.size) here = 0;
    bool ok = f != INVALID_HANDLE_VALUE;
    ok = ok && GetDiskFreeSpaceExW(folder(), &room, NULL, NULL);
    if (testing() && GetEnvironmentVariableW(L"GARDENDLESS_ROOM", NULL, 0)) room.QuadPart = 300 << 20;   /* a disk that is nearly full */
    if (ok && (long long)room.QuadPart < j->d.size - here + (200 << 20)) { ok = false; why = STOPPED_NO_ROOM; }
    log_line(L"download %ls: %lld of %lld bytes are here", j->d.url, here, j->d.size);
    long long before = here;
    for (int try = 1; ok && !(ok = fetch(j, f, &here, &why)) && why == STOPPED_NO_CONNECTION && try < TRIES; try++) {
        /* A short gap in the connection mends itself. What came before does not count as a failed try. */
        if (here > before) try = 1;
        before = here;
        for (int i = 0; i < 20 * try && !g_cancel; i++) Sleep(100);
        ok = !g_cancel;
        if (g_cancel) why = STOPPED_BY_PLAYER;
    }
    if (f != INVALID_HANDLE_VALUE) CloseHandle(f);
    if (ok) {
        PostMessageW(j->window, j->message, DOWNLOAD_CHECKS, 0);
        if (!file_checksum(part, sum)) { ok = false; why = g_cancel ? STOPPED_BY_PLAYER : STOPPED_NOT_WRITTEN; }
        else if (strcmp(sum, j->d.sha256)) { ok = false; why = STOPPED_DAMAGED; }
        else if (!MoveFileExW(part, whole, MOVEFILE_REPLACE_EXISTING)) ok = false;
    }
    if (why == STOPPED_DAMAGED && !ok) DeleteFileW(part);
    log_line(ok ? L"the download is complete and right" : L"the download stopped at %lld bytes, reason %d", here, why);
    PostMessageW(j->window, j->message, ok ? DOWNLOAD_READY : DOWNLOAD_STOPPED, why);
    free(j);
    return 0;
}

bool download_begin(const download *d, HWND window, UINT message)
{
    job *j = malloc(sizeof *j);
    if (!j) return false;
    *j = (job){ *d, window, message };
    g_cancel = 0;
    HANDLE thread = CreateThread(NULL, 0, run, j, 0, NULL);
    if (!thread) { free(j); return false; }
    CloseHandle(thread);
    return true;
}

void download_cancel(void) { InterlockedExchange(&g_cancel, 1); }

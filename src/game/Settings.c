/* SPDX-License-Identifier: Apache-2.0 */
#include "Settings.h"
#include <shlobj.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

const wchar_t *settings_folder(void)
{
    static wchar_t folder[MAX_PATH];
    if (*folder) return folder;
    wchar_t own[MAX_PATH], mark[MAX_PATH + 16];
    /* The tests use folders of their own. */
    if (!GetEnvironmentVariableW(L"GARDENDLESS_LAUNCHER_DATA", folder, MAX_PATH)) {
        GetModuleFileNameW(NULL, own, MAX_PATH);
        *wcsrchr(own, L'\\') = 0;
        swprintf(mark, MAX_PATH + 16, L"%ls\\portable", own);
        PWSTR roaming = NULL;
        if (GetFileAttributesW(mark) != INVALID_FILE_ATTRIBUTES) swprintf(folder, MAX_PATH, L"%ls\\Data", own);
        else if (SUCCEEDED(SHGetKnownFolderPath(&FOLDERID_RoamingAppData, 0, NULL, &roaming))) swprintf(folder, MAX_PATH, L"%ls\\Gardendless Launcher", roaming);
        CoTaskMemFree(roaming);
    }
    CreateDirectoryW(folder, NULL);
    return folder;
}

const wchar_t *cache_folder(void)
{
    static wchar_t folder[MAX_PATH];
    if (*folder) return folder;
    PWSTR local = NULL;
    wchar_t mark[MAX_PATH + 32];
    swprintf(mark, MAX_PATH + 32, L"%ls\\..\\portable", settings_folder());
    bool ours = GetEnvironmentVariableW(L"GARDENDLESS_LAUNCHER_DATA", NULL, 0) || GetFileAttributesW(mark) != INVALID_FILE_ATTRIBUTES;
    if (!ours && SUCCEEDED(SHGetKnownFolderPath(&FOLDERID_LocalAppData, 0, NULL, &local))) swprintf(folder, MAX_PATH, L"%ls\\Gardendless Launcher", local);
    else wcscpy(folder, settings_folder());
    CoTaskMemFree(local);
    CreateDirectoryW(folder, NULL);
    return folder;
}

static const wchar_t *settings_file(void)
{
    static wchar_t file[MAX_PATH + 16];
    if (!*file) {
        swprintf(file, MAX_PATH + 16, L"%ls\\settings.ini", settings_folder());
        /* Windows writes an .ini as Unicode only when it already is one: a folder's name can have any letter. */
        HANDLE h = CreateFileW(file, GENERIC_WRITE, 0, NULL, CREATE_NEW, 0, NULL);
        if (h != INVALID_HANDLE_VALUE) { DWORD n; WriteFile(h, L"\xfeff", 2, &n, NULL); CloseHandle(h); }
    }
    return file;
}

void settings_load(settings *s)
{
    const wchar_t *file = settings_file();
    GetPrivateProfileStringW(L"game", L"program", L"", s->game, MAX_PATH, file);
    s->show_launcher = GetPrivateProfileIntW(L"launcher", L"show", 1, file) != 0;
    s->look = GetPrivateProfileIntW(L"mods", L"look", 1, file) != 0;
    s->full_screen = GetPrivateProfileIntW(L"game", L"fullScreen", 0, file) != 0;
    s->betas = GetPrivateProfileIntW(L"game", L"betas", 0, file) != 0;
}

bool settings_save(const settings *s)
{
    const wchar_t *file = settings_file();
    return WritePrivateProfileStringW(L"game", L"program", s->game, file) &&
           WritePrivateProfileStringW(L"game", L"fullScreen", s->full_screen ? L"1" : L"0", file) &&
           WritePrivateProfileStringW(L"game", L"betas", s->betas ? L"1" : L"0", file) &&
           WritePrivateProfileStringW(L"launcher", L"show", s->show_launcher ? L"1" : L"0", file) &&
           WritePrivateProfileStringW(L"mods", L"look", s->look ? L"1" : L"0", file);
}

char *read_file(const wchar_t *path, size_t *length)
{
    HANDLE h = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    LARGE_INTEGER size;
    char *text = NULL;
    DWORD n = 0;
    if (h == INVALID_HANDLE_VALUE) return NULL;
    if (GetFileSizeEx(h, &size) && size.QuadPart < 64 << 20 && (text = malloc((size_t)size.QuadPart + 1))) {
        if (ReadFile(h, text, (DWORD)size.QuadPart, &n, NULL) && n == size.QuadPart) { text[n] = 0; *length = n; }
        else { free(text); text = NULL; }
    }
    CloseHandle(h);
    return text;
}

/* A full disk or a power cut must not leave half a file in the place of a good one. */
bool write_file(const wchar_t *path, const char *text, size_t length)
{
    wchar_t fresh[MAX_PATH + 80];
    swprintf(fresh, MAX_PATH + 80, L"%ls.new", path);
    HANDLE h = CreateFileW(fresh, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    DWORD n = 0;
    bool ok = h != INVALID_HANDLE_VALUE && WriteFile(h, text, (DWORD)length, &n, NULL) && n == length && FlushFileBuffers(h);
    if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
    ok = ok && MoveFileExW(fresh, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
    if (!ok) { log_line(L"could not write %ls, error %lu", path, GetLastError()); DeleteFileW(fresh); }
    return ok;
}

static const wchar_t *g_log = L"launcher.log";
void log_to(const wchar_t *name) { g_log = name; }

void log_line(const wchar_t *format, ...)
{
    static SRWLOCK lock = SRWLOCK_INIT;
    static bool started;
    wchar_t file[MAX_PATH + 16], text[1200];
    char out[3700];
    SYSTEMTIME t;
    GetLocalTime(&t);
    int n = swprintf(text, 32, L"%02d:%02d:%02d.%03d  ", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
    va_list values;
    va_start(values, format);
    int m = vswprintf(text + n, 1100, format, values);
    va_end(values);
    if (m < 0) return;
    int bytes = WideCharToMultiByte(CP_UTF8, 0, text, n + m, out, sizeof out - 2, NULL, NULL);
    out[bytes++] = '\r';
    out[bytes++] = '\n';
    swprintf(file, MAX_PATH + 16, L"%ls\\%ls", settings_folder(), g_log);
    AcquireSRWLockExclusive(&lock);
    HANDLE h = CreateFileW(file, started ? FILE_APPEND_DATA : GENERIC_WRITE, FILE_SHARE_READ, NULL, started ? OPEN_ALWAYS : CREATE_ALWAYS, 0, NULL);
    if (h != INVALID_HANDLE_VALUE) { DWORD done; WriteFile(h, out, (DWORD)bytes, &done, NULL); CloseHandle(h); started = true; }
    ReleaseSRWLockExclusive(&lock);
}

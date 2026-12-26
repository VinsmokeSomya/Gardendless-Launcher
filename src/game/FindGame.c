/* SPDX-License-Identifier: Apache-2.0 */
#include "FindGame.h"
#include <shlobj.h>
#include <stdio.h>
#include <tlhelp32.h>

bool is_game(const wchar_t *program)
{
    wchar_t data[MAX_PATH + 32];
    const wchar_t *name = wcsrchr(program, L'\\');
    if (!name || _wcsicmp(name + 1, GAME_PROGRAM) || GetFileAttributesW(program) == INVALID_FILE_ATTRIBUTES) return false;
    swprintf(data, MAX_PATH + 32, L"%.*ls\\resources\\app.asar", (int)(name - program), program);
    return GetFileAttributesW(data) != INVALID_FILE_ATTRIBUTES;
}

static bool in_folder(const wchar_t *folder, wchar_t program[MAX_PATH])
{
    size_t n = wcslen(folder);
    while (n && (folder[n - 1] == L'\\' || folder[n - 1] == L' ')) n--;
    wchar_t path[MAX_PATH];
    if (!n || swprintf(path, MAX_PATH, L"%.*ls\\" GAME_PROGRAM, (int)n, folder) < 0 || !is_game(path)) return false;
    wcscpy(program, path);
    return true;
}

/* The game's Setup tells Windows where its uninstaller is, and that lies beside the game. */
static bool in_uninstall_list(HKEY root, REGSAM view, wchar_t program[MAX_PATH])
{
    HKEY list;
    bool found = false;
    if (RegOpenKeyExW(root, L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall", 0, KEY_READ | view, &list)) return false;
    for (DWORD i = 0; !found; i++) {
        wchar_t key[256], name[128] = L"", text[MAX_PATH + 64] = L"";
        DWORD n = 256, size = sizeof name;
        if (RegEnumKeyExW(list, i, key, &n, NULL, NULL, NULL, NULL)) break;
        if (RegGetValueW(list, key, L"DisplayName", RRF_RT_REG_SZ, NULL, name, &size) || _wcsnicmp(name, L"PvZ2_GE", 7)) continue;
        size = sizeof text;
        if (!RegGetValueW(list, key, L"InstallLocation", RRF_RT_REG_SZ, NULL, text, &size) && in_folder(text, program)) { found = true; break; }
        size = sizeof text;
        if (RegGetValueW(list, key, L"UninstallString", RRF_RT_REG_SZ, NULL, text, &size)) continue;
        /* "C:\...\Uninstall PvZ2_GE.exe" /currentuser */
        wchar_t *from = text + (*text == L'"'), *end = wcsstr(from, L".exe");
        if (end) end[4] = 0;
        wchar_t *slash = wcsrchr(from, L'\\');
        if (!slash) continue;
        *slash = 0;
        found = in_folder(from, program);
    }
    RegCloseKey(list);
    return found;
}

bool find_game(const wchar_t *chosen, wchar_t program[MAX_PATH])
{
    if (*chosen && is_game(chosen)) { wcscpy(program, chosen); return true; }
    wchar_t folder[MAX_PATH];
    /* The tests must not find the player's own copy, except the one that installs a game. */
    if (GetEnvironmentVariableW(L"GARDENDLESS_LAUNCHER_DATA", NULL, 0) && !GetEnvironmentVariableW(L"GARDENDLESS_SETUP_OPTIONS", NULL, 0)) return false;
    if (in_uninstall_list(HKEY_CURRENT_USER, 0, program) || in_uninstall_list(HKEY_LOCAL_MACHINE, KEY_WOW64_64KEY, program) ||
        in_uninstall_list(HKEY_LOCAL_MACHINE, KEY_WOW64_32KEY, program)) return true;
    PWSTR local = NULL;
    bool found = SUCCEEDED(SHGetKnownFolderPath(&FOLDERID_LocalAppData, 0, NULL, &local)) &&
                 swprintf(folder, MAX_PATH, L"%ls\\Programs\\PvZ2_GE", local) > 0 && in_folder(folder, program);
    CoTaskMemFree(local);
    return found;
}

void game_version(const wchar_t *program, wchar_t version[24])
{
    DWORD size = GetFileVersionInfoSizeW(program, NULL);
    void *data = size ? malloc(size) : NULL;
    VS_FIXEDFILEINFO *info;
    UINT n;
    *version = 0;
    if (data && GetFileVersionInfoW(program, 0, size, data) && VerQueryValueW(data, L"\\", (void **)&info, &n) && n >= sizeof *info)
        swprintf(version, 24, L"%u.%u.%u", HIWORD(info->dwProductVersionMS), LOWORD(info->dwProductVersionMS), HIWORD(info->dwProductVersionLS));
    free(data);
}

bool game_runs(const wchar_t *program)
{
    HANDLE all = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    PROCESSENTRY32W p = { .dwSize = sizeof p };
    bool runs = false;
    if (all == INVALID_HANDLE_VALUE) return false;
    for (BOOL more = Process32FirstW(all, &p); more && !runs; more = Process32NextW(all, &p)) {
        if (_wcsicmp(p.szExeFile, GAME_PROGRAM)) continue;
        HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, p.th32ProcessID);
        wchar_t path[MAX_PATH];
        DWORD n = MAX_PATH;
        if (h && QueryFullProcessImageNameW(h, 0, path, &n)) runs = !_wcsicmp(path, program);
        if (h) CloseHandle(h);
    }
    CloseHandle(all);
    return runs;
}

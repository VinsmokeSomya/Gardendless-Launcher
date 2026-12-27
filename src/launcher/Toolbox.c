/* SPDX-License-Identifier: Apache-2.0 */
/* The window is ours, and the page in it is shown by WebView2, a part of Windows. The page is in our resources; the lists and pictures of the game that it needs are
 * taken from the player's own game once, by a quiet start of it (src/look/Read.js). */
#define COBJMACROS
#include "Toolbox.h"
#include "Launcher.h"
#include "../game/FindGame.h"
#include "../game/Json.h"
#include "../game/SaveFile.h"
#include "../game/StartGame.h"
#include "ToolboxFiles.h"   /* made by CMakeLists.txt: the files of the page */
#include <WebView2.h>
#include <commctrl.h>
#include <commdlg.h>
#include <ctype.h>
#include <dwmapi.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <wincrypt.h>

#define WINDOW L"GardendlessToolbox"
#define PAGE L"https://toolbox.example/"
#define PAGE_HOST L"toolbox.example"
#define GAME_HOST L"game.toolbox.example"
enum { READ_FORMAT = 5 };              /* a new number makes everybody Get Ready again */
enum { WM_GAME = WM_APP + 1, WM_READ };
enum { SILENCE = 60000 };              /* after so many milliseconds without a word from the quiet game, it is given up */

static HWND g_window;
static ICoreWebView2Controller *g_control;
static ICoreWebView2 *g_view;
static wchar_t g_tool[24] = L"level";
static wchar_t g_level[MAX_PATH];      /* the file of the level in the editor, or "" */
static wchar_t g_opened[MAX_PATH];     /* the one that was given to the editor, which may still refuse it */
static wchar_t g_title[MAX_PATH + 80];
static bool g_unsaved;                 /* keys or a save were changed and neither used nor saved; the editor of levels keeps its work by itself */
static enum { FROM_NOWHERE, FROM_GAME, FROM_FILE } g_save_from;   /* the save in the Save Editor */
static FILETIME g_save_time;

static enum { CALM, READING, PLAYING } g_state;
static ULONGLONG g_heard;
static wchar_t g_new[MAX_PATH + 64];   /* where the quiet game's files go until all of them are there */
static bool g_done;
static char g_why[300];

/* ------------------------------------------------------------------ the folders */

static const wchar_t *folder(const wchar_t *name, wchar_t path[MAX_PATH + 64])
{
    swprintf(path, MAX_PATH + 64, L"%ls\\Toolbox", cache_folder());
    CreateDirectoryW(path, NULL);
    if (*name) { wcscat(path, L"\\"); wcscat(path, name); }
    return path;
}
static const wchar_t *game_folder(wchar_t path[MAX_PATH + 64])
{
    wchar_t name[48];
    swprintf(name, 48, L"Game %ls-%d", g_version, READ_FORMAT);
    return folder(name, path);
}
static bool is_ready(void)
{
    wchar_t path[MAX_PATH + 64];
    game_folder(path);
    wcscat(path, L"\\Lists.js");
    return GetFileAttributesW(path) != INVALID_FILE_ATTRIBUTES;
}

static void delete_folder(const wchar_t *path)
{
    wchar_t from[MAX_PATH + 66] = L"";   /* ends with two zeros */
    wcscpy(from, path);
    SHFILEOPSTRUCTW o = { .wFunc = FO_DELETE, .pFrom = from, .fFlags = FOF_NO_UI };
    if (GetFileAttributesW(path) != INVALID_FILE_ATTRIBUTES) SHFileOperationW(&o);
}

/* The levels' own folder, where Open and Save begin. It is with the settings: an update or an empty cache must not take it away. */
static const wchar_t *levels_folder(void)
{
    static wchar_t path[MAX_PATH + 16];
    if (!*path) { swprintf(path, MAX_PATH + 16, L"%ls\\Levels", settings_folder()); CreateDirectoryW(path, NULL); }
    return path;
}

/* Puts the page into a folder, because that is how WebView2 likes it best. Only what is missing or different is written. */
static bool write_page(void)
{
    wchar_t home[MAX_PATH + 64], path[MAX_PATH + 128];
    folder(L"Page", home);
    CreateDirectoryW(home, NULL);
    for (int i = 0; i < TOOLBOX_FILES; i++) {
        HRSRC found = FindResourceW(NULL, MAKEINTRESOURCEW(toolbox_files[i].id), RT_RCDATA);
        if (!found) return false;
        const char *data = LockResource(LoadResource(NULL, found));
        size_t length = SizeofResource(NULL, found), n = 0;
        swprintf(path, ARRAYSIZE(path), L"%ls\\%ls", home, toolbox_files[i].name);
        char *there = read_file(path, &n);
        bool same = there && n == length && !memcmp(there, data, n);
        free(there);
        if (!same && !write_file(path, data, length)) return false;
    }
    return true;
}

/* -------------------------------------------------------------- talking to the page */

static wchar_t *to_wide(const char *text)
{
    int n = MultiByteToWideChar(CP_UTF8, 0, text, -1, NULL, 0);
    wchar_t *wide = n ? malloc((size_t)n * sizeof *wide) : NULL;
    if (wide) MultiByteToWideChar(CP_UTF8, 0, text, -1, wide, n);
    return wide;
}
static char *to_utf8(const wchar_t *text)
{
    int n = WideCharToMultiByte(CP_UTF8, 0, text, -1, NULL, 0, NULL, NULL);
    char *utf8 = n ? malloc((size_t)n) : NULL;
    if (utf8) WideCharToMultiByte(CP_UTF8, 0, text, -1, utf8, n, NULL, NULL);
    return utf8;
}

static void tell_page(text_buffer *t)
{
    text_add(t, "", 1);
    wchar_t *wide = t->failed ? NULL : to_wide(t->data);
    if (wide && g_view) ICoreWebView2_PostWebMessageAsString(g_view, wide);
    free(wide);
    text_free(t);
}
/* {"kind":"...","<name>":"..."} */
static void tell_text(const char *kind, const char *name, const wchar_t *text)
{
    text_buffer t = { 0 };
    char *utf8 = to_utf8(text);
    text_print(&t, "{\"kind\":\"%s\",\"%s\":", kind, name);
    text_quote(&t, utf8 ? utf8 : "");
    text_add(&t, "}", 1);
    free(utf8);
    tell_page(&t);
}
/* A name that is nowhere on the internet stands for a folder here. The folder has to be there already, and it counts for pages that are loaded from now on. */
static void show_folder(const wchar_t *host, const wchar_t *path)
{
    ICoreWebView2_3 *view;
    if (!g_view || FAILED(ICoreWebView2_QueryInterface(g_view, &IID_ICoreWebView2_3, (void **)&view))) return;
    ICoreWebView2_3_SetVirtualHostNameToFolderMapping(view, host, path, COREWEBVIEW2_HOST_RESOURCE_ACCESS_KIND_ALLOW);   /* the Almanac reads its figures as data */
    ICoreWebView2_3_Release(view);
}

static void tell_state(void)
{
    text_buffer t = { 0 };
    text_print(&t, "{\"kind\":\"state\",\"ready\":%s,\"version\":\"%ls\",\"tool\":\"%ls\"}", is_ready() ? "true" : "false", g_version, g_tool);
    tell_page(&t);
}

/* -------------------------------------------------------------- the quiet game */

/* "image/plants/plants_peashooter_c.webp": small and simple names only, so that no message can write anywhere else. */
static bool is_plain_path(const char *path)
{
    if (!*path || strlen(path) > 120 || *path == '/' || strstr(path, "..")) return false;
    for (const char *c = path; *c; c++) if (!isalnum((unsigned char)*c) && !strchr("/._-", *c)) return false;
    return true;
}

/* On the quiet game's thread. */
static void hear_reader(const char *message, size_t length)
{
    json *m = json_read(message, length);
    const char *kind = json_string(m, "kind");
    g_heard = GetTickCount64();
    if (!strcmp(kind, "file") && is_plain_path(json_string(m, "path"))) {
        wchar_t path[MAX_PATH + 200];
        swprintf(path, ARRAYSIZE(path), L"%ls\\%hs", g_new, json_string(m, "path"));
        for (wchar_t *c = path + wcslen(g_new) + 1; *c; c++) if (*c == L'/') { *c = 0; CreateDirectoryW(path, NULL); *c = L'\\'; }
        const char *text = json_string(m, "text"), *base64 = json_string(m, "base64");
        DWORD n = 0;
        BYTE *bytes = NULL;
        if (*base64 && CryptStringToBinaryA(base64, 0, CRYPT_STRING_BASE64, NULL, &n, NULL, NULL) && (bytes = malloc(n))) CryptStringToBinaryA(base64, 0, CRYPT_STRING_BASE64, bytes, &n, NULL, NULL);
        if (!write_file(path, bytes ? (char *)bytes : text, bytes ? n : strlen(text))) snprintf(g_why, sizeof g_why, "The Files Could Not Be Saved. Is the Disk Full?");
        free(bytes);
    } else if (!strcmp(kind, "progress")) PostMessageW(g_window, WM_READ, (WPARAM)json_number(m, "at", 0), (LPARAM)json_number(m, "of", 1));
    else if (!strcmp(kind, "done")) {
        const json *failed = json_get(m, "failed");
        for (const json *f = failed ? failed->first : NULL; f; f = f->next) log_line(L"no picture: %hs", f->text ? f->text : "");
        g_done = true;
    } else if (!strcmp(kind, "failed")) {
        log_line(L"Read.js: %hs", json_string(m, "why"));
        snprintf(g_why, sizeof g_why, "This Version of the Game Could Not Be Read.");
    }
    json_free(m);
    if (g_done || *g_why) stop_quiet_game();
}

static void begin_reading(void)
{
    wchar_t own[MAX_PATH + 64];
    if (g_state != CALM) return;
    folder(L"Game.new", g_new);
    delete_folder(g_new);
    CreateDirectoryW(g_new, NULL);
    delete_folder(folder(L"Reader", own));
    text_buffer script = { 0 };
    launcher_script(&script, IDR_READ);
    g_done = false;
    *g_why = 0;
    g_heard = GetTickCount64();
    LockSetForegroundWindow(LSFW_LOCK);   /* the game would take the keyboard away from whoever is typing */
    if (!script.failed && start_quiet_game(g_game, own, script.data, hear_reader, g_window, WM_GAME)) {
        g_state = READING;
        SetTimer(g_window, 1, 1000, NULL);
    } else tell_text("failed", "why", L"The Game Could Not Be Started.");
    text_free(&script);
}

static void end_reading(bool started)
{
    wchar_t path[MAX_PATH + 64], find[MAX_PATH + 64];
    KillTimer(g_window, 1);
    LockSetForegroundWindow(LSFW_UNLOCK);
    g_state = CALM;
    delete_folder(folder(L"Reader", path));
    if (g_done && !*g_why) {
        /* Those of older versions of the game are of no use any more. */
        WIN32_FIND_DATAW f;
        HANDLE h = FindFirstFileW(folder(L"Game *", find), &f);
        for (BOOL more = h != INVALID_HANDLE_VALUE; more; more = FindNextFileW(h, &f)) delete_folder(folder(f.cFileName, path));
        if (h != INVALID_HANDLE_VALUE) FindClose(h);
        if (MoveFileW(g_new, game_folder(path))) {
            log_line(L"%ls is read", g_version);
            show_folder(GAME_HOST, path);
            if (g_view) ICoreWebView2_Reload(g_view);
            return;
        }
        log_line(L"could not rename %ls, error %lu", g_new, GetLastError());
        snprintf(g_why, sizeof g_why, "The Files Could Not Be Saved.");
    }
    delete_folder(g_new);
    if (!*g_why && !started) snprintf(g_why, sizeof g_why, "The Game Could Not Be Started.");
    wchar_t *why = to_wide(g_why);
    tell_text("failed", "why", why ? why : L"");
    free(why);
}

/* ----------------------------------------------------- levels, keys and saves */

static void show_title(void)
{
    wchar_t name[MAX_PATH] = L"";
    if (*g_level && !wcscmp(g_tool, L"level")) { wcscpy(name, PathFindFileNameW(g_level)); PathRemoveExtensionW(name); wcscat(name, L" \u00b7 "); }
    swprintf(g_title, ARRAYSIZE(g_title), L"%lsPvZ2 Gardendless \u00b7 Tools for v%ls", name, g_version);
    SetWindowTextW(g_window, g_title);
}

/* The names are those of Shell.vue. */
static bool shows(const char *tool) { wchar_t name[24]; swprintf(name, 24, L"%hs", tool); return !wcscmp(g_tool, name); }

static bool ask_file(bool save, wchar_t file[MAX_PATH])
{
    wchar_t documents[MAX_PATH] = L"";
    SHGetFolderPathW(NULL, CSIDL_PERSONAL, NULL, SHGFP_TYPE_CURRENT, documents);
    OPENFILENAMEW o = { .lStructSize = sizeof o, .hwndOwner = g_window, .lpstrFile = file, .nMaxFile = MAX_PATH, .lpstrDefExt = L"json",
        .lpstrFilter = shows("level") ? L"Gardendless Level (*.json)\0*.json;*.json5\0" : shows("keys") ? L"Gardendless Keys (*.json)\0*.json\0" : L"Gardendless Save (*.json)\0*.json\0",
        .lpstrInitialDir = shows("level") ? levels_folder() : shows("save") && !save ? old_saves_folder() : documents,
        .Flags = OFN_HIDEREADONLY | OFN_NOCHANGEDIR | (save ? OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST : OFN_FILEMUSTEXIST) };
    return save ? GetSaveFileNameW(&o) : GetOpenFileNameW(&o);
}

/* {"kind":"opened","tool":"level","name":"My Level.json","text":"..."} */
static void give_document(const wchar_t *tool, const char *name, const char *text)
{
    text_buffer t = { 0 };
    text_print(&t, "{\"kind\":\"opened\",\"tool\":\"%ls\",\"name\":", tool);
    text_quote(&t, name);
    text_print(&t, ",\"text\":");
    text_quote(&t, text);
    text_add(&t, "}", 1);
    tell_page(&t);
}

static void open_file(void)
{
    wchar_t file[MAX_PATH] = L"";
    size_t length = 0;
    if (!ask_file(false, file)) return;
    char *text = read_file(file, &length), *name = to_utf8(PathFindFileNameW(file));
    if (!text || length > 16 << 20) launcher_tell(g_window, L"This File Could Not Be Read", file);
    else {
        give_document(g_tool, name ? name : "", text);
        if (shows("level")) wcscpy(g_opened, file);
        if (shows("save")) g_save_from = FROM_FILE;
    }
    free(text);
    free(name);
}

/* What a level or a player is called, as the name of a file. */
static void file_name(const char *name, wchar_t file[MAX_PATH])
{
    wchar_t *text = to_wide(name);
    size_t n = 0;
    for (const wchar_t *c = text; c && *c && n < 80; c++) if (*c >= L' ' && !wcschr(L"\\/:*?\"<>|", *c)) file[n++] = *c;
    while (n && (file[n - 1] == L'.' || file[n - 1] == L' ')) n--;
    file[n] = 0;
    free(text);
}

/* The first time, or for Save As, it asks for the file. */
static bool save_level(const json *m, bool as)
{
    const char *text = json_string(m, "text");
    if (as || !*g_level) {
        wchar_t file[MAX_PATH] = L"";
        if (*g_level) wcscpy(file, g_level);
        else file_name(json_string(m, "name"), file);
        if (!ask_file(true, file)) return false;
        wcscpy(g_level, file);
    }
    if (!write_file(g_level, text, strlen(text))) { launcher_tell(g_window, L"The Level Could Not Be Saved", g_level); return false; }
    show_title();
    tell_text("saved", "name", PathFindFileNameW(g_level));
    return true;
}

/* Keys and saves are given to the game. A file of them is a copy, so it always asks where. */
static void save_copy(const json *m)
{
    wchar_t file[MAX_PATH] = L"";
    const char *text = json_string(m, "text");
    file_name(json_string(m, "name"), file);
    if (!ask_file(true, file)) return;
    if (write_file(file, text, strlen(text))) tell_text("saved", "name", PathFindFileNameW(file));
    else launcher_tell(g_window, L"The File Could Not Be Saved", file);
}

static void give_my_save(void)
{
    char *text = save_text();
    if (text) {
        g_save_from = FROM_GAME;
        g_save_time = save_time();
        give_document(L"save", "", text);
    } else tell_text("told", "text", L"Your Save Is Not Known Yet. Press Play in the Launcher Once.");
    free(text);
}

static void give_my_keys(void)
{
    char *keys = keys_text();
    text_buffer t = { 0 };
    text_print(&t, "{\"kind\":\"keys\",\"keys\":");
    text_add(&t, keys ? keys : "{}", keys ? strlen(keys) : 2);
    text_add(&t, "}", 1);
    free(keys);
    tell_page(&t);
}

/* The save in the editor may be an old one. The game keeps a copy of the player's, but nobody should lose something without knowing it. */
static bool may_replace(void)
{
    FILETIME now = save_time();
    const wchar_t *kept = L"The Launcher Keeps a Copy of Your Save. You Find It in Options, under Saves.";
    if (g_save_from == FROM_FILE && !launcher_ask(g_window, L"Replace Your Save with This One?", kept, L"&Replace")) return false;
    if (g_save_from == FROM_GAME && CompareFileTime(&now, &g_save_time) && !launcher_ask(g_window, L"You Have Played Since You Opened This Save. Replace the Newer One?", kept, L"&Replace")) return false;
    return !wish_waits() || launcher_ask(g_window, L"Drop the Changes That Wait for the Next Play?", L"They Are from the Cheat Window or the Saves Page. This Save Takes Their Place.", L"&Drop Them");
}

static void hear_game(const char *message, size_t length) { save_hear(message, length, g_version); }

/* Play from here: a level, the keys, or a save. */
static void play(const json *m)
{
    if (g_state != CALM) return;
    if (game_runs(g_game)) { launcher_tell(g_window, L"The Game Is Already Open", L"Close It First. Then Try Again."); return; }
    const char *text = json_string(m, "text");
    json *level = NULL;
    if (shows("level")) {
        if (!save_level(m, false)) return;
        if (!(level = json_read(text, strlen(text)))) return;   /* it goes into a script, so it has to be what it says */
    } else if (shows("keys") ? !keys_use(text) : !may_replace() || !save_replace(text)) return;
    text_buffer script = { 0 };
    settings_load(&g_settings);   /* the Options may have changed since this window was opened */
    save_script_head(&script, g_version, g_settings.full_screen);
    launcher_script(&script, IDR_SAVE);
    if (g_settings.look) launcher_script(&script, IDR_LOOK);
    if (level) {
        text_print(&script, "const LEVEL = ");
        text_add(&script, level->raw, level->raw_length);
        text_print(&script, ";\n");
        launcher_script(&script, IDR_LEVEL);
    }
    json_free(level);
    if (!script.failed && start_game(g_game, script.data, hear_game, g_window, WM_GAME)) {
        g_state = PLAYING;
        tell_text("used", "tool", g_tool);
    }
    text_free(&script);
}

/* ---------------------------------------------------------------------- the page */

static void on_page(const char *text)
{
    json *m = json_read(text, strlen(text));
    const char *kind = json_string(m, "kind");
    if (!strcmp(kind, "hello")) tell_state();
    else if (!strcmp(kind, "prepare")) begin_reading();
    else if (!strcmp(kind, "stop")) { if (g_state == READING) stop_quiet_game(); }
    else if (!strcmp(kind, "tool")) { swprintf(g_tool, ARRAYSIZE(g_tool), L"%.20hs", json_string(m, "tool")); show_title(); }
    else if (!strcmp(kind, "unsaved")) g_unsaved = json_true(m, "is");
    else if (!strcmp(kind, "my-save")) give_my_save();
    else if (!strcmp(kind, "my-keys")) give_my_keys();
    else if (!strcmp(kind, "open")) open_file();
    else if (!strcmp(kind, "opened")) { wcscpy(g_level, g_opened); show_title(); }
    else if (!strcmp(kind, "new")) { *g_level = 0; show_title(); }
    else if (!strcmp(kind, "save")) save_level(m, false);
    else if (!strcmp(kind, "save-as")) { if (shows("level")) save_level(m, true); else save_copy(m); }
    else if (!strcmp(kind, "play")) play(m);
    json_free(m);
}

/* WebView2 calls us through small objects. They are all the same, live as long as the program, and differ only in what they do. */
typedef struct { void *table; } listener;
static HRESULT STDMETHODCALLTYPE ask_kind(void *me, REFIID id, void **out) { (void)id; *out = me; return S_OK; }
static ULONG STDMETHODCALLTYPE count(void *me) { (void)me; return 1; }
#define LISTENER(name, first, second) static HRESULT STDMETHODCALLTYPE name##_heard(void *me, first, second); \
    static void *name##_table[] = { ask_kind, count, count, name##_heard }; static listener name = { name##_table }; \
    static HRESULT STDMETHODCALLTYPE name##_heard(void *me, first, second)

LISTENER(on_message, ICoreWebView2 *view, ICoreWebView2WebMessageReceivedEventArgs *e)
{
    (void)me; (void)view;
    LPWSTR text = NULL;
    if (SUCCEEDED(ICoreWebView2WebMessageReceivedEventArgs_TryGetWebMessageAsString(e, &text)) && text) {
        char *utf8 = to_utf8(text);
        if (utf8) on_page(utf8);
        free(utf8);
    }
    CoTaskMemFree(text);
    return S_OK;
}
/* It shows our page and nothing else. */
LISTENER(on_navigation, ICoreWebView2 *view, ICoreWebView2NavigationStartingEventArgs *e)
{
    (void)me; (void)view;
    LPWSTR to = NULL;
    if (SUCCEEDED(ICoreWebView2NavigationStartingEventArgs_get_Uri(e, &to)) && to && wcsncmp(to, PAGE, wcslen(PAGE))) ICoreWebView2NavigationStartingEventArgs_put_Cancel(e, TRUE);
    CoTaskMemFree(to);
    return S_OK;
}
LISTENER(on_new_window, ICoreWebView2 *view, ICoreWebView2NewWindowRequestedEventArgs *e) { (void)me; (void)view; return ICoreWebView2NewWindowRequestedEventArgs_put_Handled(e, TRUE); }
LISTENER(on_loaded, ICoreWebView2 *view, ICoreWebView2NavigationCompletedEventArgs *e)
{
    (void)me; (void)view;
    BOOL ok = FALSE;
    ICoreWebView2NavigationCompletedEventArgs_get_IsSuccess(e, &ok);
    log_line(ok ? L"the page is there" : L"the page could not be shown");
    ICoreWebView2Controller_MoveFocus(g_control, COREWEBVIEW2_MOVE_FOCUS_REASON_PROGRAMMATIC);
    return S_OK;
}
LISTENER(on_asleep, HRESULT error, BOOL ok) { (void)me; (void)error; (void)ok; return S_OK; }

static void fit(void)
{
    RECT r;
    GetClientRect(g_window, &r);
    if (g_control) ICoreWebView2Controller_put_Bounds(g_control, r);
}

/* Nobody sees it: then it costs next to nothing. */
static void sleep_or_wake(bool visible)
{
    ICoreWebView2_3 *view;
    if (!g_view || FAILED(ICoreWebView2_QueryInterface(g_view, &IID_ICoreWebView2_3, (void **)&view))) return;
    if (visible) ICoreWebView2_3_Resume(view);
    ICoreWebView2Controller_put_IsVisible(g_control, visible);
    if (!visible && g_state != READING) ICoreWebView2_3_TrySuspend(view, (void *)&on_asleep);
    ICoreWebView2_3_Release(view);
}

static void no_webview(HRESULT error)
{
    log_line(L"WebView2: error %#lx", error);
    if (launcher_ask(g_window, L"One Part of Windows Is Missing", L"The Tools Are Shown by Microsoft Edge WebView2. It Belongs to Windows 11, and Most PCs with Windows 10 Have It. You Can Get It from "
                     L"Microsoft; Choose the Evergreen Bootstrapper.", L"&Open Microsoft's Page"))
        ShellExecuteW(NULL, NULL, L"https://developer.microsoft.com/microsoft-edge/webview2/", NULL, NULL, SW_SHOWNORMAL);
    DestroyWindow(g_window);
}

LISTENER(on_control, HRESULT error, ICoreWebView2Controller *control)
{
    (void)me;
    if (FAILED(error)) { no_webview(error); return S_OK; }
    g_control = control;
    ICoreWebView2Controller_AddRef(control);
    ICoreWebView2Controller_get_CoreWebView2(control, &g_view);
    ICoreWebView2Controller2 *more;
    if (SUCCEEDED(ICoreWebView2Controller_QueryInterface(control, &IID_ICoreWebView2Controller2, (void **)&more))) {
        ICoreWebView2Controller2_put_DefaultBackgroundColor(more, ((COREWEBVIEW2_COLOR){ 255, 27, 26, 22 }));   /* not white for a moment */
        ICoreWebView2Controller2_Release(more);
    }
    ICoreWebView2Settings *s;
    ICoreWebView2Settings3 *s3;
    ICoreWebView2_get_Settings(g_view, &s);
    ICoreWebView2Settings_put_IsStatusBarEnabled(s, FALSE);
    ICoreWebView2Settings_put_AreDefaultContextMenusEnabled(s, FALSE);
    ICoreWebView2Settings_put_AreDevToolsEnabled(s, FALSE);
    if (SUCCEEDED(ICoreWebView2Settings_QueryInterface(s, &IID_ICoreWebView2Settings3, (void **)&s3))) {
        ICoreWebView2Settings3_put_AreBrowserAcceleratorKeysEnabled(s3, FALSE);   /* F5 would throw the page away */
        ICoreWebView2Settings3_Release(s3);
    }
    ICoreWebView2Settings8 *s8;
    if (SUCCEEDED(ICoreWebView2Settings_QueryInterface(s, &IID_ICoreWebView2Settings8, (void **)&s8))) {
        ICoreWebView2Settings8_put_IsReputationCheckingRequired(s8, FALSE);   /* it would ask Microsoft about our two addresses, which are only here */
        ICoreWebView2Settings8_Release(s8);
    }
    ICoreWebView2Settings_Release(s);
    EventRegistrationToken t;
    ICoreWebView2_add_WebMessageReceived(g_view, (void *)&on_message, &t);
    ICoreWebView2_add_NavigationStarting(g_view, (void *)&on_navigation, &t);
    ICoreWebView2_add_NavigationCompleted(g_view, (void *)&on_loaded, &t);
    ICoreWebView2_add_NewWindowRequested(g_view, (void *)&on_new_window, &t);

    wchar_t path[MAX_PATH + 64];
    show_folder(PAGE_HOST, folder(L"Page", path));
    if (is_ready()) show_folder(GAME_HOST, game_folder(path));
    fit();
    ICoreWebView2_Navigate(g_view, PAGE L"index.html");
    return S_OK;
}
LISTENER(on_environment, HRESULT error, ICoreWebView2Environment *environment)
{
    (void)me;
    if (FAILED(error)) { no_webview(error); return S_OK; }
    ICoreWebView2Environment_CreateCoreWebView2Controller(environment, g_window, (void *)&on_control);
    return S_OK;
}

static void show_page(void)
{
    wchar_t path[MAX_PATH + 96], browser[MAX_PATH + 64];
    if (!write_page()) { launcher_tell(g_window, L"The Tools Could Not Be Opened", L"Their Files Could Not Be Saved. Is the Disk Full?"); DestroyWindow(g_window); return; }
    swprintf(path, ARRAYSIZE(path), L"%ls\\WebView2Loader.dll", folder(L"Page", browser));
    /* Unfinished levels are kept in the browser's folder, so it is with the settings. */
    swprintf(browser, ARRAYSIZE(browser), L"%ls\\Toolbox", settings_folder());
    typedef HRESULT (STDAPICALLTYPE *create)(PCWSTR, PCWSTR, ICoreWebView2EnvironmentOptions *, ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler *);
    HMODULE loader = LoadLibraryExW(path, NULL, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32);
    create begin = loader ? (create)(void *)GetProcAddress(loader, "CreateCoreWebView2EnvironmentWithOptions") : NULL;
    HRESULT error = begin ? begin(NULL, browser, NULL, (void *)&on_environment) : HRESULT_FROM_WIN32(GetLastError());
    if (FAILED(error)) no_webview(error);
}

/* -------------------------------------------------------------------- the window */

static void on_game(int what)
{
    if (g_state == READING) { end_reading(what == GAME_ENDED); return; }
    if (what == GAME_SHOWN) { ShowWindow(g_window, SW_HIDE); return; }
    g_state = CALM;
    ShowWindow(g_window, SW_SHOW);
    SetForegroundWindow(g_window);
    if (what == GAME_ENDED) tell_text("played", "tool", g_tool);
    else launcher_tell(g_window, L"The Game Could Not Be Started", L"It Ended by Itself, Twice. What You Made Is Saved and Counts at the Next Play.");
}

static LRESULT CALLBACK window_proc(HWND h, UINT message, WPARAM wp, LPARAM lp)
{
    switch (message) {
    case WM_GAME: on_game((int)wp); return 0;
    case WM_COPYDATA: {   /* another tool was opened from Options */
        const COPYDATASTRUCT *c = (const COPYDATASTRUCT *)lp;
        wchar_t tool[ARRAYSIZE(g_tool)] = L"";
        if (g_state != CALM || !c->lpData || c->cbData >= sizeof tool) return FALSE;
        memcpy(tool, c->lpData, c->cbData);
        tell_text("tool", "tool", tool);
        return TRUE;
    }
    case WM_READ: {
        text_buffer t = { 0 };
        text_print(&t, "{\"kind\":\"progress\",\"at\":%d,\"of\":%d}", (int)wp, (int)lp);
        tell_page(&t);
        return 0;
    }
    case WM_TIMER:
        if (g_state == READING && GetTickCount64() - g_heard > SILENCE && !*g_why) { snprintf(g_why, sizeof g_why, "The Game Did Not Answer. Please Try Again."); stop_quiet_game(); }
        return 0;
    case WM_SIZE:
        if (wp != SIZE_MINIMIZED) fit();
        sleep_or_wake(wp != SIZE_MINIMIZED);
        return 0;
    case WM_SHOWWINDOW: sleep_or_wake(wp); return 0;
    case WM_MOVE: if (g_control) ICoreWebView2Controller_NotifyParentWindowPositionChanged(g_control); return 0;
    case WM_SETFOCUS: if (g_control) ICoreWebView2Controller_MoveFocus(g_control, COREWEBVIEW2_MOVE_FOCUS_REASON_PROGRAMMATIC); return 0;
    case WM_GETMINMAXINFO: ((MINMAXINFO *)lp)->ptMinTrackSize = (POINT){ launcher_scale(h, 820), launcher_scale(h, 520) }; return 0;
    case WM_DPICHANGED: {
        const RECT *r = (const RECT *)lp;
        SetWindowPos(h, NULL, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE);
        return 0;
    }
    case WM_CLOSE:
        if (g_state == PLAYING) return 0;   /* the game would end with us */
        if (g_unsaved && !launcher_ask(h, L"Close without Using Your Changes?", L"They Are in the Keybind Editor or the Save Editor.", L"&Close")) return 0;
        DestroyWindow(h);
        return 0;
    case WM_DESTROY:
        if (g_state == READING) stop_quiet_game();
        if (g_control) ICoreWebView2Controller_Close(g_control);
        PostQuitMessage(0);
        return 0;
    default: return DefWindowProcW(h, message, wp, lp);
    }
}

int toolbox_run(HINSTANCE self, const wchar_t *line, int show)
{
    const wchar_t *tool = wcsstr(line, L"--toolbox=");
    HWND open = FindWindowW(WINDOW, NULL);
    if (tool) { size_t n = wcscspn(tool += 10, L" \""); if (n && n < ARRAYSIZE(g_tool)) { wmemcpy(g_tool, tool, n); g_tool[n] = 0; } }
    if (open) {
        COPYDATASTRUCT c = { .cbData = (DWORD)(wcslen(g_tool) * sizeof *g_tool), .lpData = g_tool };
        if (tool) SendMessageTimeoutW(open, WM_COPYDATA, 0, (LPARAM)&c, SMTO_ABORTIFHUNG, 2000, NULL);
        if (IsIconic(open)) ShowWindow(open, SW_RESTORE);
        SetForegroundWindow(open);
        return 0;
    }
    log_to(L"toolbox.log");
    settings_load(&g_settings);
    log_line(L"Toolbox " LAUNCHER_VERSION);
    if (find_game(g_settings.game, g_game)) game_version(g_game, g_version);
    WNDCLASSEXW type = { .cbSize = sizeof type, .lpfnWndProc = window_proc, .hInstance = self, .hCursor = LoadCursorW(NULL, IDC_ARROW), .lpszClassName = WINDOW,
        .hIcon = LoadIconW(self, MAKEINTRESOURCEW(IDI_LAUNCHER)), .hbrBackground = CreateSolidBrush(RGB(27, 26, 22)) };
    RegisterClassExW(&type);
    if (!*g_version) {
        launcher_tell(NULL, L"The Game Is Not on This PC Yet", L"The Tools Take the Plants and Zombies from Your Game. Open the Launcher and Get the Game First.");
        return 1;
    }
    log_line(L"the game: %ls, version %ls", g_game, g_version);
    POINT mouse;
    GetCursorPos(&mouse);
    MONITORINFO screen = { .cbSize = sizeof screen };
    GetMonitorInfoW(MonitorFromPoint(mouse, MONITOR_DEFAULTTOPRIMARY), &screen);
    const RECT *r = &screen.rcWork;
    g_window = CreateWindowExW(0, WINDOW, L"Tools", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, r->left, r->top, 10, 10, NULL, NULL, self, NULL);
    if (!g_window) return 1;
    int w = min(launcher_scale(g_window, 1240), r->right - r->left - 40), h = min(launcher_scale(g_window, 820), r->bottom - r->top - 40);
    BOOL dark = TRUE;
    DwmSetWindowAttribute(g_window, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark, sizeof dark);
    SetWindowPos(g_window, NULL, (r->left + r->right - w) / 2, (r->top + r->bottom - h) / 2, w, h, SWP_NOZORDER | SWP_NOACTIVATE);
    show_title();
    ShowWindow(g_window, show);
    show_page();
    MSG m;
    while (GetMessageW(&m, NULL, 0, 0) > 0) { TranslateMessage(&m); DispatchMessageW(&m); }
    return 0;
}

/* --------------------------------------------------------------- for the launcher */

bool toolbox_is_open(void) { return FindWindowW(WINDOW, NULL) != NULL; }

void toolbox_open(HWND owner, const wchar_t *tool)
{
    wchar_t program[MAX_PATH], values[64];
    GetModuleFileNameW(NULL, program, MAX_PATH);
    swprintf(values, 64, L"--toolbox=%ls", tool);
    AllowSetForegroundWindow(ASFW_ANY);
    if ((INT_PTR)ShellExecuteW(owner, NULL, program, values, NULL, SW_SHOWNORMAL) <= 32) launcher_tell(owner, L"The Tools Could Not Be Opened", L"");
}

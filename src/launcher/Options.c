/* SPDX-License-Identifier: Apache-2.0 */
/* The Options window. Nothing counts before OK, except what is done with the saves. */
#include "Launcher.h"
#include "Toolbox.h"
#include "Updates.h"
#include "../game/FindGame.h"
#include "../game/SaveFile.h"
#include <commctrl.h>
#include <commdlg.h>
#include <stdio.h>
#include <stdlib.h>

enum { WIDTH = 640, HEIGHT = 363 };
enum { GAME, MODS, TOOLS, SAVES, ABOUT, PAGES };
enum { ID_TABS = 100, ID_FOLDER, ID_BROWSE, ID_VERSION, ID_LOOK, ID_CHEATS, ID_LIST, ID_BACK, ID_EXPORT, ID_IMPORT, ID_SAID, ID_CHECK, ID_NEWEST, ID_BETAS, ID_ORIGINAL, ID_CHEATS_SAID, ID_FULL, ID_WINDOWED, ID_TOOL = 140 };

/* The names are those of src/toolbox/Shell.vue. */
static const struct { const wchar_t *id, *name, *text; } tools[] = {
    { L"level", L"Level Editor", L"Build Your Own Levels: Board, Waves and Plants. Save and Play Starts the Game with Them." },
    { L"keys", L"Keybind Editor", L"Choose Which Key Does What in the Game." },
    { L"decoding", L"Plant Decoding Assistant", L"Suggests the Next Try in the Plant Code Puzzle of the Arcade." },
    { L"save", L"Save Editor", L"Change Your Save or a File: Plants, Upgrades, Garden and More. A Copy Is Kept." },
    { L"almanac", L"Almanac", L"All Plants and Zombies with Their Texts and Values. The Plants Move." },
};

static HWND g_self, g_page[PAGES];
static HFONT g_font, g_bold;
static wchar_t g_chosen[MAX_PATH];   /* the game the player picked here, or the one that was found */
static bool g_picked;

static int S(int v) { return launcher_scale(g_self, v); }

static HWND add(HWND parent, const wchar_t *kind, const wchar_t *text, DWORD style, int x, int y, int w, int h, int id)
{
    HWND c = CreateWindowExW(!wcscmp(kind, L"EDIT") ? WS_EX_CLIENTEDGE : 0, kind, text, WS_CHILD | WS_VISIBLE | style, S(x), S(y), S(w), S(h), parent, (HMENU)(INT_PTR)id,
                             GetModuleHandleW(NULL), NULL);
    SendMessageW(c, WM_SETFONT, (WPARAM)g_font, FALSE);
    return c;
}

static void show_game(void)
{
    wchar_t folder[MAX_PATH], version[24] = L"", text[96];
    wcscpy(folder, g_chosen);
    if (*folder) *wcsrchr(folder, L'\\') = 0;
    if (*g_chosen) game_version(g_chosen, version);
    launcher_game_text(g_chosen, version, text, 96);
    SetDlgItemTextW(g_page[GAME], ID_FOLDER, *folder ? folder : L"Not Found Yet");
    SetDlgItemTextW(g_page[GAME], ID_VERSION, text);
}

/* ------------------------------------------------------------------- the saves */

static void say(const wchar_t *text) { SetDlgItemTextW(g_page[SAVES], ID_SAID, text); }

/* "2026-12-27 19.43.10", a copy's name, as 27 December 2026, 7:43 PM. */
static void copy_date(const wchar_t *name, wchar_t *text, int size)
{
    static const wchar_t *const months[12] = { L"January", L"February", L"March", L"April", L"May", L"June", L"July", L"August", L"September", L"October", L"November", L"December" };
    SYSTEMTIME t = { 0 };
    if (swscanf(name, L"%hu-%hu-%hu %hu.%hu", &t.wYear, &t.wMonth, &t.wDay, &t.wHour, &t.wMinute) == 5 && t.wMonth >= 1 && t.wMonth <= 12)
        swprintf(text, (size_t)size, L"%u %ls %u, %ls", t.wDay, months[t.wMonth - 1], t.wYear, launcher_time(&t, (wchar_t[16]){ 0 }));
    else swprintf(text, (size_t)size, L"%ls", name);
}

/* The newest first. Their names begin with the date, so the names' order is the order in time. */
static void fill_saves(void)
{
    HWND list = GetDlgItem(g_page[SAVES], ID_LIST);
    wchar_t path[MAX_PATH + 128], text[64], date[64];
    WIN32_FIND_DATAW f;
    game_data *data = data_load();
    swprintf(path, ARRAYSIZE(path), L"%ls*.json", old_saves_folder());
    HANDLE h = FindFirstFileW(path, &f);
    for (BOOL more = h != INVALID_HANDLE_VALUE; more; more = FindNextFileW(h, &f)) {
        swprintf(path, ARRAYSIZE(path), L"%ls%ls", old_saves_folder(), f.cFileName);
        if (!save_describe(data, path, text, 64)) continue;
        int at = 0, n = ListView_GetItemCount(list);
        for (wchar_t other[MAX_PATH]; at < n; at++) { ListView_GetItemText(list, at, 2, other, MAX_PATH); if (wcscmp(f.cFileName, other) > 0) break; }
        *wcsrchr(f.cFileName, L'.') = 0;
        copy_date(f.cFileName, date, 64);
        ListView_InsertItem(list, (&(LVITEMW){ .mask = LVIF_TEXT, .iItem = at, .pszText = date }));
        ListView_SetItemText(list, at, 2, f.cFileName);   /* a column without a width: what Bring This One Back needs */
        ListView_SetItemText(list, at, 1, text);
    }
    if (h != INVALID_HANDLE_VALUE) FindClose(h);
    data_free(data);
    EnableWindow(GetDlgItem(g_page[SAVES], ID_BACK), FALSE);
}

static bool ask_file(bool save, wchar_t file[MAX_PATH])
{
    OPENFILENAMEW o = { .lStructSize = sizeof o, .hwndOwner = g_self, .lpstrFilter = L"Gardendless Save (*.json)\0*.json\0", .lpstrFile = file, .nMaxFile = MAX_PATH, .lpstrDefExt = L"json",
        .Flags = OFN_HIDEREADONLY | OFN_NOCHANGEDIR | (save ? OFN_OVERWRITEPROMPT : OFN_FILEMUSTEXIST) };
    return save ? GetSaveFileNameW(&o) : GetOpenFileNameW(&o);
}

static void saves_command(int id)
{
    wchar_t file[MAX_PATH] = L"";
    if (id == ID_BACK) {
        HWND list = GetDlgItem(g_page[SAVES], ID_LIST);
        int i = ListView_GetNextItem(list, -1, LVNI_SELECTED);
        wchar_t name[128];
        if (i < 0) return;
        ListView_GetItemText(list, i, 2, name, 128);
        swprintf(file, MAX_PATH, L"%ls%ls.json", old_saves_folder(), name);
        say(save_bring_back(file) ? L"It Comes Back with the Next Play" : L"This File Could Not Be Read");
    } else if (id == ID_IMPORT) {
        if (ask_file(false, file)) say(save_bring_back(file) ? L"It Comes with the Next Play" : L"This Is No Gardendless Save");
    } else {
        SYSTEMTIME t;
        GetLocalTime(&t);
        swprintf(file, MAX_PATH, L"Gardendless Save %04d-%02d-%02d.json", t.wYear, t.wMonth, t.wDay);
        if (ask_file(true, file)) say(save_export(file) ? L"Exported" : L"Not Exported. Press Play Once First");
    }
}

static void build(void)
{
    static const wchar_t *const names[PAGES] = { L"Game", L"Cheats and Mods", L"Tools", L"Saves", L"About" };
    g_font = launcher_font(g_self, 12, FW_NORMAL);
    g_bold = launcher_font(g_self, 12, FW_SEMIBOLD);
    HWND tabs = add(g_self, WC_TABCONTROLW, L"", WS_TABSTOP, 12, 10, WIDTH - 24, HEIGHT - 62, ID_TABS);
    for (int i = 0; i < PAGES; i++) SendMessageW(tabs, TCM_INSERTITEMW, (WPARAM)i, (LPARAM)&(TCITEMW){ .mask = TCIF_TEXT, .pszText = (wchar_t *)names[i] });
    RECT r = { 0, 0, S(WIDTH - 24), S(HEIGHT - 62) };
    SendMessageW(tabs, TCM_ADJUSTRECT, FALSE, (LPARAM)&r);
    for (int i = 0; i < PAGES; i++) g_page[i] = launcher_page(g_self, r.left + S(12), r.top + S(10), r.right - r.left, r.bottom - r.top, !i);

    HWND p = g_page[GAME];
    add(p, L"STATIC", L"Game Folder", 0, 14, 18, 80, 20, -1);
    add(p, L"EDIT", L"", ES_READONLY | ES_AUTOHSCROLL | WS_TABSTOP, 100, 14, 400, 24, ID_FOLDER);
    add(p, L"BUTTON", L"&Browse...", WS_TABSTOP, 508, 13, 84, 26, ID_BROWSE);
    add(p, L"STATIC", L"Version", 0, 14, 52, 80, 20, -1);
    add(p, L"STATIC", L"", 0, 100, 52, 490, 20, ID_VERSION);
    add(p, L"BUTTON", L"&Check for a New Version", WS_TABSTOP, 100, 78, 164, 26, ID_CHECK);
    add(p, L"STATIC", L"", SS_NOPREFIX | SS_CENTERIMAGE, 276, 78, 316, 26, ID_NEWEST);
    add(p, L"BUTTON", L"&Tell Me About Beta Versions Too", BS_AUTOCHECKBOX | WS_TABSTOP, 100, 114, 300, 20, ID_BETAS);
    add(p, L"STATIC", L"Startup Mode", 0, 14, 161, 84, 20, -1);
    add(p, L"BUTTON", L"&Full Screen", BS_AUTORADIOBUTTON | WS_GROUP | WS_TABSTOP, 100, 158, 300, 20, ID_FULL);
    add(p, L"BUTTON", L"&Windowed", BS_AUTORADIOBUTTON, 100, 183, 300, 20, ID_WINDOWED);
    add(p, L"STATIC", L"It Counts from the Next Play, Also for Levels from the Tools.", WS_GROUP, 100, 212, 490, 20, -1);
    CheckRadioButton(p, ID_FULL, ID_WINDOWED, g_settings.full_screen ? ID_FULL : ID_WINDOWED);
    CheckDlgButton(p, ID_BETAS, g_settings.betas);

    p = g_page[MODS];
    SendMessageW(add(p, L"STATIC", L"Cheats", 0, 14, 14, 270, 20, -1), WM_SETFONT, (WPARAM)g_bold, FALSE);
    add(p, L"STATIC", L"Win Levels, Open Worlds, and Unlock Plants. Set Your Coins and Gems.", 0, 14, 38, 270, 36, -1);
    add(p, L"BUTTON", L"Open &Cheat Window...", WS_TABSTOP, 14, 78, 176, 28, ID_CHEATS);
    add(p, L"BUTTON", L"Skip the O&riginal Game...", WS_TABSTOP, 14, 114, 176, 28, ID_ORIGINAL);
    add(p, L"STATIC", L"The Levels of PvZ2 Itself Count as Won. New Levels and Worlds Stay for You to Play.", 0, 14, 148, 270, 36, -1);
    add(p, L"STATIC", L"Your Cheats Count from the Next Play. A Copy of Your Save Is Kept First.", 0, 14, 190, 270, 36, ID_CHEATS_SAID);
    add(p, L"STATIC", L"", SS_ETCHEDVERT, 298, 14, 2, 230, -1);
    SendMessageW(add(p, L"STATIC", L"Mods", 0, 314, 14, 270, 20, -1), WM_SETFONT, (WPARAM)g_bold, FALSE);
    add(p, L"BUTTON", L"Our &New Look", BS_AUTOCHECKBOX | WS_TABSTOP, 314, 38, 270, 20, ID_LOOK);
    add(p, L"STATIC", L"The New Settings Page, the Scroll Bar, the \"i\" Button and the Power Button.", 0, 331, 60, 255, 40, -1);
    CheckDlgButton(p, ID_LOOK, g_settings.look);

    p = g_page[TOOLS];
    add(p, L"STATIC", L"Tools by the Makers of PvZ2 Gardendless, in a Window of Their Own. They Work without Internet.", 0, 14, 12, 570, 20, -1);
    for (int i = 0; i < (int)ARRAYSIZE(tools); i++) {
        int y = 40 + i * 42;
        add(p, L"STATIC", L"", SS_ETCHEDHORZ, 14, y, 578, 2, -1);
        SendMessageW(add(p, L"STATIC", tools[i].name, 0, 14, y + 6, 470, 16, -1), WM_SETFONT, (WPARAM)g_bold, FALSE);
        add(p, L"STATIC", tools[i].text, SS_ENDELLIPSIS, 14, y + 22, 480, 16, -1);
        add(p, L"BUTTON", L"Open", WS_TABSTOP, 508, y + 9, 84, 26, ID_TOOL + i);
    }

    p = g_page[SAVES];
    add(p, L"STATIC", L"Before Every Change, the Launcher Keeps a Copy of Your Save. Here You Can Bring One Back.", 0, 14, 12, 570, 20, -1);
    HWND list = add(p, WC_LISTVIEWW, L"", LVS_REPORT | LVS_NOCOLUMNHEADER | LVS_SINGLESEL | LVS_SHOWSELALWAYS | WS_BORDER | WS_TABSTOP, 14, 36, 578, 176, ID_LIST);
    ListView_SetExtendedListViewStyle(list, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);
    ListView_InsertColumn(list, 0, (&(LVCOLUMNW){ .mask = LVCF_WIDTH, .cx = S(300) }));
    ListView_InsertColumn(list, 1, (&(LVCOLUMNW){ .mask = LVCF_WIDTH | LVCF_FMT, .fmt = LVCFMT_RIGHT, .cx = S(250) }));
    ListView_InsertColumn(list, 2, (&(LVCOLUMNW){ .mask = LVCF_WIDTH }));
    add(p, L"BUTTON", L"&Bring This One Back", WS_TABSTOP, 14, 220, 134, 26, ID_BACK);
    add(p, L"BUTTON", L"&Export...", WS_TABSTOP, 156, 220, 78, 26, ID_EXPORT);
    add(p, L"BUTTON", L"&Import...", WS_TABSTOP, 242, 220, 78, 26, ID_IMPORT);
    add(p, L"STATIC", L"", SS_NOPREFIX | SS_CENTERIMAGE, 330, 220, 262, 26, ID_SAID);
    fill_saves();

    p = g_page[ABOUT];
    SendMessageW(add(p, L"STATIC", LAUNCHER_NAME L" " LAUNCHER_VERSION, 0, 14, 14, 560, 20, -1), WM_SETFONT, (WPARAM)g_bold, FALSE);
    add(p, L"STATIC", L"A Launcher and a New Look for PvZ2 Gardendless.\n\nUnofficial: It Is Not Made or Approved by the Makers of PvZ2 Gardendless, by Electronic Arts or by PopCap. "
        L"The Launcher Changes None of the Game's Files.\n\nOpen Source, Apache License 2.0. The Logo and the Icon Belong to the Makers of PvZ2 Gardendless.", 0, 14, 38, 570, 140, -1);

    add(g_self, L"BUTTON", L"OK", BS_DEFPUSHBUTTON | WS_TABSTOP, WIDTH - 12 - 74 - 82, HEIGHT - 38, 74, 26, IDOK);
    add(g_self, L"BUTTON", L"Cancel", WS_TABSTOP, WIDTH - 12 - 74, HEIGHT - 38, 74, 26, IDCANCEL);
    show_game();
}

static LRESULT CALLBACK options_proc(HWND h, UINT message, WPARAM wp, LPARAM lp)
{
    switch (message) {
    case WM_CREATE: g_self = h; build(); return 0;
    case WM_NOTIFY:
        if (((NMHDR *)lp)->idFrom == ID_TABS && ((NMHDR *)lp)->code == TCN_SELCHANGE) {
            int page = (int)SendMessageW(((NMHDR *)lp)->hwndFrom, TCM_GETCURSEL, 0, 0);
            for (int i = 0; i < PAGES; i++) ShowWindow(g_page[i], i == page ? SW_SHOW : SW_HIDE);
        } else if (((NMHDR *)lp)->idFrom == ID_LIST && ((NMHDR *)lp)->code == LVN_ITEMCHANGED)
            EnableWindow(GetDlgItem(g_page[SAVES], ID_BACK), ListView_GetSelectedCount(((NMHDR *)lp)->hwndFrom) > 0);
        return 0;
    case WM_COMMAND:
        switch (LOWORD(wp)) {
        case ID_CHEATS: cheats_open(h); return 0;
        case ID_TOOL: case ID_TOOL + 1: case ID_TOOL + 2: case ID_TOOL + 3: case ID_TOOL + 4: toolbox_open(h, tools[LOWORD(wp) - ID_TOOL].id); return 0;
        case ID_ORIGINAL: if (cheats_skip_original(h)) SetDlgItemTextW(g_page[MODS], ID_CHEATS_SAID, L"Saved. Press Play to Use It. Undo Is in the Cheat Window."); return 0;
        case ID_CHECK: SetDlgItemTextW(g_page[GAME], ID_NEWEST, L"Checking..."); EnableWindow(GetDlgItem(g_page[GAME], ID_CHECK), FALSE); launcher_ask_versions(true); return 0;
        case ID_BACK: case ID_EXPORT: case ID_IMPORT: saves_command(LOWORD(wp)); return 0;
        case ID_BROWSE: {
            wchar_t program[MAX_PATH];
            if (launcher_choose_game(h, program)) { wcscpy(g_chosen, program); g_picked = true; show_game(); }
            return 0;
        }
        case IDOK:
            if (g_picked) wcscpy(g_settings.game, g_chosen);
            g_settings.look = IsDlgButtonChecked(g_page[MODS], ID_LOOK);
            g_settings.full_screen = IsDlgButtonChecked(g_page[GAME], ID_FULL);
            g_settings.betas = IsDlgButtonChecked(g_page[GAME], ID_BETAS);
            if (!settings_save(&g_settings)) MessageBoxW(h, L"The Options Could Not Be Saved.", LAUNCHER_NAME, MB_ICONWARNING);
            launcher_refresh();
            /* fall through */
        case IDCANCEL: SendMessageW(h, WM_CLOSE, 0, 0); return 0;
        default: return 0;
        }
    case OPTIONS_VERSIONS: {
        wchar_t text[96];
        if (IsWindowEnabled(GetDlgItem(g_page[GAME], ID_CHECK))) return 0;   /* nobody asked here */
        updates_newest_text(text, 96, wp);
        SetDlgItemTextW(g_page[GAME], ID_NEWEST, text);
        EnableWindow(GetDlgItem(g_page[GAME], ID_CHECK), TRUE);
        return 0;
    }
    case WM_CLOSE: launcher_close_modal(h); return 0;
    case WM_DESTROY:
        DeleteObject(g_font);
        DeleteObject(g_bold);
        g_self = NULL;
        return 0;
    default: return DefWindowProcW(h, message, wp, lp);
    }
}

void options_open(HWND owner)
{
    static bool registered;
    if (!registered) { launcher_register(L"GardendlessOptions", options_proc); registered = true; }
    wcscpy(g_chosen, g_game);
    g_picked = false;
    launcher_modal(owner, L"GardendlessOptions", L"Options - " LAUNCHER_NAME, WIDTH, HEIGHT, IDOK);
}

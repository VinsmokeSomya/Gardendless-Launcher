/* SPDX-License-Identifier: Apache-2.0 */
/* The Options window. Nothing counts before OK. */
#include "Launcher.h"
#include "../game/FindGame.h"
#include <commctrl.h>
#include <stdio.h>
#include <uxtheme.h>

enum { WIDTH = 640, HEIGHT = 363 };
enum { GAME, MODS, ABOUT, PAGES };
enum { ID_TABS = 100, ID_FOLDER, ID_BROWSE, ID_VERSION, ID_LOOK };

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

static void build(void)
{
    static const wchar_t *const names[PAGES] = { L"Game", L"Cheats and Mods", L"About" };
    g_font = launcher_font(g_self, 12, FW_NORMAL);
    g_bold = launcher_font(g_self, 12, FW_SEMIBOLD);
    HWND tabs = add(g_self, WC_TABCONTROLW, L"", WS_TABSTOP, 12, 10, WIDTH - 24, HEIGHT - 62, ID_TABS);
    for (int i = 0; i < PAGES; i++) SendMessageW(tabs, TCM_INSERTITEMW, (WPARAM)i, (LPARAM)&(TCITEMW){ .mask = TCIF_TEXT, .pszText = (wchar_t *)names[i] });
    RECT r = { 0, 0, S(WIDTH - 24), S(HEIGHT - 62) };
    SendMessageW(tabs, TCM_ADJUSTRECT, FALSE, (LPARAM)&r);
    for (int i = 0; i < PAGES; i++) {
        g_page[i] = CreateWindowExW(WS_EX_CONTROLPARENT, L"GardendlessPage", L"", WS_CHILD | (i ? 0 : WS_VISIBLE), r.left + S(12), r.top + S(10), r.right - r.left, r.bottom - r.top, g_self, NULL,
                                    GetModuleHandleW(NULL), NULL);
        SetWindowPos(g_page[i], HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        EnableThemeDialogTexture(g_page[i], ETDT_ENABLETAB);
    }

    HWND p = g_page[GAME];
    add(p, L"STATIC", L"Game Folder", 0, 14, 18, 80, 20, -1);
    add(p, L"EDIT", L"", ES_READONLY | ES_AUTOHSCROLL | WS_TABSTOP, 100, 14, 400, 24, ID_FOLDER);
    add(p, L"BUTTON", L"&Browse...", WS_TABSTOP, 508, 13, 84, 26, ID_BROWSE);
    add(p, L"STATIC", L"Version", 0, 14, 52, 80, 20, -1);
    add(p, L"STATIC", L"", 0, 100, 52, 490, 20, ID_VERSION);

    p = g_page[MODS];
    SendMessageW(add(p, L"STATIC", L"Mods", 0, 14, 14, 400, 20, -1), WM_SETFONT, (WPARAM)g_bold, FALSE);
    add(p, L"BUTTON", L"&Our New Look", BS_AUTOCHECKBOX | WS_TABSTOP, 14, 38, 300, 20, ID_LOOK);
    add(p, L"STATIC", L"The New Settings Page, the Scroll Bar, the \"i\" Button and the Power Button.", 0, 31, 60, 560, 20, -1);
    CheckDlgButton(p, ID_LOOK, g_settings.look);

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
        }
        return 0;
    case WM_COMMAND:
        switch (LOWORD(wp)) {
        case ID_BROWSE: {
            wchar_t program[MAX_PATH];
            if (launcher_choose_game(h, program)) { wcscpy(g_chosen, program); g_picked = true; show_game(); }
            return 0;
        }
        case IDOK:
            if (g_picked) wcscpy(g_settings.game, g_chosen);
            g_settings.look = IsDlgButtonChecked(g_page[MODS], ID_LOOK);
            if (!settings_save(&g_settings)) MessageBoxW(h, L"The Options Could Not Be Saved.", LAUNCHER_NAME, MB_ICONWARNING);
            launcher_refresh();
            /* fall through */
        case IDCANCEL: SendMessageW(h, WM_CLOSE, 0, 0); return 0;
        default: return 0;
        }
    case WM_CLOSE:
        EnableWindow(GetWindow(h, GW_OWNER), TRUE);   /* before this window goes, or another program gets the keyboard */
        DestroyWindow(h);
        return 0;
    case WM_DESTROY:
        DeleteObject(g_font);
        DeleteObject(g_bold);
        g_self = NULL;
        return 0;
    default: return DefWindowProcW(h, message, wp, lp);
    }
}

static LRESULT CALLBACK page_proc(HWND h, UINT message, WPARAM wp, LPARAM lp)
{
    if (message == WM_COMMAND) return SendMessageW(GetParent(h), message, wp, lp);
    if (message == WM_CTLCOLORSTATIC) { SetBkMode((HDC)wp, TRANSPARENT); return (LRESULT)GetSysColorBrush(COLOR_WINDOW); }
    return DefWindowProcW(h, message, wp, lp);
}

void options_open(HWND owner)
{
    static bool registered;
    HINSTANCE self = GetModuleHandleW(NULL);
    if (!registered) {
        WNDCLASSEXW type = { .cbSize = sizeof type, .lpfnWndProc = options_proc, .hInstance = self, .hCursor = LoadCursorW(NULL, IDC_ARROW), .hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1),
            .lpszClassName = L"GardendlessOptions", .hIcon = LoadIconW(self, MAKEINTRESOURCEW(IDI_LAUNCHER)) };
        RegisterClassExW(&type);
        type.lpfnWndProc = page_proc;
        type.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
        type.lpszClassName = L"GardendlessPage";
        RegisterClassExW(&type);
        registered = true;
    }
    wcscpy(g_chosen, g_game);
    g_picked = false;
    RECT o, r = { 0, 0, launcher_scale(owner, WIDTH), launcher_scale(owner, HEIGHT) };
    AdjustWindowRectExForDpi(&r, WS_CAPTION | WS_SYSMENU, FALSE, 0, GetDpiForWindow(owner));
    GetWindowRect(owner, &o);
    int w = r.right - r.left, h = r.bottom - r.top;
    HWND window = CreateWindowExW(0, L"GardendlessOptions", L"Options - " LAUNCHER_NAME, WS_CAPTION | WS_SYSMENU | WS_POPUP, (o.left + o.right - w) / 2, (o.top + o.bottom - h) / 2, w, h, owner, NULL, self, NULL);
    if (!window) return;
    EnableWindow(owner, FALSE);
    ShowWindow(window, SW_SHOW);
    SetFocus(GetDlgItem(window, IDOK));
    MSG m;
    while (IsWindow(window) && GetMessageW(&m, NULL, 0, 0) > 0) {
        if (IsDialogMessageW(window, &m)) continue;
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
    EnableWindow(owner, TRUE);
    SetForegroundWindow(owner);
}

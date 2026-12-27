/* SPDX-License-Identifier: Apache-2.0 */
#include "Updates.h"
#include "Launcher.h"
#include "Shapes.h"
#include "../game/Versions.h"
#include <stdio.h>

enum { WIDE = 392, EDGE = 15, TIP = 6, ID_DO = 2, ID_CHECK };
static const COLORREF back = RGB(23, 19, 15), frame = RGB(91, 74, 53), ink = RGB(238, 238, 238), dim = RGB(170, 170, 170), good = RGB(139, 212, 106), fresh = RGB(255, 176, 74);

typedef struct {
    wchar_t version[64], state[48], head[32], text[400], act[48];   /* the head is bold, above the text */
    wchar_t own[64], own_state[32];   /* the launcher's row */
    bool is_good, own_is_good, act_is_main, own_wanted;
    download wanted;
} view;

static HWND g_panel;
static HFONT g_font, g_bold, g_title;
static bool g_asking, g_offline;
static int g_tip;   /* from the window's left */

/* The newest version for this player: a beta only when it is wanted, and never less than the one we tested, also without a connection. */
static download newest(bool *beta)
{
    versions v = versions_get();
    download d = v.stable;
    *beta = false;
    if (!*d.version || version_order(d.version, tested_version.version) < 0 || !wcscmp(d.version, tested_version.version)) d = tested_version;
    if (g_settings.betas && *v.beta.version && version_order(v.beta.version, d.version) > 0) { d = v.beta; *beta = true; }
    return d;
}

static view look(void)
{
    view v = { 0 };
    bool beta;
    download d = newest(&beta);
    if (!*g_game) {
        wcscpy(v.version, L"-");
        wcscpy(v.state, L"Not Installed");
        wcscpy(v.text, L"The Game Is Not Installed Yet.");
    } else if (*g_version && version_order(d.version, g_version) > 0) {
        bool tested = !wcscmp(d.version, GAME_TESTED);
        swprintf(v.version, 64, L"%ls \u2192 %ls", g_version, d.version);
        wcscpy(v.state, tested ? L"New, Tested" : beta ? L"New Beta, Not Tested" : L"New, Not Tested");
        wcscpy(v.text, tested ? L"We Tested This Version. A Copy of Your Save Is Kept First."
                              : L"We Have Not Tested This Version Yet. Some Things May Work as Expected, and Some May Not. A Copy of Your Save Is Kept First.");
        if (tested) swprintf(v.act, 48, L"Install %ls", d.version);
        else wcscpy(v.act, L"Install Anyway");
        v.act_is_main = tested;
        v.wanted = d;
    } else if (wcscmp(g_version, GAME_TESTED)) {
        wcscpy(v.version, *g_version ? g_version : L"Unknown");
        wcscpy(v.state, L"Not Tested");
        wcscpy(v.text, L"If Something Is Wrong, You Can Go Back to the Tested Version. If Our Look Does Not Fit, the Game Starts with Its Own.");
        wcscpy(v.act, L"Go Back to " GAME_TESTED);
        v.act_is_main = true;
        v.wanted = tested_version;
    } else {
        wcscpy(v.version, g_version);
        wcscpy(v.state, L"Tested");
        wcscpy(v.text, L"The Game Is Up to Date.");
        v.is_good = true;
    }

    /* A newer launcher comes first: perhaps it is the one that knows the new version of the game. */
    versions all = versions_get();
    int order = *all.launcher.version ? version_order(all.launcher.version, LAUNCHER_VERSION) : 0;
    v.own_is_good = order <= 0;
    if (order <= 0) wcscpy(v.own, LAUNCHER_VERSION);
    if (*all.launcher.version && order <= 0) wcscpy(v.own_state, L"Up to Date");
    if (order > 0) {
        swprintf(v.own, 64, LAUNCHER_VERSION L" \u2192 %ls", all.launcher.version);
        wcscpy(v.own_state, L"New Version");
        wcscpy(v.head, L"What's New");
        swprintf(v.text, 400, L"%ls\nYour Saves and Settings Stay as They Are.", all.launcher_notes);
        wcscpy(v.act, launcher_is_installed() ? L"Update Now" : L"Open the Download Page");
        v.act_is_main = v.own_wanted = true;
        v.wanted = all.launcher;
    }
    return v;
}

bool updates_has_news(void)
{
    bool beta;
    download d = newest(&beta);
    versions v = versions_get();
    if (*v.launcher.version && version_order(v.launcher.version, LAUNCHER_VERSION) > 0) return true;
    return *g_game && *g_version && (version_order(d.version, g_version) > 0 || wcscmp(g_version, GAME_TESTED));
}

void updates_newest_text(wchar_t *text, int size, bool answered)
{
    versions v = versions_get();
    if (!answered) wcscpy(text, L"No Connection. Try Again Later");
    else if (g_settings.betas && *v.beta.version && version_order(v.beta.version, v.stable.version) > 0) swprintf(text, (size_t)size, L"Newest: %ls. Newest Beta: %ls", v.stable.version, v.beta.version);
    else swprintf(text, (size_t)size, L"%ls Is the Newest Stable Version", v.stable.version);
}

/* -------------------------------------------------------------------- drawing */

static int S(int v) { return launcher_scale(g_panel, v); }

static void checked_text(wchar_t text[64])
{
    versions v = versions_get();
    SYSTEMTIME now;
    static const wchar_t *const months[12] = { L"Jan", L"Feb", L"Mar", L"Apr", L"May", L"Jun", L"Jul", L"Aug", L"Sep", L"Oct", L"Nov", L"Dec" };
    GetLocalTime(&now);
    if (g_asking) wcscpy(text, L"Checking...");
    else if (g_offline) wcscpy(text, L"No Connection");
    else if (!v.known) wcscpy(text, L"Last Checked: Never");
    else if (v.when.wDay == now.wDay && v.when.wMonth == now.wMonth) swprintf(text, 64, L"Last Checked: %ls", launcher_time(&v.when, (wchar_t[16]){ 0 }));
    else swprintf(text, 64, L"Last Checked: %d %ls", v.when.wDay, months[(v.when.wMonth + 11) % 12]);
}

static void put(HDC dc, HFONT font, COLORREF color, const wchar_t *text, int x, int y, int w, UINT how)
{
    RECT r = { x, y, x + w, y + S(200) };
    SelectObject(dc, font);
    SetTextColor(dc, color);
    DrawTextW(dc, text, -1, &r, how | DT_NOPREFIX);
}

static void paint(HDC dc)
{
    RECT all;
    GetClientRect(g_panel, &all);
    HBRUSH line = CreateSolidBrush(frame);
    launcher_background(g_panel, dc);   /* behind the round corners */
    shape_balloon(dc, &all, (float)S(8), (float)max(1, S(1)), (float)g_tip, (float)S(TIP), back, frame);
    all.bottom -= S(TIP);
    view v = look();
    int left = S(EDGE), wide = all.right - 2 * left, y = S(12);
    SetBkMode(dc, TRANSPARENT);
    HGDIOBJ old = SelectObject(dc, g_font);
    put(dc, g_title, ink, L"Updates", left, y, wide, DT_SINGLELINE);
    y += S(28);
    for (int i = 0; i < 2; i++, y += S(27)) {
        RECT rule = { left, y, left + wide, y + max(1, S(1)) };
        FillRect(dc, &rule, line);
        bool fine = i ? v.is_good : v.own_is_good;
        float u = (float)S(100) / 100, cx = (float)left + 4 * u, cy = (float)y + 14 * u;
        if (fine) {
            shape_line(dc, cx - 3.6f * u, cy + .2f * u, cx - 1.1f * u, cy + 2.8f * u, 1.5f * u, good);
            shape_line(dc, cx - 1.1f * u, cy + 2.8f * u, cx + 3.9f * u, cy - 3.4f * u, 1.5f * u, good);
        } else shape_disc(dc, cx, cy, 3.4f * u, fresh);
        put(dc, g_bold, ink, i ? L"Gardendless" : L"Launcher", left + S(18), y + S(5), S(94), DT_SINGLELINE);
        put(dc, g_font, ink, i ? v.version : v.own, left + S(112), y + S(5), S(140), DT_SINGLELINE);
        put(dc, g_font, fine ? good : fresh, i ? v.state : v.own_state, left + S(180), y + S(5), wide - S(180), DT_SINGLELINE | DT_RIGHT);
    }
    if (*v.head) { put(dc, g_bold, ink, v.head, left, y + S(4), wide, DT_SINGLELINE); y += S(18); }
    put(dc, g_font, ink, v.text, left, y + S(4), wide, DT_WORDBREAK);
    wchar_t text[64];
    checked_text(text);
    put(dc, g_font, dim, text, left, all.bottom - S(33), S(150), DT_SINGLELINE);
    SelectObject(dc, old);
    DeleteObject(line);
}

static void draw_button(const DRAWITEMSTRUCT *d)
{
    wchar_t text[48];
    RECT r = d->rcItem;
    bool main = GetWindowLongPtrW(d->hwndItem, GWLP_USERDATA) != 0;
    HBRUSH base = CreateSolidBrush(back);
    FillRect(d->hDC, &r, base);
    DeleteObject(base);
    shape_box(d->hDC, &r, (float)S(5), (float)max(1, S(1)), main ? RGB(255, 167, 38) : RGB(42, 35, 27), main ? RGB(255, 167, 38) : RGB(107, 90, 68));
    HGDIOBJ old_font = SelectObject(d->hDC, main ? g_bold : g_font);
    GetWindowTextW(d->hwndItem, text, 48);
    SetBkMode(d->hDC, TRANSPARENT);
    SetTextColor(d->hDC, d->itemState & ODS_DISABLED ? RGB(130, 120, 110) : main ? RGB(34, 20, 0) : RGB(255, 255, 255));
    DrawTextW(d->hDC, text, -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    if ((d->itemState & ODS_FOCUS) && !(d->itemState & ODS_NOFOCUSRECT)) { InflateRect(&r, -S(3), -S(3)); DrawFocusRect(d->hDC, &r); }
    SelectObject(d->hDC, old_font);
}

/* ------------------------------------------------------------------- the window */

static void add_button(const wchar_t *text, int id, bool main, int *right, int y)
{
    HDC dc = GetDC(g_panel);
    HGDIOBJ old = SelectObject(dc, main ? g_bold : g_font);
    RECT r = { 0 };
    DrawTextW(dc, text, -1, &r, DT_CALCRECT | DT_SINGLELINE | DT_NOPREFIX);
    SelectObject(dc, old);
    ReleaseDC(g_panel, dc);
    int w = r.right + S(24);
    HWND b = CreateWindowExW(0, L"BUTTON", text, WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW, *right - w, y, w, S(27), g_panel, (HMENU)(INT_PTR)id, GetModuleHandleW(NULL), NULL);
    SetWindowLongPtrW(b, GWLP_USERDATA, main);
    *right -= w + S(8);
}

/* Its height follows the text, and it stands on its lower edge. */
static void arrange(void)
{
    RECT place, r = { 0, 0, S(WIDE - 2 * EDGE), 0 };
    view v = look();
    for (HWND c; (c = GetWindow(g_panel, GW_CHILD));) DestroyWindow(c);
    HDC dc = GetDC(g_panel);
    HGDIOBJ old = SelectObject(dc, g_font);
    DrawTextW(dc, v.text, -1, &r, DT_CALCRECT | DT_WORDBREAK | DT_NOPREFIX);
    SelectObject(dc, old);
    ReleaseDC(g_panel, dc);
    int height = S(12 + 28 + 54 + 4) + (*v.head ? S(18) : 0) + r.bottom + S(12 + 27 + 13), right = S(WIDE - EDGE), y = height - S(13 + 27);
    GetWindowRect(g_panel, &place);
    MapWindowPoints(NULL, GetParent(g_panel), (POINT *)&place, 2);
    height += S(TIP);
    SetWindowPos(g_panel, HWND_TOP, place.right - S(WIDE), place.bottom - height, S(WIDE), height, SWP_NOACTIVATE);
    if (*v.act) add_button(v.act, ID_DO, v.act_is_main, &right, y);
    else add_button(L"Check Again", ID_CHECK, false, &right, y);
    EnableWindow(GetDlgItem(g_panel, ID_CHECK), !g_asking);
    InvalidateRect(g_panel, NULL, FALSE);
}

static LRESULT CALLBACK proc(HWND h, UINT message, WPARAM wp, LPARAM lp)
{
    switch (message) {
    case WM_PAINT: {
        PAINTSTRUCT p;
        RECT all;
        HDC to = BeginPaint(h, &p), dc = CreateCompatibleDC(to);
        GetClientRect(h, &all);
        HBITMAP memory = CreateCompatibleBitmap(to, all.right, all.bottom);
        HGDIOBJ old = SelectObject(dc, memory);
        paint(dc);
        BitBlt(to, 0, 0, all.right, all.bottom, dc, 0, 0, SRCCOPY);
        SelectObject(dc, old);
        DeleteObject(memory);
        DeleteDC(dc);
        EndPaint(h, &p);
        return 0;
    }
    case WM_ERASEBKGND: return 1;
    case WM_DRAWITEM: draw_button((const DRAWITEMSTRUCT *)lp); return TRUE;
    case WM_COMMAND:
        if (LOWORD(wp) == ID_CHECK) launcher_ask_versions(true);
        if (LOWORD(wp) == ID_DO) {
            view v = look();
            updates_close();
            if (v.own_wanted) launcher_update_self(&v.wanted);
            else launcher_get(&v.wanted);
        }
        return 0;
    case WM_NCHITTEST: return HTCLIENT;
    case WM_DESTROY:
        DeleteObject(g_font);
        DeleteObject(g_bold);
        DeleteObject(g_title);
        g_panel = NULL;
        return 0;
    default: return DefWindowProcW(h, message, wp, lp);
    }
}

void updates_close(void) { if (g_panel) DestroyWindow(g_panel); }

void updates_ask(void)
{
    g_asking = true;
    g_offline = false;
    if (g_panel) arrange();
}
bool updates_asking(void) { return g_asking; }

void updates_refresh(bool answered)
{
    g_offline = g_asking && !answered;
    g_asking = false;
    if (g_panel) arrange();
}

void updates_toggle(HWND parent, int right, int bottom, int tip)
{
    static bool registered;
    if (g_panel) { updates_close(); return; }
    if (!registered) { launcher_register(L"GardendlessUpdates", proc); registered = true; }
    g_panel = CreateWindowExW(WS_EX_CONTROLPARENT, L"GardendlessUpdates", L"Updates", WS_CHILD | WS_CLIPCHILDREN, right - 10, bottom - 10, 10, 10, parent, NULL, GetModuleHandleW(NULL), NULL);
    if (!g_panel) return;
    g_tip = tip - (right - S(WIDE));
    g_font = launcher_font(g_panel, 12, FW_NORMAL);
    g_bold = launcher_font(g_panel, 12, FW_SEMIBOLD);
    g_title = launcher_font(g_panel, 14, FW_SEMIBOLD);
    arrange();
    ShowWindow(g_panel, SW_SHOWNA);
}

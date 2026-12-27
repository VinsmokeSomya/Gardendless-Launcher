/* SPDX-License-Identifier: Apache-2.0 */
/* The cheat window: worlds with their plants, the plants of no world, coins and gems. What the player chooses is a wish, and the next Play puts it
 * into the save (../game/SaveFile.h). */
#include "Launcher.h"
#include "PlantGrid.h"
#include "../game/SaveFile.h"
#include <commctrl.h>
#include <stdio.h>
#include <stdlib.h>
#include <shlwapi.h>
#include <string.h>

/* The most coins and gems, measured in all three games on December 26, 2026:
 *
 *                                      | Reflourished   | AltverZ               | Gardendless
 *   The highest number the game holds  | 2,147,483,647  | 2,147,483,647         | 9,007,199,254,740,991
 *   One more than that                 | flips to minus | flips to minus        | counts wrong
 *                                      | 2,147,483,648  | 2,147,483,648         |
 *   Coins that fit on the screen       | 999,999,999    | 999,999,999           | 999,999,999
 *   Gems that fit on the screen        | 9,999,999      | 9,999,999 (Gauntlets) | 999,999,999
 *   Less than 0                        | shown as 0, but saved as it is, in all three
 *
 * All three launchers use the same two limits, the lowest that fit. */
enum { MOST_COINS = 999999999, MOST_GEMS = 9999999 };

enum { WIDTH = 640, HEIGHT = 448 };
enum { WORLDS, PREMIUM, MONEY, PAGES };
enum {
    ID_TABS = 100, ID_UNDO, ID_STATUS, ID_APPLY,
    ID_LIST = 110, ID_NAME, ID_LOCKED, ID_OPEN, ID_FINISHED, ID_LEVEL, ID_LEVEL_TEXT, ID_COUNT, ID_PLANTS, ID_SKIP, ID_ALL, ID_ORIGINAL, ID_SIDES, ID_SIDES_COUNT, ID_SIDES_TEXT,
    ID_SEARCH = 130, ID_UNLOCK, ID_FREE_COUNT, ID_FREE,
    ID_MONEY = 140   /* coins from here on, gems 10 later: the field, the line below it, three buttons */
};

static HWND g_self, g_page[PAGES];
static HFONT g_font, g_bold;
static game_data *g_data;
static progress g_now, g_then;
static int g_world, g_shown[MOST_PLANTS], g_shown_count;   /* the plants that the search leaves */
static bool g_wrong[2], g_filling;

static const struct { const wchar_t *name; int most, more[3]; } money[2] = {
    { L"Coins", MOST_COINS, { 10000, 100000, 1000000 } }, { L"Gems", MOST_GEMS, { 100, 1000, 10000 } } };

static int S(int v) { return launcher_scale(g_self, v); }
static HWND item(int page, int id) { return GetDlgItem(g_page[page], id); }
static void say(const wchar_t *text) { SetDlgItemTextW(g_self, ID_STATUS, text); }
static long long *amount(progress *p, int which) { return which ? &p->gems : &p->coins; }

/* ---------------------------------------------------------------- showing it */

static void show_worlds(void)
{
    HWND list = item(WORLDS, ID_LIST);
    wchar_t text[64];
    for (int i = 0; i < g_data->worlds; i++) {
        int n = g_then.level[i], all = g_data->world[i].levels;
        if (n < 0) wcscpy(text, L"Locked");
        else if (n >= all) wcscpy(text, L"Finished");
        else swprintf(text, 64, L"%d of %d", n, all);
        wchar_t old[64] = L"";
        ListView_GetItemText(list, i, 1, old, 64);
        if (wcscmp(old, text)) ListView_SetItemText(list, i, 1, text);
    }
    const game_world *w = &g_data->world[g_world];
    int level = g_then.level[g_world], plants = 0, upgrades = 0;
    SetWindowTextW(item(WORLDS, ID_NAME), w->name);
    CheckDlgButton(g_page[WORLDS], ID_LOCKED, level < 0);
    CheckDlgButton(g_page[WORLDS], ID_OPEN, level >= 0 && level < w->levels);
    CheckDlgButton(g_page[WORLDS], ID_FINISHED, level >= w->levels);
    EnableWindow(item(WORLDS, ID_LOCKED), !w->always);
    EnableWindow(item(WORLDS, ID_LEVEL), level >= 0);
    EnableWindow(item(WORLDS, ID_SKIP), level < w->levels);
    SendMessageW(item(WORLDS, ID_LEVEL), TBM_SETRANGEMAX, FALSE, w->levels);
    SendMessageW(item(WORLDS, ID_LEVEL), TBM_SETPOS, TRUE, max(0, level));
    if (level < 0) wcscpy(text, L"Locked");
    else swprintf(text, 64, L"%d of %d", level, w->levels);
    SetWindowTextW(item(WORLDS, ID_LEVEL_TEXT), text);
    grid_plant cells[MOST_GAINS];
    int n = 0;
    for (int sides = 1; sides >= 0; sides--) for (int i = 0; i < w->plants; i++) {   /* what the tick gives stands right below it */
        const gain *g = &w->plant[i];
        if ((g->level == 0) != (sides == 1)) continue;
        cells[n] = (grid_plant){ .picture = g->plant, .name = g_data->plant[g->plant].name, .on = g_then.plant[g->plant] };
        if (g->level) swprintf(cells[n].note, 24, L"Level %d", g->level);
        else wcscpy(cells[n].note, L"Plant Quest");
        plants += cells[n++].on;
    }
    int won = progress_sides(g_data, &g_then, g_world);
    CheckDlgButton(g_page[WORLDS], ID_SIDES, w->sides && won == w->sides);
    if (level < w->levels && GetFocus() == item(WORLDS, ID_SIDES)) SetFocus(item(WORLDS, ID_LIST));   /* a gray tick may not keep the keyboard */
    EnableWindow(item(WORLDS, ID_SIDES), w->sides && level >= w->levels);
    swprintf(text, 64, L"%d of %d", won, w->sides);
    SetWindowTextW(item(WORLDS, ID_SIDES_COUNT), text);
    SetWindowTextW(item(WORLDS, ID_SIDES_TEXT), !w->sides ? L"This World Has No Side Levels" : level >= w->levels ? L"The Plant Quests, and Extra Levels Such as 20-1" : L"Win All Main Levels First");
    for (int i = 0; i < w->upgrades; i++) upgrades += level >= 0 && (w->upgrade[i] ? w->upgrade[i] <= level : level >= w->levels);
    if (w->upgrades) swprintf(text, 64, L"Plants: %d of %d   Upgrades: %d of %d", plants, w->plants, upgrades, w->upgrades);
    else swprintf(text, 64, L"Plants: %d of %d", plants, w->plants);
    SetWindowTextW(item(WORLDS, ID_COUNT), text);
    plant_grid_set(item(WORLDS, ID_PLANTS), cells, w->plants);
}

static bool is_free(int i) { return !g_data->plant[i].by_world && !g_data->plant[i].start; }

static int by_name(const void *a, const void *b) { return lstrcmpiW(g_data->plant[*(const int *)a].name, g_data->plant[*(const int *)b].name); }

/* The plants that belong to no world and whose name has what is typed in the search. */
static void fill_free(void)
{
    wchar_t find[64];
    GetWindowTextW(item(PREMIUM, ID_SEARCH), find, 64);
    g_shown_count = 0;
    for (int i = 0; i < g_data->plants; i++) if (is_free(i) && (!*find || StrStrIW(g_data->plant[i].name, find))) g_shown[g_shown_count++] = i;
    qsort(g_shown, (size_t)g_shown_count, sizeof *g_shown, by_name);
}

static void show_free(void)
{
    static grid_plant cells[MOST_PLANTS];
    int have = 0, all = 0;
    wchar_t text[64];
    for (int i = 0; i < g_data->plants; i++) if (is_free(i)) { all++; have += g_then.plant[i]; }
    for (int i = 0; i < g_shown_count; i++) cells[i] = (grid_plant){ .picture = g_shown[i], .name = g_data->plant[g_shown[i]].name, .on = g_then.plant[g_shown[i]] };
    swprintf(text, 64, L"%d of %d Unlocked", have, all);
    SetWindowTextW(item(PREMIUM, ID_FREE_COUNT), text);
    EnableWindow(item(PREMIUM, ID_UNLOCK), have < all);
    plant_grid_set(item(PREMIUM, ID_FREE), cells, g_shown_count);
}

static void show_money(void)
{
    for (int i = 0; i < 2; i++) {
        int id = ID_MONEY + i * 10;
        long long now = *amount(&g_now, i), then = *amount(&g_then, i);
        wchar_t text[128], a[32], b[32];
        if (now == then) swprintf(text, 128, L"You Have %ls Now", launcher_number(now, a));
        else swprintf(text, 128, L"You Have %ls Now \u2192 %ls After the Next Play", launcher_number(now, a), launcher_number(then, b));
        SetWindowTextW(item(MONEY, id + 1), text);
        if (GetFocus() == item(MONEY, id) || g_wrong[i]) continue;   /* what the player is typing stays */
        g_filling = true;
        SetWindowTextW(item(MONEY, id), launcher_number(then, a));
        g_filling = false;
    }
}

static void show_all(void)
{
    if (!g_data) return;
    show_worlds();
    show_free();
    show_money();
    EnableWindow(GetDlgItem(g_self, ID_APPLY), memcmp(&g_then, &g_now, sizeof g_now) != 0 && !g_wrong[0] && !g_wrong[1]);
}

static void changed(void) { say(L""); show_all(); }

/* ------------------------------------------------------------- coins and gems */

/* A whole number, with or without the commas that we write: -1 when it is none, and most + 1 when it is too high. Nothing is 0. The field stops
 * other keys, but not a pasted "-5" or "1.5". */
static long long read_amount(const wchar_t *text, long long most)
{
    size_t length = wcslen(text);
    bool commas = wcschr(text, L',');
    long long n = 0;
    for (size_t i = 0; i < length; i++) {
        if (commas && i && (length - i) % 4 == 0) { if (text[i] != L',') return -1; }
        else if (text[i] < L'0' || text[i] > L'9') return -1;
        else if (n <= most) n = n * 10 + (text[i] - L'0');
    }
    return min(n, most + 1);
}

static void type_amount(int which)
{
    wchar_t text[32], shown[96], a[32];
    int most = money[which].most;
    GetWindowTextW(item(MONEY, ID_MONEY + which * 10), text, 32);
    long long n = read_amount(text, most);
    g_wrong[which] = n < 0 || n > most;
    *amount(&g_then, which) = g_wrong[which] ? *amount(&g_now, which) : n;
    swprintf(shown, 96, n < 0 ? L"Type a Whole Number from 0 to %ls" : L"Too High. The Most Is %ls", launcher_number(most, a));
    say(g_wrong[which] ? shown : L"");
    show_all();
}

/* Adds only what still fits, and never takes from a player who has more than that. */
static void add_amount(int which, int more)
{
    long long *to = amount(&g_then, which), have = max(*to, 0), most = money[which].most, fits = have < most ? min(more, most - have) : 0;
    wchar_t text[96] = L"", a[32], b[32];
    if (fits) *to = have + fits;
    g_wrong[which] = false;
    if (!fits) wcscpy(text, L"You Already Have the Most");
    else if (fits < more) swprintf(text, 96, L"Only %ls Added. The Most Is %ls", launcher_number(fits, a), launcher_number(most, b));
    say(text);
    show_all();
}

/* ------------------------------------------------------------------ building it */

static HWND add(HWND parent, const wchar_t *kind, const wchar_t *text, DWORD style, int x, int y, int w, int h, int id)
{
    HWND c = CreateWindowExW(!wcscmp(kind, L"EDIT") || !wcscmp(kind, WC_LISTVIEWW) ? WS_EX_CLIENTEDGE : 0, kind, text, WS_CHILD | WS_VISIBLE | style, S(x), S(y), S(w), S(h), parent,
                             (HMENU)(INT_PTR)id, GetModuleHandleW(NULL), NULL);
    SendMessageW(c, WM_SETFONT, (WPARAM)g_font, FALSE);
    return c;
}

static void build_worlds(HWND p)
{
    HWND list = add(p, WC_LISTVIEWW, L"", LVS_REPORT | LVS_NOCOLUMNHEADER | LVS_SINGLESEL | LVS_SHOWSELALWAYS | WS_TABSTOP, 12, 12, 214, 262, ID_LIST);
    ListView_SetExtendedListViewStyle(list, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);
    ListView_InsertColumn(list, 0, (&(LVCOLUMNW){ .mask = LVCF_WIDTH, .cx = S(126) }));
    ListView_InsertColumn(list, 1, (&(LVCOLUMNW){ .mask = LVCF_WIDTH | LVCF_FMT, .fmt = LVCFMT_RIGHT, .cx = S(64) }));
    for (int i = 0; i < g_data->worlds; i++) ListView_InsertItem(list, (&(LVITEMW){ .mask = LVIF_TEXT, .iItem = i, .pszText = g_data->world[i].name }));
    ListView_SetItemState(list, g_world, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
    add(p, L"BUTTON", L"&Skip a Level", WS_TABSTOP, 12, 282, 92, 26, ID_SKIP);
    add(p, L"BUTTON", L"&Finish All Worlds", WS_TABSTOP, 110, 282, 116, 26, ID_ALL);
    add(p, L"BUTTON", L"Skip the O&riginal Game...", WS_TABSTOP, 12, 314, 214, 26, ID_ORIGINAL);
    SendMessageW(add(p, L"STATIC", L"", SS_NOPREFIX, 240, 10, 350, 24, ID_NAME), WM_SETFONT, (WPARAM)g_bold, FALSE);
    static const wchar_t *const states[3] = { L"&Locked", L"&Open", L"Fi&nished" };
    for (int i = 0; i < 3; i++) add(p, L"BUTTON", states[i], BS_AUTORADIOBUTTON | BS_PUSHLIKE | WS_TABSTOP | (i ? 0 : WS_GROUP), 240 + i * 82, 38, 76, 26, ID_LOCKED + i);
    add(p, L"STATIC", L"Main Levels", WS_GROUP, 240, 76, 70, 20, -1);
    add(p, TRACKBAR_CLASSW, L"Main Levels", TBS_HORZ | TBS_NOTICKS | WS_TABSTOP, 306, 72, 222, 26, ID_LEVEL);
    add(p, L"STATIC", L"", SS_RIGHT, 530, 76, 60, 20, ID_LEVEL_TEXT);
    add(p, L"BUTTON", L"&Win the Side Levels Too", BS_CHECKBOX | WS_TABSTOP, 240, 102, 280, 20, ID_SIDES);
    add(p, L"STATIC", L"", SS_RIGHT, 530, 104, 60, 20, ID_SIDES_COUNT);
    add(p, L"STATIC", L"", SS_NOPREFIX, 257, 122, 334, 20, ID_SIDES_TEXT);
    add(p, L"STATIC", L"", 0, 240, 146, 350, 20, ID_COUNT);
    plant_grid_create(p, S(240), S(168), S(352), S(170), ID_PLANTS, 2, false, g_font);
}

static void build(void)
{
    static const wchar_t *const names[PAGES] = { L"Worlds and Plants", L"Premium Plants", L"Coins and Gems" };
    g_font = launcher_font(g_self, 12, FW_NORMAL);
    g_bold = launcher_font(g_self, 16, FW_SEMIBOLD);
    HWND tabs = add(g_self, WC_TABCONTROLW, L"", WS_TABSTOP, 12, 10, WIDTH - 24, HEIGHT - 58, ID_TABS);
    for (int i = 0; i < PAGES; i++) SendMessageW(tabs, TCM_INSERTITEMW, (WPARAM)i, (LPARAM)&(TCITEMW){ .mask = TCIF_TEXT, .pszText = (wchar_t *)names[i] });
    RECT r = { 0, 0, S(WIDTH - 24), S(HEIGHT - 58) };
    SendMessageW(tabs, TCM_ADJUSTRECT, FALSE, (LPARAM)&r);
    for (int i = 0; i < PAGES; i++) g_page[i] = launcher_page(g_self, r.left + S(12), r.top + S(10), r.right - r.left, r.bottom - r.top, !i);

    build_worlds(g_page[WORLDS]);

    HWND p = g_page[PREMIUM];
    add(p, L"STATIC", L"These Plants Belong to No World. In the Game You Buy Them or Win Them, So You May Pick Any of Them.", 0, 14, 12, 580, 20, -1);
    HWND search = add(p, L"EDIT", L"", ES_AUTOHSCROLL | WS_TABSTOP, 14, 38, 340, 24, ID_SEARCH);
    SendMessageW(search, EM_SETCUEBANNER, TRUE, (LPARAM)L"Find a Plant");
    SendMessageW(search, EM_LIMITTEXT, 60, 0);
    add(p, L"BUTTON", L"&Unlock All", WS_TABSTOP, 364, 37, 84, 26, ID_UNLOCK);
    add(p, L"STATIC", L"", SS_RIGHT, 456, 42, 134, 20, ID_FREE_COUNT);
    plant_grid_create(p, S(14), S(70), S(578), S(268), ID_FREE, 3, true, g_font);

    p = g_page[MONEY];
    for (int i = 0; i < 2; i++) {
        int id = ID_MONEY + i * 10, y = 16 + i * 60;
        add(p, L"STATIC", money[i].name, 0, 16, y + 4, 84, 20, -1);
        SendMessageW(add(p, L"EDIT", L"", ES_NUMBER | ES_RIGHT | WS_TABSTOP, 104, y, 130, 24, id), EM_LIMITTEXT, 28, 0);
        add(p, L"STATIC", L"", SS_NOPREFIX, 104, y + 30, 490, 20, id + 1);
        for (int k = 0; k < 3; k++) {
            wchar_t text[34] = L"+";
            launcher_number(money[i].more[k], text + 1);
            add(p, L"BUTTON", text, WS_TABSTOP, 246 + k * 98, y - 1, 92, 26, id + 2 + k);
        }
    }
    add(p, L"STATIC", L"You Can Have Up to 999,999,999 Coins and 9,999,999 Gems.\nNothing Changes Until You Press Apply. The Next Play Puts It into Your Save, and a Copy of the Old One Is Kept.", 0, 16,
        140, 580, 60, -1);

    add(g_self, L"BUTTON", L"&Undo", WS_TABSTOP, 12, HEIGHT - 38, 78, 26, ID_UNDO);
    add(g_self, L"STATIC", L"", SS_NOPREFIX | SS_CENTERIMAGE, 102, HEIGHT - 38, 358, 26, ID_STATUS);
    add(g_self, L"BUTTON", L"&Apply", BS_DEFPUSHBUTTON | WS_TABSTOP, WIDTH - 172, HEIGHT - 38, 76, 26, ID_APPLY);
    add(g_self, L"BUTTON", L"Close", WS_TABSTOP, WIDTH - 88, HEIGHT - 38, 76, 26, IDCANCEL);
    fill_free();
}

/* ------------------------------------------------------------- what is clicked */

static void tell_play_first(HWND owner)
{
    launcher_tell(owner, L"Press Play Once First", L"The Launcher Learns the Worlds, the Plants and Your Save While the Game Runs. Wait About 20 Seconds on the Title, Then Close the Game and Come Back.");
}

static bool waiting(void) { progress a, b; return save_load(g_data, &a, &b) && memcmp(&a, &b, sizeof a); }

/* Every world with its numbers, so that nobody has to guess what is skipped. */
static bool ask_skip(HWND owner, const game_data *d, progress *p)
{
    progress then = *p;
    if (!progress_skip_original(d, &then)) { launcher_tell(owner, L"Nothing to Skip", L"You Have Won All Levels of PvZ2 Itself Already."); return false; }
    wchar_t *text = calloc(4000, sizeof *text), others[400] = L"";
    if (!text) return false;
    wcscpy(text, L"These Levels Are from PvZ2 Itself. They Count as Won, and You Get Their Plants:\n\n");
    for (int i = 0; i < d->worlds; i++) {
        const game_world *w = &d->world[i];
        if (wcslen(text) > 2800 || wcslen(others) > 300) break;
        if (w->original) swprintf(text + wcslen(text), 200, L"\u2022 %ls: Level 1 to %d of %d\n", w->name, w->original, w->levels);
        else swprintf(others + wcslen(others), 90, L"\u2022 %ls: All %d Levels\n", w->name, w->levels);
    }
    swprintf(text + wcslen(text), 900, L"\nThis Stays for You to Play:\n\n\u2022 All Later Levels of These Worlds\n%ls\u2022 The Extra Levels and the Quests\n\n"
             L"It Counts from the Next Play. A Copy of Your Save Is Kept First.", others);
    bool yes = launcher_ask(owner, L"Skip the Original Game?", text, L"&Skip");
    free(text);
    if (yes) *p = then;
    return yes;
}

bool cheats_skip_original(HWND owner)
{
    game_data *d = data_load();
    progress now, then;
    bool known = d && save_load(d, &now, &then), done = false;
    if (!known) tell_play_first(owner);
    else if (ask_skip(owner, d, &then)) done = wish_save(d, &now, &then);
    data_free(d);
    return done;
}

static void saved(bool ok)
{
    say(ok ? L"Saved. Press Play to Use It" : L"Could Not Be Saved. Is the Disk Full?");
    if (ok) { EnableWindow(GetDlgItem(g_self, ID_UNDO), TRUE); EnableWindow(GetDlgItem(g_self, ID_APPLY), FALSE); }
}

/* Many players want to keep the side levels to play, so this asks. */
static void finish_all(void)
{
    static const TASKDIALOG_BUTTON buttons[2] = { { 101, L"&Main Levels Only" }, { 102, L"&Side Levels Too" } };
    static bool given[MOST_PLANTS];
    int sides = 0, plants = 0, answer = 0;
    wchar_t text[200];
    memset(given, 0, sizeof given);
    for (int i = 0; i < g_data->worlds; i++) {
        const game_world *w = &g_data->world[i];
        sides += w->sides;
        for (int k = 0; k < w->plants; k++) if (!w->plant[k].level && !given[w->plant[k].plant]) { given[w->plant[k].plant] = true; plants++; }
    }
    swprintf(text, 200, L"There Are Also %d Side Levels, with %d Plants. You Can Leave Them to Play Yourself.", sides, plants);
    TASKDIALOGCONFIG c = { .cbSize = sizeof c, .hwndParent = g_self, .dwFlags = TDF_POSITION_RELATIVE_TO_WINDOW | TDF_ALLOW_DIALOG_CANCELLATION, .pszWindowTitle = LAUNCHER_NAME,
        .pszMainInstruction = L"Finish All Worlds?", .pszContent = text, .dwCommonButtons = TDCBF_CANCEL_BUTTON, .cButtons = 2, .pButtons = buttons, .nDefaultButton = 101 };
    if (FAILED(TaskDialogIndirect(&c, &answer, NULL, NULL)) || answer < 101) return;
    for (int i = 0; i < g_data->worlds; i++) {
        progress_set_world(g_data, &g_then, i, g_data->world[i].levels);
        if (answer == 102) progress_set_sides(g_data, &g_then, &g_now, i, true);
    }
    changed();
}

static void command(int id, int code)
{
    const game_world *w = &g_data->world[g_world];
    int level = g_then.level[g_world];
    switch (id) {
    case IDCANCEL: SendMessageW(g_self, WM_CLOSE, 0, 0); return;
    case IDOK: case ID_APPLY:
        if (!IsWindowEnabled(GetDlgItem(g_self, ID_APPLY))) return;
        saved(wish_save(g_data, &g_now, &g_then));
        return;
    case ID_UNDO:
        wish_forget();
        g_wrong[0] = g_wrong[1] = false;
        save_load(g_data, &g_now, &g_then);
        show_all();
        EnableWindow(GetDlgItem(g_self, ID_UNDO), FALSE);
        say(L"Undone. Your Save Stays as It Is");
        return;
    case ID_LOCKED: progress_set_world(g_data, &g_then, g_world, -1); changed(); return;
    case ID_OPEN: if (level < 0 || level >= w->levels) progress_set_world(g_data, &g_then, g_world, 0); changed(); return;
    case ID_FINISHED: progress_set_world(g_data, &g_then, g_world, w->levels); changed(); return;
    case ID_SKIP: progress_set_world(g_data, &g_then, g_world, level + 1); changed(); return;
    case ID_SIDES: progress_set_sides(g_data, &g_then, &g_now, g_world, progress_sides(g_data, &g_then, g_world) < w->sides); changed(); return;
    case ID_ALL: finish_all(); return;
    case ID_ORIGINAL:
        if (!ask_skip(g_self, g_data, &g_then)) return;
        changed();
        if (!g_wrong[0] && !g_wrong[1]) saved(wish_save(g_data, &g_now, &g_then));
        return;
    case ID_SEARCH: if (code == EN_CHANGE) { fill_free(); show_free(); } return;
    case ID_UNLOCK: for (int i = 0; i < g_data->plants; i++) if (is_free(i)) g_then.plant[i] = true; changed(); return;
    case ID_FREE: {
        int i = plant_grid_clicked(item(PREMIUM, ID_FREE));
        if (i >= 0 && i < g_shown_count) { g_then.plant[g_shown[i]] = !g_then.plant[g_shown[i]]; changed(); }
        return;
    }
    default: break;
    }
    int which = (id - ID_MONEY) / 10, part = (id - ID_MONEY) % 10;
    if (id < ID_MONEY || which > 1) return;
    if (part >= 2 && part < 5) add_amount(which, money[which].more[part - 2]);
    if (part) return;
    if (code == EN_CHANGE && !g_filling) type_amount(which);
    if (code == EN_KILLFOCUS) PostMessageW(g_self, WM_APP, 0, 0);   /* its commas come back when the keyboard is really gone */
    if (code == EN_SETFOCUS && !g_wrong[which]) {                   /* without commas a number can be changed anywhere */
        wchar_t text[32];
        swprintf(text, 32, L"%lld", *amount(&g_then, which));
        g_filling = true;
        SetWindowTextW(item(MONEY, id), text);
        g_filling = false;
    }
}

static LRESULT CALLBACK cheats_proc(HWND h, UINT message, WPARAM wp, LPARAM lp)
{
    switch (message) {
    case WM_CREATE: g_self = h; build(); show_all(); EnableWindow(GetDlgItem(h, ID_UNDO), waiting()); return 0;
    case WM_COMMAND: command(LOWORD(wp), HIWORD(wp)); return 0;
    case WM_APP: show_money(); return 0;
    case WM_HSCROLL:
        if ((HWND)lp == item(WORLDS, ID_LEVEL)) {
            int level = (int)SendMessageW((HWND)lp, TBM_GETPOS, 0, 0);
            if (level != g_then.level[g_world]) { progress_set_world(g_data, &g_then, g_world, level); changed(); }
        }
        return 0;
    case WM_NOTIFY: {
        const NMHDR *n = (const NMHDR *)lp;
        if (n->idFrom == ID_TABS && n->code == TCN_SELCHANGE) {
            int page = (int)SendMessageW(n->hwndFrom, TCM_GETCURSEL, 0, 0);
            for (int i = 0; i < PAGES; i++) ShowWindow(g_page[i], i == page ? SW_SHOW : SW_HIDE);
        } else if (n->idFrom == ID_LIST && n->code == LVN_ITEMCHANGED) {
            const NMLISTVIEW *v = (const NMLISTVIEW *)lp;
            if ((v->uNewState & LVIS_SELECTED) && v->iItem != g_world) { g_world = v->iItem; show_worlds(); }
        }
        return 0;
    }
    case WM_MOUSEWHEEL: {   /* the wheel belongs to the plants, wherever the keyboard is */
        HWND grid = IsWindowVisible(g_page[PREMIUM]) ? item(PREMIUM, ID_FREE) : IsWindowVisible(g_page[WORLDS]) ? item(WORLDS, ID_PLANTS) : NULL;
        if (grid) SendMessageW(grid, message, wp, lp);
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

void cheats_open(HWND owner)
{
    static bool registered;
    if (!registered) { launcher_register(L"GardendlessCheats", cheats_proc); plant_grid_register(); registered = true; }
    g_data = data_load();
    if (!g_data || !save_load(g_data, &g_now, &g_then)) {
        tell_play_first(owner);
        data_free(g_data);
        g_data = NULL;
        return;
    }
    DWORD size;
    BYTE *png = data_pictures(g_data, &size);
    plant_grid_pictures(png, size);
    free(png);
    g_world = 0;
    g_wrong[0] = g_wrong[1] = false;
    launcher_modal(owner, L"GardendlessCheats", L"Cheats - " LAUNCHER_NAME, WIDTH, HEIGHT, ID_TABS);
    data_free(g_data);
    g_data = NULL;
}

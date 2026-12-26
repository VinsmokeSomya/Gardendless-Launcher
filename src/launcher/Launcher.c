/* SPDX-License-Identifier: Apache-2.0 */
/* The start screen: the logo on black, Play, Options and Quit. It hides while the game runs and ends with it. */
#include "Launcher.h"
#include "../game/FindGame.h"
#include "../game/Json.h"
#include "../game/SaveFile.h"
#include "../game/StartGame.h"
#include <commctrl.h>
#include <dwmapi.h>
#include <math.h>
#include <stdlib.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <stdio.h>
#include <wincodec.h>
#include <windowsx.h>

enum { WIDTH = 800, HEIGHT = 450, WM_GAME = WM_APP + 1 };   /* at 96 dpi, as all sizes here */
enum { ID_FIRST = 100, ID_PLAY = 100, ID_DOWNLOAD, ID_CHOOSE, ID_OPTIONS, ID_QUIT, ID_LAST = ID_QUIT, ID_SHOW = 120 };

settings g_settings;
wchar_t g_game[MAX_PATH], g_version[24];

static HWND g_window;
static HBITMAP g_picture;        /* the whole background at the window's size */
static HFONT g_menu_font, g_small_font;
static HWND g_hot;               /* the button under the mouse */
static bool g_playing;
static wchar_t g_note[200], g_line[96];

int launcher_scale(HWND h, int v) { return MulDiv(v, (int)GetDpiForWindow(h), 96); }
static int S(int v) { return launcher_scale(g_window, v); }

HFONT launcher_font(HWND h, int size, int weight)
{
    return CreateFontW(-launcher_scale(h, size), 0, 0, 0, weight, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
}

/* ------------------------------------------------------------------- the picture */

/* The logo from our own resources, `width` pixels wide, as premultiplied BGRA. */
static BYTE *load_logo(int width, int *height)
{
    HRSRC found = FindResourceW(NULL, MAKEINTRESOURCEW(IDR_LOGO), RT_RCDATA);
    IWICImagingFactory *factory = NULL;
    IWICStream *stream = NULL;
    IWICBitmapDecoder *decoder = NULL;
    IWICBitmapFrameDecode *frame = NULL;
    IWICFormatConverter *converter = NULL;
    IWICBitmapScaler *scaler = NULL;
    BYTE *pixels = NULL;
    UINT w, h;
    if (found && SUCCEEDED(CoCreateInstance(&CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER, &IID_IWICImagingFactory, (void **)&factory)) &&
        SUCCEEDED(factory->lpVtbl->CreateStream(factory, &stream)) &&
        SUCCEEDED(stream->lpVtbl->InitializeFromMemory(stream, LockResource(LoadResource(NULL, found)), SizeofResource(NULL, found))) &&
        SUCCEEDED(factory->lpVtbl->CreateDecoderFromStream(factory, (IStream *)stream, NULL, WICDecodeMetadataCacheOnDemand, &decoder)) &&
        SUCCEEDED(decoder->lpVtbl->GetFrame(decoder, 0, &frame)) && SUCCEEDED(frame->lpVtbl->GetSize(frame, &w, &h)) && w &&
        SUCCEEDED(factory->lpVtbl->CreateFormatConverter(factory, &converter)) &&
        SUCCEEDED(converter->lpVtbl->Initialize(converter, (IWICBitmapSource *)frame, &GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, NULL, 0, WICBitmapPaletteTypeCustom)) &&
        SUCCEEDED(factory->lpVtbl->CreateBitmapScaler(factory, &scaler))) {
        *height = MulDiv((int)h, width, (int)w);
        UINT stride = (UINT)width * 4;
        pixels = malloc((size_t)stride * (size_t)*height);
        if (pixels && (FAILED(scaler->lpVtbl->Initialize(scaler, (IWICBitmapSource *)converter, (UINT)width, (UINT)*height, WICBitmapInterpolationModeFant)) ||
                       FAILED(scaler->lpVtbl->CopyPixels(scaler, NULL, stride, stride * (UINT)*height, pixels)))) { free(pixels); pixels = NULL; }
    }
    if (scaler) scaler->lpVtbl->Release(scaler);
    if (converter) converter->lpVtbl->Release(converter);
    if (frame) frame->lpVtbl->Release(frame);
    if (decoder) decoder->lpVtbl->Release(decoder);
    if (stream) stream->lpVtbl->Release(stream);
    if (factory) factory->lpVtbl->Release(factory);
    return pixels;
}

/* Black, a warm light behind the logo, and the logo in the middle. With a line of text above the menu it moves up a little. */
static void make_picture(void)
{
    int w = S(WIDTH), h = S(HEIGHT), high = 0, wide = S(*g_note ? 590 : 660);
    BITMAPINFO info = { .bmiHeader = { .biSize = sizeof info.bmiHeader, .biWidth = w, .biHeight = -h, .biPlanes = 1, .biBitCount = 32 } };
    BYTE *out;
    if (g_picture) DeleteObject(g_picture);
    g_picture = CreateDIBSection(NULL, &info, DIB_RGB_COLORS, (void **)&out, NULL, 0);
    if (!g_picture) return;
    static const double stop[3] = { 0, .52, 1 }, tint[3][3] = { { 0, 0x30, 0x6a }, { 3, 0x14, 0x2a }, { 1, 3, 5 } };   /* blue, green, red */
    double middle = h * (*g_note ? .38 : .47), far_x = S(380), far_y = S(200);
    unsigned noise = 1;
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        double dx = (x - w / 2.) / far_x, dy = (y - middle) / far_y, d = sqrt(dx * dx + dy * dy);
        if (d > 1) d = 1;
        int k = d > stop[1];
        double part = (d - stop[k]) / (stop[k + 1] - stop[k]);
        noise = noise * 1664525u + 1013904223u;
        double grain = (noise >> 24) / 256.;   /* less than one step of color: without it the dark light shows rings */
        BYTE *p = out + ((size_t)y * (size_t)w + (size_t)x) * 4;
        for (int c = 0; c < 3; c++) p[c] = (BYTE)(tint[k][c] + (tint[k + 1][c] - tint[k][c]) * part + grain);
    }
    BYTE *logo = load_logo(wide, &high);
    int left = (w - wide) / 2, top = (int)middle - high / 2;
    for (int y = 0; logo && y < high; y++) for (int x = 0; x < wide; x++) {
        if (y + top < 0 || y + top >= h) continue;
        const BYTE *from = logo + ((size_t)y * (size_t)wide + (size_t)x) * 4;
        BYTE *p = out + ((size_t)(y + top) * (size_t)w + (size_t)(x + left)) * 4;
        for (int c = 0; c < 3; c++) p[c] = (BYTE)min(255, from[c] + p[c] * (255 - from[3]) / 255);
    }
    free(logo);
}

static void paint_background(HDC dc, const RECT *r, int x, int y)
{
    HDC from = CreateCompatibleDC(dc);
    HGDIOBJ old = SelectObject(from, g_picture);
    BitBlt(dc, r->left, r->top, r->right - r->left, r->bottom - r->top, from, x, y, SRCCOPY);
    SelectObject(from, old);
    DeleteDC(from);
}

static void paint(HDC dc)
{
    RECT all = { 0, 0, S(WIDTH), S(HEIGHT) };
    paint_background(dc, &all, 0, 0);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, RGB(235, 235, 235));
    HGDIOBJ old = SelectObject(dc, g_small_font);
    RECT r = { S(28), S(276), S(WIDTH - 28), S(312) };
    DrawTextW(dc, g_note, -1, &r, DT_LEFT | DT_BOTTOM | DT_SINGLELINE | DT_NOPREFIX);
    r = (RECT){ S(300), S(418), S(WIDTH - 14), S(438) };
    DrawTextW(dc, g_line, -1, &r, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    SelectObject(dc, old);
}

/* ----------------------------------------------------------------- the menu */

static void draw_button(const DRAWITEMSTRUCT *d)
{
    RECT r = d->rcItem, place;
    wchar_t text[96];
    bool off = d->itemState & ODS_DISABLED, keys = !(d->itemState & ODS_NOACCEL);
    GetWindowRect(d->hwndItem, &place);
    MapWindowPoints(NULL, g_window, (POINT *)&place, 2);
    paint_background(d->hDC, &r, place.left, place.top);
    GetWindowTextW(d->hwndItem, text, 96);
    SetBkMode(d->hDC, TRANSPARENT);
    SetTextColor(d->hDC, off ? RGB(130, 125, 120) : d->hwndItem == g_hot && d->CtlID != ID_SHOW ? RGB(255, 179, 71) : RGB(255, 255, 255));
    HGDIOBJ old = SelectObject(d->hDC, d->CtlID == ID_SHOW ? g_small_font : g_menu_font);
    if (d->CtlID == ID_SHOW) {
        int size = S(13), top = (r.bottom - size) / 2;
        RECT box = { S(3), top, S(3) + size, top + size };
        HBRUSH fill = CreateSolidBrush(g_settings.show_launcher ? RGB(255, 167, 38) : RGB(30, 24, 18));
        HPEN line = CreatePen(PS_SOLID, 1, RGB(255, 167, 38)), tick = CreatePen(PS_SOLID, max(1, S(2)), RGB(40, 24, 0));
        HGDIOBJ old_brush = SelectObject(d->hDC, fill), old_pen = SelectObject(d->hDC, line);
        RoundRect(d->hDC, box.left, box.top, box.right, box.bottom, S(3), S(3));
        if (g_settings.show_launcher) {
            SelectObject(d->hDC, tick);
            MoveToEx(d->hDC, box.left + size * 3 / 13, box.top + size * 6 / 13, NULL);
            LineTo(d->hDC, box.left + size * 5 / 13, box.top + size * 9 / 13);
            LineTo(d->hDC, box.left + size * 10 / 13, box.top + size * 3 / 13);
        }
        SelectObject(d->hDC, old_brush);
        SelectObject(d->hDC, old_pen);
        DeleteObject(fill);
        DeleteObject(line);
        DeleteObject(tick);
        r.left = box.right + S(6);
    } else r.left += S(3);
    DrawTextW(d->hDC, text, -1, &r, DT_LEFT | DT_VCENTER | DT_SINGLELINE | (keys ? 0 : DT_HIDEPREFIX));
    SelectObject(d->hDC, old);
    if ((d->itemState & ODS_FOCUS) && !(d->itemState & ODS_NOFOCUSRECT)) {
        HBRUSH mark = CreateSolidBrush(RGB(255, 179, 71));
        RECT all = d->rcItem;
        FrameRect(d->hDC, &all, mark);
        DeleteObject(mark);
    }
}

static LRESULT CALLBACK button_proc(HWND h, UINT message, WPARAM wp, LPARAM lp, UINT_PTR id, DWORD_PTR data)
{
    (void)id;
    (void)data;
    if (message == WM_MOUSEMOVE && g_hot != h) {
        HWND before = g_hot;
        g_hot = h;
        if (before) InvalidateRect(before, NULL, FALSE);
        InvalidateRect(h, NULL, FALSE);
        TRACKMOUSEEVENT track = { .cbSize = sizeof track, .dwFlags = TME_LEAVE, .hwndTrack = h };
        TrackMouseEvent(&track);
    } else if (message == WM_MOUSELEAVE && g_hot == h) {
        g_hot = NULL;
        InvalidateRect(h, NULL, FALSE);
    } else if (message == WM_SETCURSOR) {
        SetCursor(LoadCursorW(NULL, IDC_HAND));
        return TRUE;
    }
    return DefSubclassProc(h, message, wp, lp);
}

static HWND add_button(const wchar_t *text, int id)
{
    HWND h = CreateWindowExW(0, L"BUTTON", text, WS_CHILD | WS_TABSTOP | BS_OWNERDRAW, 0, 0, 10, 10, g_window, (HMENU)(INT_PTR)id, GetModuleHandleW(NULL), NULL);
    SetWindowSubclass(h, button_proc, 1, 0);
    return h;
}

/* Puts the buttons that belong to the moment at the lower left, the last one always at the same place. */
static void place_buttons(void)
{
    bool have = *g_game != 0;
    int shown[ID_LAST - ID_FIRST + 1], n = 0;
    for (int id = ID_FIRST; id <= ID_LAST; id++) {
        bool here = id == ID_PLAY ? have : id == ID_CHOOSE ? !have : id != ID_DOWNLOAD;   /* the download comes with step 4 of Plan.md */
        if (here) shown[n++] = id;
        else ShowWindow(GetDlgItem(g_window, id), SW_HIDE);
    }
    HDC dc = GetDC(g_window);
    HGDIOBJ old = SelectObject(dc, g_menu_font);
    for (int i = 0; i < n; i++) {
        HWND h = GetDlgItem(g_window, shown[i]);
        wchar_t text[96];
        RECT r = { 0 };
        GetWindowTextW(h, text, 96);
        DrawTextW(dc, text, -1, &r, DT_CALCRECT | DT_SINGLELINE);
        SetWindowPos(h, HWND_BOTTOM, S(25), S(HEIGHT - 26 - 24 * (n - i)), r.right + S(8), S(24), SWP_SHOWWINDOW | SWP_NOACTIVATE);
        InvalidateRect(h, NULL, FALSE);
    }
    HWND show = GetDlgItem(g_window, ID_SHOW);
    wchar_t text[96];
    RECT r = { 0 };
    GetWindowTextW(show, text, 96);
    SelectObject(dc, g_small_font);
    DrawTextW(dc, text, -1, &r, DT_CALCRECT | DT_SINGLELINE);
    int width = r.right + S(26);
    SetWindowPos(show, HWND_BOTTOM, S(WIDTH - 13) - width, S(394), width, S(21), SWP_SHOWWINDOW | SWP_NOACTIVATE);
    SelectObject(dc, old);
    ReleaseDC(g_window, dc);
}

/* ----------------------------------------------------------------- the game */

void launcher_game_text(const wchar_t *program, const wchar_t *version, wchar_t *text, int size)
{
    if (!*program) swprintf(text, (size_t)size, L"No Game Yet");
    else swprintf(text, (size_t)size, L"%ls, %ls with This Launcher", *version ? version : L"Unknown Version", wcscmp(version, GAME_TESTED) ? L"Not Tested" : L"Tested");
}

void launcher_refresh(void)
{
    *g_game = *g_version = 0;
    if (find_game(g_settings.game, g_game)) game_version(g_game, g_version);
    log_line(*g_game ? L"the game: %ls, version %ls" : L"the game was not found", g_game, g_version);
    if (!g_window) return;
    if (!*g_game) {
        wcscpy(g_note, L"Gardendless Was Not Found on This PC. Install It, or Show Where It Is.");
        swprintf(g_line, 96, L"Launcher " LAUNCHER_VERSION L" \u00b7 No Game Yet");
    } else {
        *g_note = 0;
        swprintf(g_line, 96, L"Launcher " LAUNCHER_VERSION L" \u00b7 Gardendless %ls%ls", *g_version ? g_version : L"?", wcscmp(g_version, GAME_TESTED) ? L" (Not Tested)" : L"");
    }
    make_picture();
    place_buttons();
    InvalidateRect(g_window, NULL, FALSE);
}

static void tell(HWND owner, const wchar_t *title, const wchar_t *text, PCWSTR icon)
{
    TASKDIALOGCONFIG c = { .cbSize = sizeof c, .hwndParent = owner, .dwFlags = TDF_POSITION_RELATIVE_TO_WINDOW | TDF_ALLOW_DIALOG_CANCELLATION,
        .pszWindowTitle = LAUNCHER_NAME, .pszMainInstruction = title, .pszContent = text, .pszMainIcon = icon, .dwCommonButtons = TDCBF_OK_BUTTON };
    TaskDialogIndirect(&c, NULL, NULL, NULL);
}
void launcher_tell(HWND owner, const wchar_t *title, const wchar_t *text) { tell(owner, title, text, TD_INFORMATION_ICON); }

/* ------------------------------------------------------- windows above this one */

static LRESULT CALLBACK page_proc(HWND h, UINT message, WPARAM wp, LPARAM lp)
{
    if (message == WM_COMMAND || message == WM_HSCROLL || message == WM_NOTIFY || message == WM_MOUSEWHEEL) return SendMessageW(GetParent(h), message, wp, lp);
    if (message == WM_CTLCOLORSTATIC) { SetBkMode((HDC)wp, TRANSPARENT); return (LRESULT)GetSysColorBrush(COLOR_WINDOW); }
    return DefWindowProcW(h, message, wp, lp);
}

static void register_class(const wchar_t *kind, WNDPROC proc, int color)
{
    WNDCLASSEXW c = { .cbSize = sizeof c, .lpfnWndProc = proc, .hInstance = GetModuleHandleW(NULL), .hCursor = LoadCursorW(NULL, IDC_ARROW), .hbrBackground = (HBRUSH)(INT_PTR)(color + 1),
        .lpszClassName = kind, .hIcon = LoadIconW(GetModuleHandleW(NULL), MAKEINTRESOURCEW(IDI_LAUNCHER)) };
    RegisterClassExW(&c);
}
void launcher_register(const wchar_t *kind, WNDPROC proc) { register_class(kind, proc, COLOR_BTNFACE); }

HWND launcher_page(HWND parent, int x, int y, int w, int h, bool visible)
{
    static bool registered;
    if (!registered) { register_class(L"GardendlessPage", page_proc, COLOR_WINDOW); registered = true; }
    HWND page = CreateWindowExW(WS_EX_CONTROLPARENT, L"GardendlessPage", L"", WS_CHILD | WS_CLIPCHILDREN | (visible ? WS_VISIBLE : 0), x, y, w, h, parent, NULL, GetModuleHandleW(NULL), NULL);
    SetWindowPos(page, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    return page;
}

void launcher_modal(HWND owner, const wchar_t *kind, const wchar_t *title, int width, int height, int focus)
{
    RECT o, r = { 0, 0, launcher_scale(owner, width), launcher_scale(owner, height) };
    AdjustWindowRectExForDpi(&r, WS_CAPTION | WS_SYSMENU, FALSE, 0, GetDpiForWindow(owner));
    GetWindowRect(owner, &o);
    MONITORINFO screen = { .cbSize = sizeof screen };
    GetMonitorInfoW(MonitorFromWindow(owner, MONITOR_DEFAULTTONEAREST), &screen);
    int w = r.right - r.left, h = r.bottom - r.top;
    int x = max(screen.rcWork.left, min((o.left + o.right - w) / 2, screen.rcWork.right - w)), y = max(screen.rcWork.top, min((o.top + o.bottom - h) / 2, screen.rcWork.bottom - h));
    HWND window = CreateWindowExW(0, kind, title, WS_CAPTION | WS_SYSMENU | WS_POPUP | WS_CLIPCHILDREN, x, y, w, h, owner, NULL, GetModuleHandleW(NULL), NULL);
    if (!window) return;
    EnableWindow(owner, FALSE);
    ShowWindow(window, SW_SHOW);
    SetFocus(GetDlgItem(window, focus));
    MSG m;
    while (IsWindow(window) && GetMessageW(&m, NULL, 0, 0) > 0) {
        if (IsDialogMessageW(window, &m)) continue;
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
    EnableWindow(owner, TRUE);
}

void launcher_close_modal(HWND h)
{
    HWND owner = GetWindow(h, GW_OWNER);
    EnableWindow(owner, TRUE);   /* before this window goes, or another program gets the keyboard */
    SetActiveWindow(owner);
    DestroyWindow(h);
}

/* ------------------------------------------------------------- finding the game */

bool launcher_choose_game(HWND owner, wchar_t program[MAX_PATH])
{
    IFileOpenDialog *dialog;
    IShellItem *item = NULL;
    PWSTR folder = NULL;
    bool found = false;
    if (FAILED(CoCreateInstance(&CLSID_FileOpenDialog, NULL, CLSCTX_INPROC_SERVER, &IID_IFileOpenDialog, (void **)&dialog))) return false;
    dialog->lpVtbl->SetOptions(dialog, FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST);
    dialog->lpVtbl->SetTitle(dialog, L"Choose the Folder with PvZ2_GE.exe");
    if (SUCCEEDED(dialog->lpVtbl->Show(dialog, owner)) && SUCCEEDED(dialog->lpVtbl->GetResult(dialog, &item)) &&
        SUCCEEDED(item->lpVtbl->GetDisplayName(item, SIGDN_FILESYSPATH, &folder))) {
        found = swprintf(program, MAX_PATH, L"%ls\\" GAME_PROGRAM, folder) > 0 && is_game(program);
        if (!found) tell(owner, L"The Game Is Not in This Folder", L"Choose the Folder Where Gardendless Is Installed. It Has PvZ2_GE.exe in It.", TD_INFORMATION_ICON);
    }
    CoTaskMemFree(folder);
    if (item) item->lpVtbl->Release(item);
    dialog->lpVtbl->Release(dialog);
    return found;
}

/* A script from our own resources. */
static void add_script(text_buffer *to, int id)
{
    HRSRC found = FindResourceW(NULL, MAKEINTRESOURCEW(id), RT_RCDATA);
    if (found) text_add(to, LockResource(LoadResource(NULL, found)), SizeofResource(NULL, found));
    text_add(to, "\n", 1);
}

static void hear(const char *message, size_t length) { save_hear(message, length, g_version); }

static void play(void)
{
    if (g_playing) return;
    if (!is_game(g_game)) { launcher_refresh(); if (!*g_game) return; }
    if (game_runs(g_game)) {
        ShowWindow(g_window, SW_SHOW);
        launcher_tell(g_window, L"The Game Is Already Open", L"Close It First. Then Press Play, So That It Starts with Our Look and Your Cheats.");
        return;
    }
    text_buffer script = { 0 };
    save_script_head(&script, g_version);
    add_script(&script, IDR_SAVE);
    if (g_settings.look) add_script(&script, IDR_LOOK);
    g_playing = !script.failed && start_game(g_game, script.data, hear, g_window, WM_GAME);
    text_free(&script);
    if (g_playing) { SetWindowTextW(GetDlgItem(g_window, ID_PLAY), L"Starting..."); place_buttons(); }
    EnableWindow(GetDlgItem(g_window, ID_PLAY), !g_playing);
}

static void on_game(int what, DWORD code)
{
    if (what == GAME_SHOWN) { ShowWindow(g_window, SW_HIDE); return; }
    if (what == GAME_ENDED) { DestroyWindow(g_window); return; }
    g_playing = false;
    SetWindowTextW(GetDlgItem(g_window, ID_PLAY), L"&Play");
    EnableWindow(GetDlgItem(g_window, ID_PLAY), TRUE);
    place_buttons();
    ShowWindow(g_window, SW_SHOW);
    wchar_t text[200];
    swprintf(text, 200, L"It Ended by Itself, Twice. Start It Once with Its Own Icon to See Whether It Works Alone.\n\nCode %#lx", code);
    tell(g_window, L"The Game Could Not Be Started", text, TD_ERROR_ICON);
}

/* --------------------------------------------------------------- the window */

static void command(int id)
{
    switch (id) {
    case ID_PLAY: play(); break;
    case ID_CHOOSE: if (launcher_choose_game(g_window, g_settings.game)) { settings_save(&g_settings); launcher_refresh(); } break;
    case ID_OPTIONS: options_open(g_window); break;
    case ID_SHOW:
        g_settings.show_launcher = !g_settings.show_launcher;
        settings_save(&g_settings);
        InvalidateRect(GetDlgItem(g_window, ID_SHOW), NULL, FALSE);
        wcscpy(g_note, g_settings.show_launcher || !*g_game ? L"" : L"From Now On the Game Starts at Once. Hold Shift While Starting to See the Launcher Again.");
        if (!*g_game) launcher_refresh();
        else { make_picture(); place_buttons(); InvalidateRect(g_window, NULL, FALSE); }
        break;
    case ID_QUIT: case IDCANCEL: if (!g_playing) DestroyWindow(g_window); break;
    default: break;
    }
}

static void make_fonts(void)
{
    if (g_menu_font) { DeleteObject(g_menu_font); DeleteObject(g_small_font); }
    g_menu_font = launcher_font(g_window, 15, FW_NORMAL);
    g_small_font = launcher_font(g_window, 12, FW_NORMAL);
}

static LRESULT CALLBACK window_proc(HWND h, UINT message, WPARAM wp, LPARAM lp)
{
    switch (message) {
    case WM_CREATE:
        g_window = h;
        make_fonts();
        add_button(L"&Play", ID_PLAY);
        add_button(L"&Download the Game (1.2 GB)", ID_DOWNLOAD);
        add_button(L"&Choose the Folder...", ID_CHOOSE);
        add_button(L"&Options", ID_OPTIONS);
        add_button(L"&Quit", ID_QUIT);
        add_button(L"&Show Launcher on Startup", ID_SHOW);
        return 0;
    case WM_GAME: on_game((int)wp, (DWORD)lp); return 0;
    case WM_COMMAND: if (HIWORD(wp) == BN_CLICKED) command(LOWORD(wp)); return 0;
    case WM_DRAWITEM: draw_button((const DRAWITEMSTRUCT *)lp); return TRUE;
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: {
        PAINTSTRUCT p;
        HDC dc = BeginPaint(h, &p);
        paint(dc);
        EndPaint(h, &p);
        return 0;
    }
    case WM_NCHITTEST: {   /* it has no title bar, so it is moved by its picture */
        LRESULT hit = DefWindowProcW(h, message, wp, lp);
        return hit == HTCLIENT ? HTCAPTION : hit;
    }
    case WM_NCLBUTTONDBLCLK: return 0;
    case WM_DPICHANGED: {
        const RECT *r = (const RECT *)lp;
        make_fonts();
        SetWindowPos(h, NULL, r->left, r->top, S(WIDTH), S(HEIGHT), SWP_NOZORDER | SWP_NOACTIVATE);
        make_picture();
        place_buttons();
        InvalidateRect(h, NULL, FALSE);
        return 0;
    }
    case WM_CLOSE: command(ID_QUIT); return 0;
    case WM_DESTROY: PostQuitMessage(0); return 0;
    default: return DefWindowProcW(h, message, wp, lp);
    }
}

int WINAPI wWinMain(HINSTANCE self, HINSTANCE before, PWSTR line, int show)
{
    (void)before;
    /* A second start shows the first launcher, or the game that it started. The tests' launchers do not get in the way of the player's. */
    wchar_t name[MAX_PATH + 32], *c;
    swprintf(name, MAX_PATH + 32, L"GardendlessLauncher:%ls", settings_folder());
    for (c = name; *c; c++) if (*c == L'\\') *c = L'/';
    HANDLE once = CreateMutexW(NULL, FALSE, name);
    if (once && GetLastError() == ERROR_ALREADY_EXISTS) {
        HWND first = FindWindowW(L"GardendlessLauncher", NULL);
        if (!first || !IsWindowVisible(first)) first = FindWindowW(L"Chrome_WidgetWin_1", L"PvZ2: Gardendless");
        if (first && IsIconic(first)) ShowWindow(first, SW_RESTORE);
        if (first) SetForegroundWindow(first);
        return 0;
    }
    settings_load(&g_settings);
    log_line(LAUNCHER_NAME L" " LAUNCHER_VERSION);
    if (FAILED(CoInitializeEx(NULL, COINIT_APARTMENTTHREADED))) return 1;
    INITCOMMONCONTROLSEX common = { sizeof common, ICC_STANDARD_CLASSES | ICC_TAB_CLASSES };
    InitCommonControlsEx(&common);

    WNDCLASSEXW type = { .cbSize = sizeof type, .style = CS_DBLCLKS, .lpfnWndProc = window_proc, .hInstance = self, .hCursor = LoadCursorW(NULL, IDC_ARROW),
        .lpszClassName = L"GardendlessLauncher", .hIcon = LoadIconW(self, MAKEINTRESOURCEW(IDI_LAUNCHER)) };
    RegisterClassExW(&type);
    POINT mouse;
    GetCursorPos(&mouse);
    MONITORINFO screen = { .cbSize = sizeof screen };
    GetMonitorInfoW(MonitorFromPoint(mouse, MONITOR_DEFAULTTOPRIMARY), &screen);
    CreateWindowExW(WS_EX_APPWINDOW, L"GardendlessLauncher", LAUNCHER_NAME, WS_POPUP | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN, screen.rcWork.left, screen.rcWork.top, 10, 10,
                    NULL, NULL, self, NULL);
    if (!g_window) return 1;
    int w = S(WIDTH), h = S(HEIGHT);
    SetWindowPos(g_window, NULL, (screen.rcWork.left + screen.rcWork.right - w) / 2, (screen.rcWork.top + screen.rcWork.bottom - h) / 2, w, h, SWP_NOZORDER | SWP_NOACTIVATE);
    DWM_WINDOW_CORNER_PREFERENCE round = DWMWCP_ROUND;
    DwmSetWindowAttribute(g_window, DWMWA_WINDOW_CORNER_PREFERENCE, &round, sizeof round);
    launcher_refresh();

    bool straight = *g_game && !wcsstr(line, L"--launcher") && (!g_settings.show_launcher || wcsstr(line, L"--play")) && !(GetAsyncKeyState(VK_SHIFT) & 0x8000);
    if (straight) play();
    if (!straight || !g_playing) { ShowWindow(g_window, show); SetFocus(GetDlgItem(g_window, *g_game ? ID_PLAY : ID_CHOOSE)); }

    MSG m;
    while (GetMessageW(&m, NULL, 0, 0) > 0) {
        if (IsDialogMessageW(g_window, &m)) continue;
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
    CoUninitialize();
    return 0;
}

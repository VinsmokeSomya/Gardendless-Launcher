/* SPDX-License-Identifier: Apache-2.0 */
/* The start screen: the logo on black, Play, Options and Quit. It gets the game when there is none, hides while the game runs, and ends with it. */
#include "Launcher.h"
#include "Shapes.h"
#include "Toolbox.h"
#include "Updates.h"
#include "../game/FindGame.h"
#include "../game/Json.h"
#include "../game/SaveFile.h"
#include "../game/StartGame.h"
#include <commctrl.h>
#include <dwmapi.h>
#include <math.h>
#include <shellapi.h>
#include <stdlib.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <stdio.h>
#include <wincodec.h>
#include <windowsx.h>

enum { WIDTH = 800, HEIGHT = 450, WM_GAME = WM_APP + 1, WM_DOWNLOAD, WM_SETUP, WM_VERSIONS };   /* at 96 dpi, as all sizes here */
enum { ID_FIRST = 100, ID_PLAY = 100, ID_WAIT, ID_DOWNLOAD, ID_CANCEL, ID_SETUP, ID_CHOOSE, ID_OPTIONS, ID_QUIT, ID_LAST = ID_QUIT, ID_SHOW = 120, ID_UPDATES, TURN_TIMER = 1 };

settings g_settings;
wchar_t g_game[MAX_PATH], g_version[24];

#define OPEN_MUTEX L"GardendlessLauncherIsOpen"   /* our Setup waits until nobody has it any more */

static HWND g_window;
static HBITMAP g_picture;        /* the whole background at the window's size */
static HFONT g_menu_font, g_small_font;
static HWND g_hot;               /* the button under the mouse */
static bool g_playing;
static wchar_t g_note[200], g_right[64], g_line[96];

/* Getting the game: the download, then its own Setup, which the player clicks through. */
static enum { CALM, LOADING, CHECKING, INSTALLING } g_getting;
static download g_wanted;
static bool g_self;                    /* it is the launcher's own Setup */
static bool g_setup_open;              /* the game's Setup runs */
static download g_next;                /* our own update, until the game's download has stopped for it */
static wchar_t g_waits[24];            /* the version of the game whose download the new launcher goes on with */
static long long g_here, g_first;      /* bytes: here now, and when this download went on */
static ULONGLONG g_since;

int launcher_scale(HWND h, int v) { return MulDiv(v, (int)GetDpiForWindow(h), 96); }
static int S(int v) { return launcher_scale(g_window, v); }

const wchar_t *launcher_time(const SYSTEMTIME *t, wchar_t out[16])
{
    swprintf(out, 16, L"%d:%02d %ls", (t->wHour + 11) % 12 + 1, t->wMinute, t->wHour < 12 ? L"AM" : L"PM");
    return out;
}

const wchar_t *launcher_number(long long n, wchar_t out[32])
{
    wchar_t plain[32];
    int length = swprintf(plain, 32, L"%lld", n < 0 ? -n : n), k = 0;
    if (n < 0) out[k++] = L'-';
    for (int i = 0; i < length; i++) {
        if (i && (length - i) % 3 == 0) out[k++] = L',';
        out[k++] = plain[i];
    }
    out[k] = 0;
    return out;
}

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

void launcher_background(HWND child, HDC dc)
{
    RECT place, r;
    GetWindowRect(child, &place);
    MapWindowPoints(NULL, g_window, (POINT *)&place, 2);
    GetClientRect(child, &r);
    paint_background(dc, &r, place.left, place.top);
}

static void paint(HDC dc)
{
    RECT all = { 0, 0, S(WIDTH), S(HEIGHT) };
    paint_background(dc, &all, 0, 0);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, RGB(235, 235, 235));
    HGDIOBJ old = SelectObject(dc, g_small_font);
    RECT r = { S(28), S(270), S(WIDTH - 28), S(298) };
    DrawTextW(dc, g_note, -1, &r, DT_LEFT | DT_BOTTOM | DT_SINGLELINE | DT_NOPREFIX);
    DrawTextW(dc, g_right, -1, &r, DT_RIGHT | DT_BOTTOM | DT_SINGLELINE | DT_NOPREFIX);
    if (g_getting != CALM) {
        int part = g_getting == LOADING && g_wanted.size ? (int)(g_here * 1000 / g_wanted.size) : 1000;
        RECT bar = { S(28), S(303), S(WIDTH - 28), S(308) };
        int high = bar.bottom - bar.top;
        shape_box(dc, &bar, (float)high / 2, 0, RGB(58, 52, 46), RGB(58, 52, 46));
        bar.right = bar.left + max(high, MulDiv(bar.right - bar.left, part, 1000));   /* never narrower than its round ends */
        if (part) shape_box(dc, &bar, (float)high / 2, 0, RGB(255, 167, 38), RGB(255, 167, 38));
    }
    r = (RECT){ S(300), S(418), S(WIDTH - 14), S(438) };
    DrawTextW(dc, g_line, -1, &r, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    SelectObject(dc, old);
}

/* ----------------------------------------------------------------- the menu */

static void draw_button(const DRAWITEMSTRUCT *d)
{
    RECT r = d->rcItem, place;
    wchar_t text[96];
    bool off = d->itemState & ODS_DISABLED;
    GetWindowRect(d->hwndItem, &place);
    MapWindowPoints(NULL, g_window, (POINT *)&place, 2);
    paint_background(d->hDC, &r, place.left, place.top);
    GetWindowTextW(d->hwndItem, text, 96);
    SetBkMode(d->hDC, TRANSPARENT);
    if (d->CtlID == ID_UPDATES) {   /* a circle with an arrow down, and a dot when there is something to read */
        float u = (float)S(100) / 100, x = (float)r.right / 2, y = (float)r.bottom / 2;
        COLORREF color = d->hwndItem == g_hot ? RGB(255, 220, 160) : RGB(255, 194, 103);
        if (updates_asking()) {   /* a loading circle */
            shape_ring(d->hDC, x, y, 8 * u, 1.4f * u, RGB(88, 68, 38));
            shape_arc(d->hDC, x, y, 8 * u, 1.9f * u, (float)(GetTickCount64() % 1000) * .36f, 100, color);
            return;
        }
        shape_ring(d->hDC, x, y, 8 * u, 1.4f * u, color);
        shape_line(d->hDC, x, y - 3.6f * u, x, y + 3.6f * u, 1.4f * u, color);
        shape_line(d->hDC, x - 3 * u, y + .7f * u, x, y + 3.7f * u, 1.4f * u, color);
        shape_line(d->hDC, x + 3 * u, y + .7f * u, x, y + 3.7f * u, 1.4f * u, color);
        if (updates_has_news()) {
            shape_disc(d->hDC, x + 6.6f * u, y - 6.2f * u, 5.2f * u, RGB(4, 3, 2));   /* a small gap between the dot and the circle */
            shape_disc(d->hDC, x + 6.6f * u, y - 6.2f * u, 3.9f * u, RGB(255, 155, 38));
        }
        if ((d->itemState & ODS_FOCUS) && !(d->itemState & ODS_NOFOCUSRECT)) DrawFocusRect(d->hDC, &r);
        return;
    }
    SetTextColor(d->hDC, off ? RGB(130, 125, 120) : d->hwndItem == g_hot && d->CtlID != ID_SHOW ? RGB(255, 179, 71) : RGB(255, 255, 255));
    HGDIOBJ old = SelectObject(d->hDC, d->CtlID == ID_SHOW ? g_small_font : g_menu_font);
    if (d->CtlID == ID_SHOW) {
        int size = S(13), top = (r.bottom - size) / 2;
        RECT box = { S(3), top, S(3) + size, top + size };
        float u = (float)size / 13, x = (float)box.left, y = (float)box.top;
        shape_box(d->hDC, &box, 3 * u, 1.2f * u, g_settings.show_launcher ? RGB(255, 167, 38) : RGB(30, 24, 18), RGB(255, 167, 38));
        if (g_settings.show_launcher) {
            shape_line(d->hDC, x + 3.3f * u, y + 6.8f * u, x + 5.6f * u, y + 9.1f * u, 1.7f * u, RGB(40, 24, 0));
            shape_line(d->hDC, x + 5.6f * u, y + 9.1f * u, x + 9.9f * u, y + 4.1f * u, 1.7f * u, RGB(40, 24, 0));
        }
        r.left = box.right + S(6);
    } else r.left += S(3);
    DrawTextW(d->hDC, text, -1, &r, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_HIDEPREFIX);
    SelectObject(d->hDC, old);
    if ((d->itemState & ODS_FOCUS) && !(d->itemState & ODS_NOFOCUSRECT)) {
        HBRUSH mark = CreateSolidBrush(RGB(255, 179, 71));
        RECT all = d->rcItem;
        FrameRect(d->hDC, &all, mark);
        DeleteObject(mark);
    }
}

/* In one go, or the turning circle flickers. */
static void draw_whole_button(const DRAWITEMSTRUCT *on_screen)
{
    DRAWITEMSTRUCT d = *on_screen;
    HBITMAP memory = CreateCompatibleBitmap(on_screen->hDC, d.rcItem.right, d.rcItem.bottom);
    d.hDC = CreateCompatibleDC(on_screen->hDC);
    HGDIOBJ old = SelectObject(d.hDC, memory);
    draw_button(&d);
    BitBlt(on_screen->hDC, 0, 0, d.rcItem.right, d.rcItem.bottom, d.hDC, 0, 0, SRCCOPY);
    SelectObject(d.hDC, old);
    DeleteObject(memory);
    DeleteDC(d.hDC);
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
    HWND h = CreateWindowExW(0, L"BUTTON", text, WS_CHILD | WS_TABSTOP | WS_CLIPSIBLINGS | BS_OWNERDRAW, 0, 0, 10, 10, g_window, (HMENU)(INT_PTR)id, GetModuleHandleW(NULL), NULL);
    SetWindowSubclass(h, button_proc, 1, 0);
    return h;
}

/* Puts the buttons that belong to the moment at the lower left, the last one always at the same place. */
static void place_buttons(void)
{
    bool have = *g_game != 0, calm = g_getting == CALM;
    SetWindowTextW(GetDlgItem(g_window, ID_WAIT), g_getting == INSTALLING ? L"Waiting for the Setup..." : g_getting == CHECKING ? L"Checking the File..." : L"Getting the Game...");
    SetWindowTextW(GetDlgItem(g_window, ID_DOWNLOAD), download_is_here(&tested_version) ? L"&Install the Game" : L"&Download the Game (1.3 GB)");
    int shown[ID_LAST - ID_FIRST + 1], n = 0;
    for (int id = ID_FIRST; id <= ID_LAST; id++) {
        bool here = id == ID_PLAY ? have && calm : id == ID_DOWNLOAD || id == ID_CHOOSE ? !have && calm : id == ID_WAIT ? !calm :
                    id == ID_CANCEL ? g_getting == LOADING : id == ID_SETUP ? g_getting == INSTALLING : true;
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
    r = (RECT){ 0 };
    DrawTextW(dc, g_line, -1, &r, DT_CALCRECT | DT_SINGLELINE | DT_NOPREFIX);
    SetWindowPos(GetDlgItem(g_window, ID_UPDATES), HWND_BOTTOM, S(WIDTH - 14 - 30) - r.right, S(416), S(26), S(24), SWP_SHOWWINDOW | SWP_NOACTIVATE);
    InvalidateRect(GetDlgItem(g_window, ID_UPDATES), NULL, FALSE);
    SelectObject(dc, old);
    ReleaseDC(g_window, dc);
}

/* A line of text above the menu, or none. */
static void note(const wchar_t *text, const wchar_t *right)
{
    bool had = *g_note;
    wcsncpy(g_note, text, 199);
    wcsncpy(g_right, right, 63);
    if (had != (*g_note != 0)) make_picture();   /* the logo makes room for it */
    InvalidateRect(g_window, NULL, FALSE);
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
        if (g_getting == CALM) note(L"Gardendless Was Not Found on This PC. Get It from Its Makers, or Show Where It Is.", L"");
        swprintf(g_line, 96, L"Launcher " LAUNCHER_VERSION L" \u00b7 No Game Yet");
    } else {
        if (g_getting == CALM) note(L"", L"");
        swprintf(g_line, 96, L"Launcher " LAUNCHER_VERSION L" \u00b7 Gardendless %ls%ls", *g_version ? g_version : L"?", wcscmp(g_version, GAME_TESTED) ? L" (Not Tested)" : L"");
    }
    if (!g_picture) make_picture();
    place_buttons();
    updates_refresh(true);
    InvalidateRect(g_window, NULL, FALSE);
}

static void tell(HWND owner, const wchar_t *title, const wchar_t *text, PCWSTR icon)
{
    TASKDIALOGCONFIG c = { .cbSize = sizeof c, .hwndParent = owner, .dwFlags = TDF_POSITION_RELATIVE_TO_WINDOW | TDF_ALLOW_DIALOG_CANCELLATION,
        .pszWindowTitle = LAUNCHER_NAME, .pszMainInstruction = title, .pszContent = text, .pszMainIcon = icon, .dwCommonButtons = TDCBF_OK_BUTTON };
    TaskDialogIndirect(&c, NULL, NULL, NULL);
}
void launcher_tell(HWND owner, const wchar_t *title, const wchar_t *text) { tell(owner, title, text, TD_INFORMATION_ICON); }

bool launcher_ask(HWND owner, const wchar_t *title, const wchar_t *text, const wchar_t *yes)
{
    TASKDIALOG_BUTTON button = { 100, yes };
    TASKDIALOGCONFIG c = { .cbSize = sizeof c, .hwndParent = owner, .dwFlags = TDF_POSITION_RELATIVE_TO_WINDOW | TDF_ALLOW_DIALOG_CANCELLATION, .pszWindowTitle = LAUNCHER_NAME,
        .pszMainInstruction = title, .pszContent = text, .dwCommonButtons = TDCBF_CANCEL_BUTTON, .cButtons = 1, .pButtons = &button, .nDefaultButton = 100 };
    int answer = 0;
    TaskDialogIndirect(&c, &answer, NULL, NULL);
    return answer == 100;
}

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

void launcher_script(text_buffer *to, int id)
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
    save_script_head(&script, g_version, g_settings.full_screen);
    launcher_script(&script, IDR_SAVE);
    if (g_settings.look) launcher_script(&script, IDR_LOOK);
    g_playing = !script.failed && start_game(g_game, script.data, hear, g_window, WM_GAME);
    text_free(&script);
    if (g_playing) { SetWindowTextW(GetDlgItem(g_window, ID_PLAY), L"Starting..."); place_buttons(); }
    EnableWindow(GetDlgItem(g_window, ID_PLAY), !g_playing);
}

/* ------------------------------------------------------------ getting the game */

static void set_getting(int state) { g_getting = state; place_buttons(); InvalidateRect(g_window, NULL, FALSE); }

static void show_progress(void)
{
    wchar_t left[160], right[64] = L"";
    ULONGLONG time = GetTickCount64() - g_since;
    wchar_t here[32], all[32];
    swprintf(left, 160, g_self ? L"Downloading the Launcher %ls: %ls of %ls MB" : L"Downloading Gardendless %ls: %ls of %ls MB", g_wanted.version, launcher_number(g_here / 1000000, here), launcher_number(g_wanted.size / 1000000, all));
    if (time > 4000 && g_here > g_first) {
        long long minutes = (long long)((double)(g_wanted.size - g_here) / ((double)(g_here - g_first) / (double)time) / 60000 + .5);
        if (minutes < 1) wcscpy(right, L"Less Than a Minute Left");
        else if (minutes < 90) swprintf(right, 64, minutes == 1 ? L"1 Minute Left" : L"%lld Minutes Left", minutes);
        else swprintf(right, 64, L"About %lld Hours Left", (minutes + 30) / 60);
    }
    note(left, right);
}

static DWORD WINAPI wait_for_setup(void *process)
{
    WaitForSingleObject(process, INFINITE);
    CloseHandle(process);
    PostMessageW(g_window, WM_SETUP, 0, 0);
    return 0;
}

static void open_setup(void)
{
    wchar_t path[MAX_PATH + 128];
    if (*g_game && game_runs(g_game)) { launcher_tell(g_window, L"The Game Is Open", L"Close It First. Then Open the Setup Again."); return; }
    download_path(&g_wanted, path);
    SHELLEXECUTEINFOW e = { .cbSize = sizeof e, .fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_NOASYNC, .hwnd = g_window, .lpFile = path, .nShow = SW_SHOWNORMAL };
    wchar_t options[MAX_PATH + 32];
    /* The tests let it run without its questions, into a folder of theirs. */
    if (GetEnvironmentVariableW(L"GARDENDLESS_LAUNCHER_DATA", NULL, 0) && GetEnvironmentVariableW(L"GARDENDLESS_SETUP_OPTIONS", options, MAX_PATH + 32)) e.lpParameters = options;
    if (!ShellExecuteExW(&e) || !e.hProcess) {
        log_line(L"the Setup was not started, error %lu", GetLastError());
        note(L"The Setup Was Not Started. Open It Again When You Are Ready.", L"");
        return;
    }
    note(L"Downloaded and Checked. Now Click Through the Game's Own Setup.", L"");
    HANDLE thread = CreateThread(NULL, 0, wait_for_setup, e.hProcess, 0, NULL);
    g_setup_open = thread != NULL;
    if (thread) CloseHandle(thread);
}

void launcher_get(const download *d)
{
    if (g_playing) return;
    if (g_getting != CALM) { launcher_tell(g_window, L"Something Is Being Downloaded or Installed Already", L"Wait until It Is Finished, or Cancel It First."); return; }
    if (!*d->sha256 || d->size <= 0) {   /* without a checksum we cannot promise that a file is the makers' */
        ShellExecuteW(g_window, NULL, L"https://pvzge.com/en/download/", NULL, NULL, SW_SHOWNORMAL);
        return;
    }
    g_wanted = *d;
    g_self = false;
    *g_waits = 0;
    save_keep();
    if (download_is_here(&g_wanted)) { set_getting(INSTALLING); open_setup(); return; }
    g_here = g_first = 0;
    g_since = 0;
    if (!download_begin(&g_wanted, g_window, WM_DOWNLOAD)) return;
    show_progress();
    set_getting(LOADING);
}

bool launcher_is_installed(void)
{
    wchar_t path[MAX_PATH + 32];
    GetModuleFileNameW(NULL, path, MAX_PATH);
    wcscpy(wcsrchr(path, L'\\'), L"\\unins000.exe");
    return GetFileAttributesW(path) != INVALID_FILE_ATTRIBUTES;
}

void launcher_update_self(const download *d)
{
    if (g_playing || *g_next.version || (g_getting != CALM && g_self)) return;   /* it is on its way already */
    if (toolbox_is_open()) { launcher_tell(g_window, L"Close the Tools First", L"Then Press Update Now Again."); return; }
    if (!launcher_is_installed()) { ShellExecuteW(g_window, NULL, L"https://github.com/VinsmokeSomya/Gardendless-Launcher/releases/latest", NULL, NULL, SW_SHOWNORMAL); return; }
    /* One download at a time: the game's stops for ours. While the question is open, it may have come to its end. */
    if (g_getting == LOADING) {
        if (!launcher_ask(g_window, L"Update the Launcher First?", L"The Download of the Game Waits. The New Launcher Goes On with It Where It Stopped.", L"&Update")) return;
        wcscpy(g_waits, g_wanted.version);
        if (g_getting == LOADING) { g_next = *d; download_cancel(); note(L"The Download of the Game Waits...", L""); return; }
    }
    if (g_getting == CHECKING || g_setup_open) {
        *g_waits = 0;
        launcher_tell(g_window, L"The Game Is Being Installed", L"When That Is Finished, Press Update Now Again.");
        return;
    }
    g_wanted = *d;
    g_self = true;
    g_here = g_first = 0;
    g_since = 0;
    if (!download_begin(&g_wanted, g_window, WM_DOWNLOAD)) return;
    show_progress();
    set_getting(LOADING);
}

/* Our own Setup waits until this launcher is gone, replaces it, and opens the new one. */
static const wchar_t *waits_file(wchar_t path[MAX_PATH + 32]) { swprintf(path, MAX_PATH + 32, L"%ls\\Download Waits.txt", cache_folder()); return path; }

static void replace_self(void)
{
    wchar_t path[MAX_PATH + 128];
    char version[24];
    snprintf(version, sizeof version, "%ls", g_waits);
    if (*g_waits) write_file(waits_file(path), version, strlen(version));
    download_path(&g_wanted, path);
    SHELLEXECUTEINFOW e = { .cbSize = sizeof e, .fMask = SEE_MASK_NOASYNC, .lpFile = path, .lpParameters = L"/SILENT /NORESTART /OPENLAUNCHER", .nShow = SW_SHOWNORMAL };
    if (ShellExecuteExW(&e)) { DestroyWindow(g_window); return; }
    DeleteFileW(waits_file(path));
    set_getting(CALM);
    note(L"The Update Could Not Be Started. Please Try Again.", L"");
}

/* The launcher before this one was updated in the middle of the game's download. */
static void go_on(void)
{
    wchar_t path[MAX_PATH + 32];
    size_t length = 0;
    char *version = read_file(waits_file(path), &length);
    if (!version) return;
    DeleteFileW(path);
    log_line(L"the download of %hs goes on after the update", version);
    wchar_t wanted[24];
    swprintf(wanted, 24, L"%.20hs", version);
    if (!wcscmp(wanted, GAME_TESTED)) { if (wcscmp(g_version, GAME_TESTED)) launcher_get(&tested_version); }
    else note(L"The Download of the Game Waits. It Is behind the Update Icon.", L"");   /* another version than ours: the player chose it there */
    free(version);
}

static void on_download(int what, LPARAM value)
{
    static const wchar_t *const why[] = {
        [STOPPED_BY_PLAYER] = L"The Download Waits. It Goes On Where It Stopped.", [STOPPED_NO_CONNECTION] = L"No Connection. What Is Here Stays. Try Again Later.",
        [STOPPED_NO_ROOM] = L"There Is Not Enough Room on the Disk. The Download Needs %ls MB More, and the Game About 2,000 MB.",
        [STOPPED_DAMAGED] = L"The File Was Damaged on the Way and Is Deleted. Please Try Again.", [STOPPED_NOT_WRITTEN] = L"The File Could Not Be Written to the Disk." };
    if (*g_next.version && (what == DOWNLOAD_READY || what == DOWNLOAD_STOPPED)) {   /* the game's download has made room for our update */
        download own = g_next;
        g_next = (download){ 0 };
        set_getting(CALM);
        note(L"", L"");
        launcher_update_self(&own);
        return;
    }
    if (what == DOWNLOAD_RUNS) {
        if (*g_next.version) return;
        g_here = (long long)value * 1024;
        if (!g_since) { g_since = GetTickCount64(); g_first = g_here; }
        show_progress();
    } else if (what == DOWNLOAD_CHECKS) { note(L"Checking That the File Is the Makers' Own...", L""); set_getting(CHECKING); }
    else if (what == DOWNLOAD_READY && g_self) replace_self();
    else if (what == DOWNLOAD_READY) { set_getting(INSTALLING); open_setup(); }
    else {
        wchar_t text[200], more[32];
        swprintf(text, 200, why[value], launcher_number((g_wanted.size - g_here) / 1000000, more));
        set_getting(CALM);
        note(text, L"");
    }
}

/* The Setup has ended: finished, or closed on the way. */
static void on_setup(void)
{
    wchar_t found[MAX_PATH], version[24] = L"", text[160];
    g_setup_open = false;
    if (g_getting != INSTALLING) return;
    if (find_game(L"", found)) game_version(found, version);
    if (wcscmp(version, g_wanted.version)) { note(L"The Setup Was Closed Before It Was Finished.", L""); return; }
    log_line(L"installed: %ls, version %ls", found, version);
    if (*g_settings.game) { wcscpy(g_settings.game, found); settings_save(&g_settings); }
    download_delete(&g_wanted);   /* more than a gigabyte, and it is not needed any more */
    g_getting = CALM;
    launcher_refresh();
    swprintf(text, 160, L"Gardendless %ls Is Installed. Press Play.", version);
    note(text, L"");
}

void launcher_ask_versions(bool now)
{
    updates_ask();
    versions_ask(now, g_window, WM_VERSIONS);
    SetTimer(g_window, TURN_TIMER, 30, NULL);
}

static void on_versions(bool answered)
{
    updates_refresh(answered);
    InvalidateRect(GetDlgItem(g_window, ID_UPDATES), NULL, FALSE);
    HWND options = FindWindowW(L"GardendlessOptions", NULL);
    DWORD id = 0;
    if (options && GetWindowThreadProcessId(options, &id) && id == GetCurrentProcessId()) PostMessageW(options, OPTIONS_VERSIONS, answered, 0);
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
    if (id != ID_UPDATES) updates_close();
    switch (id) {
    case ID_UPDATES: {
        RECT icon;
        GetWindowRect(GetDlgItem(g_window, ID_UPDATES), &icon);
        MapWindowPoints(NULL, g_window, (POINT *)&icon, 2);
        updates_toggle(g_window, S(WIDTH - 14), icon.top + S(1), (icon.left + icon.right) / 2);
        break;
    }
    case ID_DOWNLOAD: launcher_get(&tested_version); break;
    case ID_CANCEL: download_cancel(); break;
    case ID_SETUP: open_setup(); break;
    case ID_PLAY: play(); break;
    case ID_CHOOSE: if (launcher_choose_game(g_window, g_settings.game)) { settings_save(&g_settings); launcher_refresh(); } break;
    case ID_OPTIONS: options_open(g_window); break;
    case ID_SHOW:
        g_settings.show_launcher = !g_settings.show_launcher;
        settings_save(&g_settings);
        InvalidateRect(GetDlgItem(g_window, ID_SHOW), NULL, FALSE);
        if (*g_game && g_getting == CALM) note(g_settings.show_launcher ? L"" : L"From Now On the Game Starts at Once. Hold Shift While Starting It to See the Launcher Again.", L"");
        break;
    case ID_QUIT: case IDCANCEL: if (!g_playing) { download_cancel(); DestroyWindow(g_window); } break;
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
    case WM_CHANGEUISTATE:
        /* The Alt key asks for a frame and underlined letters, which look like a mistake on the picture. The Tab key asks for the frame only. */
        if (LOWORD(wp) == UIS_CLEAR && (HIWORD(wp) & UISF_HIDEACCEL)) return 0;
        return DefWindowProcW(h, message, wp, lp);
    case WM_TIMER:
        if (!updates_asking()) KillTimer(h, TURN_TIMER);
        InvalidateRect(GetDlgItem(h, ID_UPDATES), NULL, FALSE);
        return 0;
    case WM_CREATE:
        g_window = h;
        make_fonts();
        add_button(L"&Play", ID_PLAY);
        EnableWindow(add_button(L"", ID_WAIT), FALSE);
        add_button(L"", ID_DOWNLOAD);
        add_button(L"&Cancel the Download", ID_CANCEL);
        add_button(L"Open the &Setup Again", ID_SETUP);
        add_button(L"&Choose the Folder...", ID_CHOOSE);
        add_button(L"&Options", ID_OPTIONS);
        add_button(L"&Quit", ID_QUIT);
        add_button(L"Show &Launcher on Startup", ID_SHOW);
        add_button(L"&Updates", ID_UPDATES);
        return 0;
    case WM_GAME: on_game((int)wp, (DWORD)lp); return 0;
    case WM_DOWNLOAD: on_download((int)wp, lp); return 0;
    case WM_SETUP: on_setup(); return 0;
    case WM_VERSIONS: on_versions(wp); return 0;
    case WM_COMMAND: if (HIWORD(wp) == BN_CLICKED) command(LOWORD(wp)); return 0;
    case WM_DRAWITEM: draw_whole_button((const DRAWITEMSTRUCT *)lp); return TRUE;
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: {
        PAINTSTRUCT p;
        HDC to = BeginPaint(h, &p), dc = CreateCompatibleDC(to);   /* drawn in one go: the numbers of a download must not flicker */
        HBITMAP memory = CreateCompatibleBitmap(to, S(WIDTH), S(HEIGHT));
        HGDIOBJ old = SelectObject(dc, memory);
        paint(dc);
        BitBlt(to, 0, 0, S(WIDTH), S(HEIGHT), dc, 0, 0, SRCCOPY);
        SelectObject(dc, old);
        DeleteObject(memory);
        DeleteDC(dc);
        EndPaint(h, &p);
        return 0;
    }
    case WM_NCHITTEST: {   /* it has no title bar, so it is moved by its picture */
        LRESULT hit = DefWindowProcW(h, message, wp, lp);
        return hit == HTCLIENT ? HTCAPTION : hit;
    }
    case WM_NCLBUTTONDOWN: updates_close(); return DefWindowProcW(h, message, wp, lp);
    case WM_NCLBUTTONDBLCLK: return 0;
    case WM_DPICHANGED: {
        updates_close();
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

/* A right click on the launcher's icon in the taskbar or the Start menu: the way back for a player who switched the launcher off. */
static void taskbar_menu(void)
{
    ICustomDestinationList *list = NULL;
    IObjectCollection *tasks = NULL;
    IShellLinkW *link = NULL;
    IPropertyStore *store = NULL;
    IObjectArray *removed = NULL;
    UINT slots;
    static const PROPERTYKEY title_key = { { 0xf29f85e0, 0x4ff9, 0x1068, { 0xab, 0x91, 0x08, 0x00, 0x2b, 0x27, 0xb3, 0xd9 } }, 2 };   /* Windows' PKEY_Title */
    wchar_t program[MAX_PATH];
    if (GetEnvironmentVariableW(L"GARDENDLESS_LAUNCHER_DATA", NULL, 0)) return;   /* the tests leave the player's menu alone */
    GetModuleFileNameW(NULL, program, MAX_PATH);
    if (SUCCEEDED(CoCreateInstance(&CLSID_DestinationList, NULL, CLSCTX_INPROC_SERVER, &IID_ICustomDestinationList, (void **)&list)) &&
        SUCCEEDED(list->lpVtbl->BeginList(list, &slots, &IID_IObjectArray, (void **)&removed)) &&
        SUCCEEDED(CoCreateInstance(&CLSID_EnumerableObjectCollection, NULL, CLSCTX_INPROC_SERVER, &IID_IObjectCollection, (void **)&tasks)) &&
        SUCCEEDED(CoCreateInstance(&CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER, &IID_IShellLinkW, (void **)&link)) &&
        SUCCEEDED(link->lpVtbl->QueryInterface(link, &IID_IPropertyStore, (void **)&store))) {
        PROPVARIANT title = { .vt = VT_LPWSTR, .pwszVal = L"Open the Launcher" };
        link->lpVtbl->SetPath(link, program);
        link->lpVtbl->SetArguments(link, L"--launcher");
        link->lpVtbl->SetIconLocation(link, program, 0);
        store->lpVtbl->SetValue(store, &title_key, &title);
        store->lpVtbl->Commit(store);
        tasks->lpVtbl->AddObject(tasks, (IUnknown *)link);
        if (FAILED(list->lpVtbl->AddUserTasks(list, (IObjectArray *)tasks)) || FAILED(list->lpVtbl->CommitList(list))) log_line(L"the taskbar's menu was not made");
    }
    if (store) store->lpVtbl->Release(store);
    if (link) link->lpVtbl->Release(link);
    if (tasks) tasks->lpVtbl->Release(tasks);
    if (removed) removed->lpVtbl->Release(removed);
    if (list) list->lpVtbl->Release(list);
}

int WINAPI wWinMain(HINSTANCE self, HINSTANCE before, PWSTR line, int show)
{
    (void)before;
    /* The Toolbox is a process of its own: when it is closed, all of its memory is free again, and nothing in it can harm the launcher. */
    INITCOMMONCONTROLSEX common = { sizeof common, ICC_STANDARD_CLASSES | ICC_TAB_CLASSES };
    InitCommonControlsEx(&common);
    if (FAILED(CoInitializeEx(NULL, COINIT_APARTMENTTHREADED))) return 1;
    if (wcsstr(line, L"--toolbox")) { CreateMutexW(NULL, FALSE, OPEN_MUTEX); return toolbox_run(self, line, show); }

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
    CreateMutexW(NULL, FALSE, OPEN_MUTEX);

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
    SendMessageW(g_window, WM_UPDATEUISTATE, MAKEWPARAM(UIS_SET, UISF_HIDEFOCUS | UISF_HIDEACCEL), 0);
    launcher_refresh();
    taskbar_menu();

    bool straight = *g_game && !wcsstr(line, L"--launcher") && (!g_settings.show_launcher || wcsstr(line, L"--play")) && !(GetAsyncKeyState(VK_SHIFT) & 0x8000);
    if (straight) play();
    if (!straight || !g_playing) { launcher_ask_versions(false); ShowWindow(g_window, show); SetFocus(GetDlgItem(g_window, *g_game ? ID_PLAY : ID_DOWNLOAD)); go_on(); }

    MSG m;
    while (GetMessageW(&m, NULL, 0, 0) > 0) {
        if (IsDialogMessageW(g_window, &m)) continue;
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
    if (!g_self) download_delete_own();
    CoUninitialize();
    return 0;
}

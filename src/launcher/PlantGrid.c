/* SPDX-License-Identifier: Apache-2.0 */
#include "PlantGrid.h"
#include "Launcher.h"
#include <stdlib.h>
#include <uxtheme.h>
#include <vssym32.h>
#include <wincodec.h>
#include <windowsx.h>

enum { SHEET_WIDE = 56, SHEET_HIGH = 48, SHEET_ROW = 16 };   /* as Save.js draws it */
enum { CELL_HIGH = 48, GAP = 5, WIDE = 48, HIGH = 41 };      /* at 96 dpi */

typedef struct { grid_plant *plant; int count, columns, scroll, focus, clicked, wheel; bool ticks; HFONT font; } grid;

static HBITMAP g_sheet[2];   /* gray and in color, premultiplied */

static HBITMAP make_bitmap(int w, int h, BYTE **bits)
{
    BITMAPINFO info = { .bmiHeader = { .biSize = sizeof info.bmiHeader, .biWidth = w, .biHeight = -h, .biPlanes = 1, .biBitCount = 32 } };
    return CreateDIBSection(NULL, &info, DIB_RGB_COLORS, (void **)bits, NULL, 0);
}

void plant_grid_pictures(const BYTE *png, DWORD size)
{
    IWICImagingFactory *factory = NULL;
    IWICStream *stream = NULL;
    IWICBitmapDecoder *decoder = NULL;
    IWICBitmapFrameDecode *frame = NULL;
    IWICBitmapSource *source = NULL;
    BYTE *bits[2];
    UINT w, h;
    for (int i = 0; i < 2; i++) { if (g_sheet[i]) DeleteObject(g_sheet[i]); g_sheet[i] = NULL; }
    if (png && SUCCEEDED(CoCreateInstance(&CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER, &IID_IWICImagingFactory, (void **)&factory)) &&
        SUCCEEDED(factory->lpVtbl->CreateStream(factory, &stream)) && SUCCEEDED(stream->lpVtbl->InitializeFromMemory(stream, (BYTE *)png, size)) &&
        SUCCEEDED(factory->lpVtbl->CreateDecoderFromStream(factory, (IStream *)stream, NULL, WICDecodeMetadataCacheOnDemand, &decoder)) &&
        SUCCEEDED(decoder->lpVtbl->GetFrame(decoder, 0, &frame)) && SUCCEEDED(WICConvertBitmapSource(&GUID_WICPixelFormat32bppPBGRA, (IWICBitmapSource *)frame, &source)) &&
        SUCCEEDED(source->lpVtbl->GetSize(source, &w, &h)) && w == SHEET_WIDE * SHEET_ROW && h < 10000 &&
        (g_sheet[0] = make_bitmap((int)w, (int)h, &bits[0])) && (g_sheet[1] = make_bitmap((int)w, (int)h, &bits[1])) &&
        SUCCEEDED(source->lpVtbl->CopyPixels(source, NULL, w * 4, w * h * 4, bits[1]))) {
        for (size_t i = 0; i < (size_t)w * h; i++) {
            const BYTE *from = bits[1] + i * 4;
            BYTE *to = bits[0] + i * 4;
            int light = (from[0] * 29 + from[1] * 150 + from[2] * 77) >> 8;
            to[0] = to[1] = to[2] = (BYTE)(light * 105 / 255);   /* gray, and so pale that nobody takes it for unlocked */
            to[3] = (BYTE)(from[3] * 105 / 255);
        }
    }
    if (source) source->lpVtbl->Release(source);
    if (frame) frame->lpVtbl->Release(frame);
    if (decoder) decoder->lpVtbl->Release(decoder);
    if (stream) stream->lpVtbl->Release(stream);
    if (factory) factory->lpVtbl->Release(factory);
}

static grid *of(HWND h) { return (grid *)GetWindowLongPtrW(h, GWLP_USERDATA); }

static RECT cell(HWND h, const grid *g, int i)
{
    RECT all;
    GetClientRect(h, &all);
    int gap = launcher_scale(h, GAP), high = launcher_scale(h, CELL_HIGH), wide = (all.right - gap * (g->columns - 1)) / g->columns;
    int x = i % g->columns * (wide + gap), y = i / g->columns * (high + gap) - g->scroll;
    return (RECT){ x, y, x + wide, y + high };
}

static void scroll_to(HWND h, grid *g, int to)
{
    RECT all;
    GetClientRect(h, &all);
    int step = launcher_scale(h, CELL_HIGH) + launcher_scale(h, GAP), height = (g->count + g->columns - 1) / g->columns * step;
    to = max(0, min(to, height - (int)all.bottom));
    g->scroll = to;
    SCROLLINFO s = { .cbSize = sizeof s, .fMask = SIF_ALL, .nMax = max(0, height - 1), .nPage = (UINT)all.bottom, .nPos = to };
    SetScrollInfo(h, SB_VERT, &s, TRUE);
    InvalidateRect(h, NULL, FALSE);
}

static void draw_cell(HWND h, const grid *g, HDC dc, int i, HTHEME theme)
{
    const grid_plant *p = &g->plant[i];
    RECT r = cell(h, g, i);
    int x = r.left + launcher_scale(h, 6);
    HBRUSH fill = CreateSolidBrush(p->on ? RGB(242, 250, 236) : RGB(255, 255, 255)), line = CreateSolidBrush(p->on ? RGB(111, 174, 77) : RGB(218, 218, 218));
    FillRect(dc, &r, fill);
    FrameRect(dc, &r, line);
    DeleteObject(fill);
    DeleteObject(line);
    if (g->ticks) {
        SIZE s = { launcher_scale(h, 13), launcher_scale(h, 13) };
        int state = p->on ? CBS_CHECKEDNORMAL : CBS_UNCHECKEDNORMAL;
        if (theme) GetThemePartSize(theme, dc, BP_CHECKBOX, state, NULL, TS_DRAW, &s);
        RECT box = { x, (r.top + r.bottom - s.cy) / 2, x + s.cx, (r.top + r.bottom - s.cy) / 2 + s.cy };
        if (theme) DrawThemeBackground(theme, dc, BP_CHECKBOX, state, &box, NULL);
        else DrawFrameControl(dc, &box, DFC_BUTTON, DFCS_BUTTONCHECK | (p->on ? DFCS_CHECKED : 0));
        x += s.cx + launcher_scale(h, 5);
    }
    int wide = launcher_scale(h, WIDE), high = launcher_scale(h, HIGH);
    if (g_sheet[p->on]) {
        HDC from = CreateCompatibleDC(dc);
        HGDIOBJ old = SelectObject(from, g_sheet[p->on]);
        AlphaBlend(dc, x, (r.top + r.bottom - high) / 2, wide, high, from, p->picture % SHEET_ROW * SHEET_WIDE, p->picture / SHEET_ROW * SHEET_HIGH, SHEET_WIDE, SHEET_HIGH,
                   (BLENDFUNCTION){ AC_SRC_OVER, 0, 255, AC_SRC_ALPHA });
        SelectObject(from, old);
        DeleteDC(from);
    }
    RECT text = { x + wide + launcher_scale(h, 7), r.top, r.right - launcher_scale(h, 4), r.bottom }, size = text;
    int one = DrawTextW(dc, L"X", 1, &size, DT_CALCRECT | DT_SINGLELINE);
    size = text;
    int lines = DrawTextW(dc, p->name, -1, &size, DT_CALCRECT | DT_WORDBREAK | DT_NOPREFIX), total = min(lines, one * 2) + (*p->note ? one : 0);
    text.top = (r.top + r.bottom - total) / 2;
    text.bottom = text.top + min(lines, one * 2);
    SetTextColor(dc, p->on ? RGB(17, 17, 17) : RGB(112, 112, 112));
    DrawTextW(dc, p->name, -1, &text, DT_WORDBREAK | DT_NOPREFIX | DT_END_ELLIPSIS);
    text.top = text.bottom;
    text.bottom = text.top + one;
    SetTextColor(dc, RGB(105, 105, 105));
    DrawTextW(dc, p->note, -1, &text, DT_SINGLELINE | DT_NOPREFIX);
    if (g->ticks && i == g->focus && GetFocus() == h && !(SendMessageW(h, WM_QUERYUISTATE, 0, 0) & UISF_HIDEFOCUS)) { InflateRect(&r, -2, -2); DrawFocusRect(dc, &r); }
}

static void paint(HWND h, const grid *g)
{
    PAINTSTRUCT p;
    RECT all;
    HDC to = BeginPaint(h, &p), dc = CreateCompatibleDC(to);
    GetClientRect(h, &all);
    HBITMAP memory = CreateCompatibleBitmap(to, max(1, all.right), max(1, all.bottom));
    HGDIOBJ old = SelectObject(dc, memory), old_font = SelectObject(dc, g->font);
    HTHEME theme = g->ticks ? OpenThemeData(h, L"Button") : NULL;
    FillRect(dc, &all, GetSysColorBrush(COLOR_WINDOW));
    SetBkMode(dc, TRANSPARENT);
    for (int i = 0; i < g->count; i++) {
        RECT r = cell(h, g, i);
        if (r.bottom > 0 && r.top < all.bottom) draw_cell(h, g, dc, i, theme);
    }
    BitBlt(to, 0, 0, all.right, all.bottom, dc, 0, 0, SRCCOPY);
    if (theme) CloseThemeData(theme);
    SelectObject(dc, old_font);
    SelectObject(dc, old);
    DeleteObject(memory);
    DeleteDC(dc);
    EndPaint(h, &p);
}

static void click(HWND h, grid *g, int i)
{
    if (!g->ticks || i < 0 || i >= g->count) return;
    g->clicked = i;
    SendMessageW(GetParent(h), WM_COMMAND, MAKEWPARAM(GetDlgCtrlID(h), BN_CLICKED), (LPARAM)h);
}

static void show(HWND h, grid *g, int i)
{
    RECT r = cell(h, g, i), all;
    GetClientRect(h, &all);
    g->focus = i;
    if (r.top < 0) scroll_to(h, g, g->scroll + r.top);
    else if (r.bottom > all.bottom) scroll_to(h, g, g->scroll + r.bottom - all.bottom);
    else InvalidateRect(h, NULL, FALSE);
}

static LRESULT CALLBACK proc(HWND h, UINT message, WPARAM wp, LPARAM lp)
{
    grid *g = of(h);
    if (!g && message != WM_NCCREATE) return DefWindowProcW(h, message, wp, lp);
    switch (message) {
    case WM_NCCREATE: SetWindowLongPtrW(h, GWLP_USERDATA, (LONG_PTR)((CREATESTRUCTW *)lp)->lpCreateParams); return TRUE;
    case WM_NCDESTROY: free(g->plant); free(g); SetWindowLongPtrW(h, GWLP_USERDATA, 0); return 0;
    case WM_PAINT: paint(h, g); return 0;
    case WM_ERASEBKGND: return 1;
    case WM_SIZE: scroll_to(h, g, g->scroll); return 0;
    case WM_SETFOCUS: case WM_KILLFOCUS: InvalidateRect(h, NULL, FALSE); return 0;
    case WM_GETDLGCODE: return g->ticks ? DLGC_WANTARROWS : DLGC_STATIC;
    case WM_MOUSEWHEEL:
        g->wheel += GET_WHEEL_DELTA_WPARAM(wp) * launcher_scale(h, CELL_HIGH + GAP);   /* a touchpad sends small parts of a notch */
        scroll_to(h, g, g->scroll - g->wheel / WHEEL_DELTA);
        g->wheel %= WHEEL_DELTA;
        return 0;
    case WM_VSCROLL: {
        SCROLLINFO s = { .cbSize = sizeof s, .fMask = SIF_ALL };
        GetScrollInfo(h, SB_VERT, &s);
        int line = launcher_scale(h, CELL_HIGH + GAP), what = LOWORD(wp);
        scroll_to(h, g, what == SB_LINEUP ? g->scroll - line : what == SB_LINEDOWN ? g->scroll + line : what == SB_PAGEUP ? g->scroll - (int)s.nPage :
                  what == SB_PAGEDOWN ? g->scroll + (int)s.nPage : what == SB_THUMBTRACK ? s.nTrackPos : what == SB_TOP ? 0 : what == SB_BOTTOM ? s.nMax : g->scroll);
        return 0;
    }
    case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK: {
        POINT p = { GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
        if (!g->ticks) return 0;
        SetFocus(h);
        for (int i = 0; i < g->count; i++) { RECT r = cell(h, g, i); if (PtInRect(&r, p)) { g->focus = i; click(h, g, i); break; } }
        return 0;
    }
    case WM_KEYDOWN: {
        int step = wp == VK_LEFT ? -1 : wp == VK_RIGHT ? 1 : wp == VK_UP ? -g->columns : wp == VK_DOWN ? g->columns : 0;
        SendMessageW(h, WM_CHANGEUISTATE, MAKEWPARAM(UIS_CLEAR, UISF_HIDEFOCUS), 0);
        if (step && g->focus + step >= 0 && g->focus + step < g->count) show(h, g, g->focus + step);
        else if (wp == VK_SPACE) click(h, g, g->focus);
        return 0;
    }
    default: return DefWindowProcW(h, message, wp, lp);
    }
}

void plant_grid_register(void)
{
    WNDCLASSEXW c = { .cbSize = sizeof c, .style = CS_DBLCLKS, .lpfnWndProc = proc, .hInstance = GetModuleHandleW(NULL), .hCursor = LoadCursorW(NULL, IDC_ARROW), .lpszClassName = L"GardendlessPlants" };
    RegisterClassExW(&c);
}

HWND plant_grid_create(HWND parent, int x, int y, int w, int h, int id, int columns, bool ticks, HFONT font)
{
    grid *g = calloc(1, sizeof *g);
    if (!g) return NULL;
    g->columns = columns;
    g->ticks = ticks;
    g->font = font;
    g->clicked = -1;
    return CreateWindowExW(0, L"GardendlessPlants", L"", WS_CHILD | WS_VISIBLE | WS_VSCROLL | (ticks ? WS_TABSTOP : 0), x, y, w, h, parent, (HMENU)(INT_PTR)id, GetModuleHandleW(NULL), g);
}

void plant_grid_set(HWND h, const grid_plant *plants, int count)
{
    grid *g = of(h);
    grid_plant *copy = malloc(sizeof *copy * (size_t)max(1, count));
    if (!g || !copy) { free(copy); return; }
    memcpy(copy, plants, sizeof *copy * (size_t)count);
    free(g->plant);
    g->plant = copy;
    if (g->count != count) { g->scroll = 0; g->focus = 0; }
    g->count = count;
    scroll_to(h, g, g->scroll);
}

int plant_grid_clicked(HWND h) { return of(h)->clicked; }

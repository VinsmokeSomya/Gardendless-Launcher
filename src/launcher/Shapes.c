/* SPDX-License-Identifier: Apache-2.0 */
#include "Shapes.h"
#include <math.h>

/* For each pixel we know how far it is from the edge of the shape: inside it is covered, outside it is not, and on the edge in part. */
typedef enum { DISC, RING, LINE, BOX } kind;
typedef struct { kind kind; float a, b, c, d, size, width; } shape;

static float distance(const shape *s, float x, float y)
{
    float dx = x - s->a, dy = y - s->b;
    if (s->kind == DISC) return hypotf(dx, dy) - s->size;
    if (s->kind == RING) return fabsf(hypotf(dx, dy) - s->size) - s->width / 2;
    if (s->kind == LINE) {
        float lx = s->c - s->a, ly = s->d - s->b, along = (dx * lx + dy * ly) / (lx * lx + ly * ly);
        along = along < 0 ? 0 : along > 1 ? 1 : along;
        return hypotf(dx - along * lx, dy - along * ly) - s->width / 2;
    }
    /* A box from its middle: how far beyond the straight part of its edges. */
    float mx = (s->a + s->c) / 2, my = (s->b + s->d) / 2, ex = fabsf(x - mx) - (s->c - s->a) / 2 + s->size, ey = fabsf(y - my) - (s->d - s->b) / 2 + s->size;
    return hypotf(ex > 0 ? ex : 0, ey > 0 ? ey : 0) + fminf(fmaxf(ex, ey), 0) - s->size;
}

static void draw(HDC dc, RECT r, const shape *s, int count, const COLORREF *colors)
{
    int w = r.right - r.left, h = r.bottom - r.top;
    BITMAPINFO info = { .bmiHeader = { .biSize = sizeof info.bmiHeader, .biWidth = w, .biHeight = -h, .biPlanes = 1, .biBitCount = 32 } };
    BYTE *bits;
    HBITMAP bitmap = w > 0 && h > 0 ? CreateDIBSection(dc, &info, DIB_RGB_COLORS, (void **)&bits, NULL, 0) : NULL;
    if (!bitmap) return;
    HDC memory = CreateCompatibleDC(dc);
    HGDIOBJ old = SelectObject(memory, bitmap);
    BitBlt(memory, 0, 0, w, h, dc, r.left, r.top, SRCCOPY);
    GdiFlush();
    for (int i = 0; i < count; i++) {
        BYTE color[3] = { GetBValue(colors[i]), GetGValue(colors[i]), GetRValue(colors[i]) };
        for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
            float cover = .5f - distance(&s[i], (float)(r.left + x) + .5f, (float)(r.top + y) + .5f);
            if (cover <= 0) continue;
            if (cover > 1) cover = 1;
            BYTE *p = bits + ((size_t)y * (size_t)w + (size_t)x) * 4;
            for (int c = 0; c < 3; c++) p[c] = (BYTE)((float)p[c] + ((float)color[c] - (float)p[c]) * cover + .5f);
        }
    }
    BitBlt(dc, r.left, r.top, w, h, memory, 0, 0, SRCCOPY);
    SelectObject(memory, old);
    DeleteDC(memory);
    DeleteObject(bitmap);
}

static RECT around(float x1, float y1, float x2, float y2, float more)
{
    return (RECT){ (int)floorf(fminf(x1, x2) - more - 1), (int)floorf(fminf(y1, y2) - more - 1), (int)ceilf(fmaxf(x1, x2) + more + 1), (int)ceilf(fmaxf(y1, y2) + more + 1) };
}

void shape_disc(HDC dc, float x, float y, float radius, COLORREF color) { draw(dc, around(x, y, x, y, radius), &(shape){ DISC, x, y, 0, 0, radius, 0 }, 1, &color); }
void shape_ring(HDC dc, float x, float y, float radius, float width, COLORREF color) { draw(dc, around(x, y, x, y, radius + width), &(shape){ RING, x, y, 0, 0, radius, width }, 1, &color); }
void shape_line(HDC dc, float x1, float y1, float x2, float y2, float width, COLORREF color) { draw(dc, around(x1, y1, x2, y2, width), &(shape){ LINE, x1, y1, x2, y2, 0, width }, 1, &color); }
void shape_box(HDC dc, const RECT *r, float radius, float border, COLORREF fill, COLORREF edge)
{
    float a = (float)r->left, b = (float)r->top, c = (float)r->right, d = (float)r->bottom;
    shape both[2] = { { BOX, a, b, c, d, radius, 0 }, { BOX, a + border, b + border, c - border, d - border, fmaxf(0, radius - border), 0 } };
    draw(dc, *r, both, 2, (COLORREF[2]){ edge, fill });
}

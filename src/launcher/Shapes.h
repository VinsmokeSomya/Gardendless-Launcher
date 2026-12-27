/* SPDX-License-Identifier: Apache-2.0 */
/* Circles, lines and round boxes with smooth edges. Windows' own simple functions draw them in hard steps. All sizes are in pixels and may lie
 * between two of them. */
#pragma once
#include <windows.h>

void shape_disc(HDC dc, float x, float y, float radius, COLORREF color);
void shape_ring(HDC dc, float x, float y, float radius, float width, COLORREF color);
/* A piece of a ring: it begins `turn` degrees from the right, clockwise, and is `length` degrees long, less than 180. */
void shape_arc(HDC dc, float x, float y, float radius, float width, float turn, float length, COLORREF color);
/* With round ends. */
void shape_line(HDC dc, float x1, float y1, float x2, float y2, float width, COLORREF color);
/* A box with round corners and a border inside its edge. */
void shape_box(HDC dc, const RECT *r, float radius, float border, COLORREF fill, COLORREF edge);
/* The update window's box: its lower edge has a point at `tip`, `size` high, which ends at the bottom of `r`. */
void shape_balloon(HDC dc, const RECT *r, float radius, float border, float tip, float size, COLORREF fill, COLORREF edge);

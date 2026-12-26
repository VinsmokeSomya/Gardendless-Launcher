/* SPDX-License-Identifier: Apache-2.0 */
/* Circles, lines and round boxes with smooth edges. Windows' own simple functions draw them in hard steps. All sizes are in pixels and may lie
 * between two of them. */
#pragma once
#include <windows.h>

void shape_disc(HDC dc, float x, float y, float radius, COLORREF color);
void shape_ring(HDC dc, float x, float y, float radius, float width, COLORREF color);
/* With round ends. */
void shape_line(HDC dc, float x1, float y1, float x2, float y2, float width, COLORREF color);
/* A box with round corners and a border inside its edge. */
void shape_box(HDC dc, const RECT *r, float radius, float border, COLORREF fill, COLORREF edge);

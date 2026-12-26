/* SPDX-License-Identifier: Apache-2.0 */
/* A list of plants with their pictures: in color when the player has them, gray when not. With ticks, or only to look at. */
#pragma once
#include <windows.h>
#include <stdbool.h>

typedef struct {
    int picture;            /* its place on the sheet */
    const wchar_t *name;
    wchar_t note[24];       /* under the name; may be empty */
    bool on;
} grid_plant;

void plant_grid_register(void);
/* `ticks`: the player can switch each plant; the parent then gets WM_COMMAND with BN_CLICKED, and plant_grid_clicked says which. */
HWND plant_grid_create(HWND parent, int x, int y, int w, int h, int id, int columns, bool ticks, HFONT font);
/* The pictures for all grids: a PNG as data_pictures gives it. */
void plant_grid_pictures(const BYTE *png, DWORD size);
/* Copies the plants. The place in the list stays when their number is the same. */
void plant_grid_set(HWND grid, const grid_plant *plants, int count);
int plant_grid_clicked(HWND grid);

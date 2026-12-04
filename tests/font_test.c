/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Kevin Sint */
/* The font has every character the firmware shows, the name fits the 240-pixel screen, and scaling is whole pixels.
 * tests/run_host_tests.sh builds and runs it; it also prints the text, to look at. */
#include <stdio.h>
#include <string.h>
#include "app_id.h"

#define GRID_W 320
#define GRID_H 24
static char grid[GRID_H][GRID_W];
static int outside;
static void grid_rect(unsigned x, unsigned y, unsigned w, unsigned h)
{
    unsigned i, j;
    for (j = y; j < y + h; j++)
        for (i = x; i < x + w; i++) {
            if (i >= GRID_W || j >= GRID_H)
                outside = 1;
            else
                grid[j][i] = 1;
        }
}
#define FONT_RECT(x, y, w, h, colour) ((void)(colour), grid_rect(x, y, w, h))
#include "font.h"
#include "panel.h"
#include "formula.h"

static int lit(void)
{
    int n = 0, i, j;
    for (j = 0; j < GRID_H; j++)
        for (i = 0; i < GRID_W; i++)
            n += grid[j][i];
    return n;
}

static int failed;
static void check(const char *what, int ok)
{
    if (!ok) {
        printf("FAIL: %s\n", what);
        failed = 1;
    }
}

int main(void)
{
    const char *shown = APP_NAME " " APP_VERSION " 0123456789", *c;      /* and the load's digits */
    int at1, at3, j, i;
    for (c = shown; *c; c++)
        if (!font_rows(*c)) {
            printf("FAIL: no glyph for '%c'\n", *c);
            failed = 1;
        }
    for (i = 0; i < (int)PANEL_EDIT_NACTION + 1; i++)       /* EDIT's menu: its actions and its last line */
        for (c = i < (int)PANEL_EDIT_NACTION ? panel_edit_name[i] : PANEL_EDIT_HINT; *c; c++)
            if (!font_rows(*c)) {
                printf("FAIL: no glyph for '%c' of the EDIT menu\n", *c);
                failed = 1;
            }
    for (i = 'A'; i <= 'Z'; i++)
        if (!font_rows((char)i)) {
            printf("FAIL: no glyph for '%c'\n", i);
            failed = 1;
        }
    for (i = 0; i < (int)(DRONE_NFILTER + PANEL_NPAGE); i++) {      /* the status line: OP1, the filter, the page */
        const char *name = i < (int)DRONE_NFILTER ? panel_filter_name[i] : panel_page_name[i - DRONE_NFILTER];
        for (c = name; *c; c++)
            if (!font_rows(*c)) {
                printf("FAIL: no glyph for '%c' of %s\n", *c, name);
                failed = 1;
            }
        if (i < (int)DRONE_NFILTER)
            check("OP1, the longest filter name and the page name fit side by side",
                  8 + font_text_width("OP1 ", 2) + 2 + font_text_width(name, 2) + 12 + font_text_width("LFO 1", 2) + 8 <= 240);
    }
    for (i = 0; i < (int)FORMULA_COUNT; i++)          /* FORMULA's value line: the formula's own text, with its small t and its signs */
        for (c = formula_text((uint32_t)i); *c; c++)
            if (!font_rows(*c)) {
                printf("FAIL: no glyph for '%c' of the formula %s\n", *c, formula_text((uint32_t)i));
                failed = 1;
            }
    {   /* the kick's sequencer shows a step's length as a part of a bar: 1/16, 1/8T */
        static const uint8_t slash[7] = { 0x01, 0x01, 0x02, 0x04, 0x08, 0x10, 0x10 };
        check("the slash: a line from the top right to the bottom left", font_rows('/') && !memcmp(font_rows('/'), slash, sizeof slash));
    }
    check("an unknown character has no glyph", font_rows('~') == 0);
    check("the title at scale 2 fits the screen", font_text_width(APP_NAME " " APP_VERSION, 2) <= 240);
    check("width: 12 characters at scale 3", font_text_width("SINT_FM1_DR1", 3) == 213);
    check("width: nothing", font_text_width("", 3) == 0);

    font_draw_text(0, 0, 1, shown, 1);
    at1 = lit();
    for (j = 0; j < 7; j++) {
        for (i = 0; i < (int)font_text_width(shown, 1); i++)
            putchar(grid[j][i] ? '#' : ' ');
        putchar('\n');
    }
    check("scale 1 stays in 7 rows", !outside && at1 > 0);
    memset(grid, 0, sizeof grid);
    font_draw_text(0, 0, 3, APP_NAME, 1);
    at3 = lit();
    memset(grid, 0, sizeof grid);
    font_draw_text(0, 0, 1, APP_NAME, 1);
    check("scale 3 lights 9 times the pixels", at3 == 9 * lit() && !outside);
    memset(grid, 0, sizeof grid);
    font_draw_text(0, 0, 1, "~", 1);
    check("an unknown character draws a full block", lit() == 35);

    /* the tall font, for the names under the dials */
    {
        const char *letters = "ABCDEFGHIJKLMNOPQRSTUVWXYZ12345. ";
        int all = 1, inside = 1, filled = 1, differ = 1;
        const char *d;
        for (c = letters; *c; c++) {
            const font_tall_glyph_t *g = font_tall_glyph(*c);
            unsigned used = 0, rows = 0;
            all &= g->c == *c;
            for (j = 0; j < (int)FONT_TALL_H; j++) {
                used |= g->row[j];
                rows += g->row[j] != 0;
            }
            inside &= g->w >= 4 && g->w <= 10 && !(used & 0x8000u) && !(used & (0xFFFFu >> (g->w - 1)));        /* the first column and the last are the spacing */
            filled &= *c == ' ' ? !used : *c == '.' ? rows == 2u : used >> 14 & 1u && used >> (17 - g->w) & 1u && g->row[0] && g->row[FONT_TALL_H - 1u];      /* no other empty column or row at its edges */
            for (d = letters; d < c; d++)
                differ &= memcmp(g->row, font_tall_glyph(*d)->row, sizeof g->row) != 0;
        }
        check("the tall font has the letters, 1 to 5 (OP5), the dot and the space", all);
        check("each has its spacing in it, an empty column before and one after, and fills the 2 to 8 pixels between them, 14 high; no two are the same", inside && filled && differ);
        check("a character it does not have is a full block, so a missing glyph shows", font_tall_glyph('~')->w == 8 && font_tall_glyph('~')->row[0] == 0x7E00 && font_tall_glyph('~')->row[13] == 0x7E00);
        check("widths: the sum of its characters', each with its spacing; nothing is 0", font_tall_width("I") == 4 && font_tall_width("HI") == 12 && font_tall_width("FDBK") == 31 && font_tall_width("") == 0);
    }
    puts(failed ? "font_test: FAILED" : "font_test: ok");
    return failed;
}

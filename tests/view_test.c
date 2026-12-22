/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Kevin Sint */
/* The screen on this computer: what it writes for each value, that it draws only what changed, that nothing goes
 * outside the 240 by 240 pixels, that the pictures follow the controls, and the three voices' boxes.
 *   build/host/view_test [directory]     with a directory: also writes the screens there as .ppm pictures, to look at */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

static uint16_t screen[240][240];
static int outside, draws, top_drawn, bottom_drawn;
static void screen_rect(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint16_t colour)
{
    uint32_t i, j;
    if (!w || !h)
        return;
    if (x >= 240 || y >= 240 || w > 240 - x || h > 240 - y) {
        outside = 1;
        return;
    }
    draws++;
    if ((int)y < top_drawn)
        top_drawn = (int)y;
    if ((int)(y + h) > bottom_drawn)
        bottom_drawn = (int)(y + h);
    for (j = y; j < y + h; j++)
        for (i = x; i < x + w; i++)
            screen[j][i] = colour;
}
static void screen_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *pixels)
{
    uint32_t i, j;
    for (j = 0; j < h; j++)
        for (i = 0; i < w; i++)
            screen_rect(x + i, y + j, 1, 1, pixels[j * w + i]);
}
#define FONT_RECT(x, y, w, h, colour) screen_rect(x, y, w, h, colour)
#define VIEW_BLIT(x, y, w, h, pixels) screen_blit(x, y, w, h, pixels)
#include "font.h"
#include "view.h"
/* a design as Kevin's FLOOR (key 1: FREQ, MOV, GRIT; key 2: FBK, TONE, GRIT, POL), and the same with a knob with a long name on key 11: the screen of a designed voice (design.h) */
#define VIEW_TEST_NAMES { [0] = "FREQ", [1] = "MOV", [2] = "GRIT", [4] = "FBK", [5] = "TONE", [6] = "GRIT", [7] = "POL", [40] = "SHIMMER" }
static const design_t view_test_floor = { .key_name = { [0] = "SOUND", [1] = "FEEDBACK" }, .knob_name = VIEW_TEST_NAMES, .designed = 0x7ull | 0xF0ull, .freq_slot = 0 };
static const design_t view_test_design = { .key_name = { [0] = "SOUND", [1] = "FEEDBACK", [10] = "AIR" }, .knob_name = VIEW_TEST_NAMES, .designed = 0x7ull | 0xF0ull | 1ull << 40,
                                           .freq_slot = 0 };

static int failed;
static void check(const char *what, int ok);
/* a knob's cable of `from` (knob.h) at `amount`, as its row's amount was set before step 2 (Kevin, 2026-12-17); 0 frees it. A test here never sets a fourth source */
static void cable(knob_mod_t mod[KNOB_MODS], uint32_t from, int32_t amount)
{
    check("a test's cable has room on its knob", knob_mod_set(mod, from, amount));
}
static void check(const char *what, int ok)
{
    if (!ok) {
        printf("FAIL: %s\n", what);
        failed = 1;
    }
}
static int same(const char *got, const char *want)
{
    if (strcmp(got, want))
        printf("  got \"%s\", want \"%s\"\n", got, want);
    return !strcmp(got, want);
}
static void watch(void)                         /* count the drawing from here */
{
    draws = 0;
    top_drawn = 240;
    bottom_drawn = 0;
}
static int pixels_of(uint16_t colour, int x, int y, int w, int h)
{
    int i, j, n = 0;
    for (j = y; j < y + h; j++)
        for (i = x; i < x + w; i++)
            n += screen[j][i] == colour;
    return n;
}
static int first_column_of(uint16_t colour, int x, int y, int w, int h)  /* the leftmost column with that colour */
{
    int i;
    for (i = x; i < x + w; i++)
        if (pixels_of(colour, i, y, 1, h))
            return i;
    return -1;
}
static int last_column_of(uint16_t colour, int x, int y, int w, int h)   /* the rightmost column with that colour */
{
    int i;
    for (i = x + w - 1; i >= x; i--)
        if (pixels_of(colour, i, y, 1, h))
            return i;
    return -1;
}
static uint32_t glyph_pixels(const char *text)     /* the pixels a text has at scale 1 */
{
    uint32_t n = 0, row, col;
    for (; *text; text++)
        for (row = 0; row < 7u; row++)
            for (col = 0; col < 5u; col++)
                n += font_rows(*text)[row] >> col & 1u;
    return n;
}
/* the play page's layer squares (view_layers): it has keys past the seventh (the defaults on white keys 6 to 10), so sixteen small places, 3 pixels, 4 apart from y 106. `state` 2: the one in hand
 * (yellow), 1: a layer (a lilac frame), 0: none (the ground) */
static int square_is(uint32_t layer, int state)
{
    int y = 106 + 4 * (int)layer;
    return state == 2 ? pixels_of(VIEW_YELLOW, 4, y, 3, 3) == 9 : state == 1 ? pixels_of(VIEW_LILAC, 4, y, 3, 3) == 8 && pixels_of(VIEW_NIGHT, 5, y + 1, 1, 1) == 1
                      : pixels_of(VIEW_NIGHT, 4, y, 3, 3) == 9;
}
static int squares_are(uint32_t layers, uint32_t in_hand)     /* each of the sixteen places as `layers` and the one in hand say */
{
    uint32_t k;
    int ok = 1;
    for (k = 0; k < PANEL_LAYER_KEYS; k++)
        ok &= square_is(k, k == in_hand ? 2 : layers >> k & 1u ? 1 : 0);
    return ok;
}
static uint32_t tall_pixels(const char *text)      /* the pixels a name under a dial has */
{
    uint32_t n = 0, row, col;
    for (; *text; text++)
        for (row = 0; row < FONT_TALL_H; row++)
            for (col = 0; col < 16u; col++)
                n += font_tall_glyph(*text)->row[row] >> col & 1u;
    return n;
}
static const char *knob_names[192];                 /* the full name of each knob that has a dial, on every page */
static uint32_t knob_name_count;
static void name_is_used(const char *name)
{
    if (name && *name && knob_name_count < 192u)
        knob_names[knob_name_count++] = name;
}
#define SENTINEL 0x0001                         /* a colour that is in no palette */
static void fill_screen(uint16_t colour)
{
    int i, j;
    for (j = 0; j < 240; j++)
        for (i = 0; i < 240; i++)
            screen[j][i] = colour;
}
/* The ground is not black: a pixel the view never paints would stay as the screen was. The page just shown, drawn all again on a screen of a colour
 * that is in no palette, leaves none of it. The screen is as it was after. (EDIT's menu is drawn over the page as it is, so it is not a page.) */
static view_model_t ground_model;
static void ground_covered(const char *name)
{
    static uint16_t kept[240][240];
    int i, j, left = 0;
    if (view_shown.edit_open)
        return;
    memcpy(kept, screen, sizeof screen);
    ground_model = view_shown;
    fill_screen(SENTINEL);
    view_reset();
    view_show(&ground_model);
    for (j = 0; j < 240; j++)
        for (i = 0; i < 240; i++)
            left += screen[j][i] == SENTINEL;
    if (left)
        printf("  %s: %d pixels never painted\n", name, left);
    check("every page paints all 240 x 240 pixels of the ground", !left);
    memcpy(screen, kept, sizeof screen);
}
/* the four knobs' own colours, written out here as the brief of the palette has them (RGB888), and a pixel of one scaled by `much` / 255 */
static const uint8_t knob_rgb[4][3] = { { 0x8A, 0x66, 0xE0 }, { 0x39, 0xC5, 0xC7 }, { 0xEB, 0xCD, 0x31 }, { 0xE8, 0x1B, 0x86 } };
static uint16_t knob_scaled(uint32_t n, int much)
{
    int r = knob_rgb[n][0] * much / 255, g = knob_rgb[n][1] * much / 255, b = knob_rgb[n][2] * much / 255;
    return (uint16_t)((r >> 3) << 11 | (g >> 2) << 5 | b >> 3);
}
/* every page with dials shows four different faces: dial n's centre is knob n's colour, whichever page it is on (a designed voice's knob that its design does not have: no dial at all) */
static void dials_have_faces(const char *name)
{
    uint32_t n, page = view_shown.page;
    int ok = 1;
    if (view_shown.edit_open || !(page == PANEL_PLAY || page == PANEL_BANK || page == PANEL_ENV || page == PANEL_KICK || page == PANEL_SEQ || page == PANEL_SEL || panel_page_dis(page) >= 0))
        return;
    for (n = 0; n < 4u; n++)
        ok &= page == PANEL_BANK && view_bank_dial(&view_shown, n).param >= DRONE_BANK_NPARAM ? screen[VIEW_DIAL_Y][VIEW_DIAL_X(n)] == VIEW_NIGHT      /* an empty place: no dial */
              : page == PANEL_BANK && view_bank_dial(&view_shown, n).dim ? screen[VIEW_DIAL_Y][VIEW_DIAL_X(n)] == knob_scaled(n, 59)          /* THRESH and SLOPE that nothing uses: dim */
              : page == PANEL_ENV && view_env_dial(&view_shown, n).param >= DRONE_ENV_NPARAM ? screen[VIEW_DIAL_Y][VIEW_DIAL_X(n)] == VIEW_NIGHT
              : page == PANEL_ENV && view_env_dial(&view_shown, n).dim ? screen[VIEW_DIAL_Y][VIEW_DIAL_X(n)] == knob_scaled(n, 59)
              : page == PANEL_KICK && panel_kick_knob(PANEL_ENC_VALUES + n, (int)view_kick_layer(&view_shown)) < 0 ? screen[VIEW_DIAL_Y][VIEW_DIAL_X(n)] == VIEW_NIGHT      /* the kick's third layer: its last three places */
              : page == PANEL_PLAY && (view_shown.design || (panel_play_kind(view_shown.style) & PANEL_PLAY_CABLE && view_shown.layer == PANEL_PLAY_CABLE_LAYER + 1))
                && panel_voice_knob(PANEL_ENC_VALUES + n, view_shown.layer, panel_play_kind(view_shown.style), view_shown.design) < 0
              ? screen[VIEW_DIAL_Y][VIEW_DIAL_X(n)] == VIEW_NIGHT            /* a design's empty place, GLASS's white key 4's three */
              : page == PANEL_PLAY && panel_play_fb(panel_voice_knob(PANEL_ENC_VALUES + n, view_shown.layer, panel_play_kind(view_shown.style), view_shown.design)) >= 0
                && view_fb_idle(&view_shown, (uint32_t)panel_play_fb(panel_voice_knob(PANEL_ENC_VALUES + n, view_shown.layer, panel_play_kind(view_shown.style), view_shown.design)))
              ? screen[VIEW_DIAL_Y][VIEW_DIAL_X(n)] == knob_scaled(n, 59)    /* GLASS's CUTOFF and RESONANCE with FILTER OFF: dim */
              : page == PANEL_PLAY && panel_voice_knob(PANEL_ENC_VALUES + n, view_shown.layer, panel_play_kind(view_shown.style), view_shown.design) == PLAY_POS
                && !drone_band_pass(view_shown.knob[PLAY_HP], view_shown.knob[PLAY_LP]) ? screen[VIEW_DIAL_Y][VIEW_DIAL_X(n)] == knob_scaled(n, 59)    /* POSITION with no band-pass: dim */
              : screen[VIEW_DIAL_Y][VIEW_DIAL_X(n)] == knob_scaled(n, 205);
    if (!ok)
        printf("  %s: the faces are not the knobs' own\n", name);
    check("each page with dials shows the four faces: violet, turquoise, yellow, pink", ok);
}
static void save(const char *directory, const char *name)
{
    char path[512];
    FILE *file;
    int i, j;
    ground_covered(name);
    dials_have_faces(name);
    if (!directory)
        return;
    snprintf(path, sizeof path, "%s/%s.ppm", directory, name);
    file = fopen(path, "wb");
    if (!file)
        return;
    fprintf(file, "P6\n240 240\n255\n");
    for (j = 0; j < 240; j++)
        for (i = 0; i < 240; i++) {
            uint16_t c = screen[j][i];
            fputc((c >> 11) * 255 / 31, file);
            fputc((c >> 5 & 63) * 255 / 63, file);
            fputc((c & 31) * 255 / 31, file);
        }
    fclose(file);
}

/* ---- a dial as the screen shows it ----
 * Read from the pixels: where the knob's line points, where the lit arc goes and where the lit dot is, each as a
 * position on the dial (0 .. VIEW_DIAL_STEPS). The tests take them within a few steps: the pixels are coarse. */
#define NEAR 5                                  /* a position read from the pixels: within this many steps */
#define RING_IN (VIEW_RING_R / 16 - 2)          /* the ring's band, in pixels from the centre */
#define RING_OUT (VIEW_RING_R / 16 + 2)
#define KNOB_OUT (VIEW_KNOB_R / 16 - 1)         /* inside the knob: its line */
#define DIALS_TOP (int)(VIEW_DIAL_Y - VIEW_DIAL_HALF)   /* the dials' band, across the screen */
#define DIALS_H (int)VIEW_DIAL_SIZE
typedef struct { int count, from, to, at; } seen_t;    /* the pixels seen, the first and the last position, their middle */
static seen_t seen_on_dial(uint32_t n, uint16_t colour, int r_from, int r_to)  /* `colour` from r_from to r_to pixels out */
{
    seen_t s = { 0, 1000, -1000, -1 };
    int x, y, sum_x = 0, sum_y = 0;
    for (y = -VIEW_DIAL_HALF; y <= VIEW_DIAL_HALF; y++)
        for (x = -VIEW_DIAL_HALF; x <= VIEW_DIAL_HALF; x++) {
            int r2 = x * x + y * y, at;
            if (r2 < r_from * r_from || r2 > r_to * r_to || screen[VIEW_DIAL_Y + y][VIEW_DIAL_X(n) + x] != colour
                || VIEW_DIAL_Y + y >= VIEW_DIAL_NAME_Y)     /* the name, in the ring's open bottom, is not the dial */
                continue;
            at = ((int)view_angle(x * 16, y * 16) - VIEW_TURN / 8) * (int)VIEW_DIAL_STEPS / (VIEW_TURN * 3 / 4);
            s.count++;
            s.from = at < s.from ? at : s.from;
            s.to = at > s.to ? at : s.to;
            sum_x += x;
            sum_y += y;
        }
    if (s.count)
        s.at = ((int)view_angle(sum_x * 16 / s.count, sum_y * 16 / s.count) - VIEW_TURN / 8) * (int)VIEW_DIAL_STEPS / (VIEW_TURN * 3 / 4);
    return s;
}
static int near(int got, int want)
{
    return got >= want - NEAR && got <= want + NEAR;
}
static int knob_line(uint32_t n)                /* where dial n's knob points; -1: it has no line */
{
    return seen_on_dial(n, VIEW_NIGHT, 0, KNOB_OUT).at;
}
static int ring_dot(uint32_t n)                 /* where dial n's lit dot is; -1: none */
{
    return seen_on_dial(n, VIEW_WHITE, RING_IN - 2, RING_OUT + 2).at;
}
/* dial n's lit arc, in `ink`, goes from .. to; the dot and its glow are drawn on it: where the dot is, the arc is too */
static int arc_is(uint32_t n, uint16_t ink, int from, int to)
{
    seen_t s = seen_on_dial(n, ink, RING_IN, RING_OUT), dot = seen_on_dial(n, VIEW_WHITE, RING_IN, RING_OUT);
    if (dot.count && s.count && dot.from <= s.to + 2 * NEAR && dot.to >= s.from - 2 * NEAR) {
        s.from = dot.from < s.from ? dot.from : s.from;
        s.to = dot.to > s.to ? dot.to : s.to;
    }
    return s.count > 0 && near(s.from, from) && near(s.to, to);
}
/* T-032 part 1: where the GAIN's dial shows a fader place of the engine (`level_q8`, 1/256 of a place): at the knob's place of its gain on the SQUARE curve, 127 sqrt(gain), or over 0 dB
 * the place itself, in the dial's 192 steps over 188 places (rounded) */
static int gain_dial(int32_t level_q8)
{
    double place = level_q8 <= 0 ? 0.0 : level_q8 >= 127 * 256 ? level_q8 / 256.0 : 127.0 * sqrt(drone_between(drone_fader_q8, level_q8) / (127.0 * 256.0));
    return (int)floor(place * VIEW_DIAL_STEPS / 188.0 + 0.5);
}
/* the DUCK's bar on strip c: its rows (the bar is 3 pixels wide from x + 10, its cap at its foot); and what it should be (T-032 part 1) for a voice's level `level` (a knob's place) and a DUCK
 * `duck`: from under the handle down to the handle's place of the ducked level, the engine's fader place less `duck` places, on the knob's scale (127 sqrt(gain) under 0 dB), at least a pixel,
 * cut at the line's foot */
static int duck_rows(uint32_t c)
{
    int y, rows = 0;
    for (y = (int)VIEW_STRIP_Y; y < (int)(VIEW_STRIP_Y + VIEW_STRIP_H); y++)
        rows += pixels_of(VIEW_TURQUOISE, (int)VIEW_STRIP_X(c) + 11, y, 1, 1);
    return rows;
}
static int duck_tall(uint32_t level, uint32_t duck)
{
    int32_t ducked = (level <= 127u ? (int32_t)mixer_level_q8[level] : (int32_t)level * 256) - (int32_t)duck * 256;
    double place = ducked <= 0 ? 0.0 : ducked >= 127 * 256 ? ducked / 256.0 : 127.0 * sqrt(drone_between(drone_fader_q8, ducked) / (127.0 * 256.0));
    int line = (int)VIEW_STRIP_H - 34, rise = (int)level * line / 188, tall = rise - (int)floor(place * line / 188.0);
    tall = tall < 1 ? 1 : tall;
    return tall > rise - 1 ? rise - 1 : tall;
}
/* a pixel of the dial n's knob (its face and its line) is not an arc: the turquoise knob's face has the palette's turquoise at its lightest, so the arc is looked for on the ring */
static int no_arc(uint32_t n)                   /* no lit arc on dial n, yellow or turquoise */
{
    return !seen_on_dial(n, VIEW_YELLOW, KNOB_OUT + 1, VIEW_DIAL_HALF + 1).count && !seen_on_dial(n, VIEW_TURQUOISE, KNOB_OUT + 1, VIEW_DIAL_HALF + 1).count;
}
static int pixels_off_the_faces(uint16_t colour, int x, int y, int w, int h)   /* pixels_of, but for the four knobs' faces */
{
    int i, j, n, count = 0;
    for (j = y; j < y + h; j++)
        for (i = x; i < x + w; i++) {
            int on_a_face = 0;
            for (n = 0; n < 4; n++)
                on_a_face |= (i - (int)VIEW_DIAL_X(n)) * (i - (int)VIEW_DIAL_X(n)) + (j - (int)VIEW_DIAL_Y) * (j - (int)VIEW_DIAL_Y) <= (KNOB_OUT + 1) * (KNOB_OUT + 1);
            count += !on_a_face && screen[j][i] == colour;
        }
    return count;
}
static int contour_of(uint32_t n)               /* dial n's ring is there: its contour's pixels, its knob's colour at 210 / 255 */
{
    return seen_on_dial(n, knob_scaled(n, 210), RING_IN, RING_OUT).count;
}

/* the first voice: oscillator, filter, level; the cursor on the filter, its cutoff turned last */
/* the bottom row: the five voices' boxes, then the kick's, of one width with gaps of 4 between them (view.h's VIEW_VOICE_STEP and VIEW_VOICE_W) */
#define BOX_X(i) (8 + (int)(i) * (int)VIEW_VOICE_STEP)
#define BOX_W ((int)VIEW_VOICE_W)
#define BOX_MID(i) (BOX_X(i) + BOX_W / 2)
#define BOX_FILLED (BOX_W * 18 * 85 / 100)     /* a box filled white, but for its digit */
static view_model_t plain(void)
{
    view_model_t m;
    uint32_t i;
    memset(&m, 0, sizeof m);
    m.voices_heard = 1u << 0 | 1u << 2;
    m.page = PANEL_VOICE;
    m.place = 1;
    m.touched = PANEL_ENC_VALUES;
    m.block[0] = panel_block_new(DRONE_BLOCK_VCO);
    m.block[1] = panel_block_new(DRONE_BLOCK_VCF);
    m.block[1].param[DRONE_VCF_RESONANCE] = 40;
    m.block[2] = panel_block_new(DRONE_BLOCK_VCA);
    for (i = 0; i < DRONE_NPARAM; i++)
        m.param[i] = drone_param_spec[i].start;
    for (i = 0; i < DRONE_LFO_NPARAM; i++)
        m.lfo[i] = drone_lfo_spec[i].start;
    m.lfo[DRONE_LFO_DEPTH] = 50;
    m.send = drone_send_spec.start;
    for (i = 0; i < DRONE_REVERB_NPARAM; i++)
        m.reverb[i] = drone_reverb_spec[i].start;
    for (i = 0; i < DRONE_DELAY_NPARAM; i++)
        m.delay[i] = drone_delay_spec[i].start;
    for (i = 0; i < DRONE_COMP_NPARAM; i++)
        m.comp[i] = drone_comp_spec[i].start;
    for (i = 0; i < DRONE_DUCK_NPARAM; i++)
        m.duck[i] = drone_duck_spec[i].start;
    for (i = 0; i < DRONE_DJ_NKNOB; i++)
        m.dj[i] = drone_dj_knob_spec[i].start;
    m.load_percent = 31;
    return m;
}
static int cell_x(int cell) { return (int)VIEW_CELL_X(cell); }
static int eoc_x(int cell) { return (int)VIEW_EOC_X(cell); }
static int picture_ink(void)                    /* what is drawn in the large picture below the row, without its frame */
{
    return pixels_of(VIEW_WHITE, 10, 104, 108, 58) + pixels_of(VIEW_LILAC, 10, 104, 108, 58);
}

/* the bank's page: the first LFO, a free sine at its start, the clock at the start of a beat */
/* LFO l gives what an LFO with that RANGE (1: up only), LEVEL (%) and OFFSET (%, 0: none) gives */
static void swing(view_model_t *m, uint32_t l, int up_only, int level, int offset)
{
    uint8_t value[DRONE_BANK_NPARAM] = { 0 };
    value[DRONE_BANK_RANGE] = (uint8_t)up_only;
    value[DRONE_BANK_LEVEL] = (uint8_t)level;
    value[DRONE_BANK_OFFSET] = (uint8_t)((int)DRONE_BANK_OFFSET_ZERO + offset);
    m->bank_low[l] = (int16_t)drone_bank_out(up_only ? 0 : -32767, value);
    m->bank_high[l] = (int16_t)drone_bank_out(32767, value);
}
static view_model_t bank_model(void)
{
    view_model_t m = plain();
    uint32_t p;
    for (p = 0; p < DRONE_BANK_LFOS; p++)
        swing(&m, p, 0, 100, 0);
    m.page = PANEL_BANK;
    m.touched = DRONE_BANK_RATE;
    m.tempo = DRONE_TEMPO_START;
    for (p = 0; p < DRONE_BANK_NPARAM; p++)
        m.bank_knob[p] = m.bank_value[p] = drone_bank_spec[p].start;
    for (p = 0; p < PLAY_NKNOB; p++)
        m.knob[p] = play_knob_spec[p].start;
    m.amount_touched = PANEL_ENC_VALUES;
    return m;
}
/* the engine's frames for one cycle of a free bank LFO at that RATE: counted, render call by render call */
static drone_t bank_engine;
static uint32_t engine_cycle_frames(uint32_t rate)
{
    static drone_controls_t controls;
    uint32_t p, calls = 0, cycles = 0, before;
    for (p = 0; p < DRONE_BANK_NPARAM; p++)
        controls.bank[0][p] = drone_bank_spec[p].start;
    controls.bank[0][DRONE_BANK_RATE] = (uint8_t)rate;
    controls.tempo = DRONE_TEMPO_START;
    drone_init(&bank_engine);
    drone_bank_run(&bank_engine.bank, &controls, DRONE_BLOCK_FRAMES);
    while (cycles < 4u) {
        before = bank_engine.bank.lfo[0].phase;
        drone_bank_run(&bank_engine.bank, &controls, DRONE_BLOCK_FRAMES);
        cycles += bank_engine.bank.lfo[0].phase < before;
        calls++;
    }
    return calls * DRONE_BLOCK_FRAMES / cycles;
}
static void bank_value(view_model_t *m, uint32_t param, uint32_t value)     /* a value of the shown LFO, with no cable on it */
{
    m->bank_knob[param] = m->bank_value[param] = (uint8_t)value;
}

/* the engine's bank from its start, with these controls (every LFO at its start, then what a test sets), as main.c
 * runs it: until LFO `lfo` is at `step` of loop `loop`, `phase` (of 2^32) along it */
static drone_controls_t engine_controls;
static void engine_start(void)
{
    uint32_t l, p;
    memset(&engine_controls, 0, sizeof engine_controls);
    for (l = 0; l < DRONE_BANK_LFOS; l++)
        for (p = 0; p < DRONE_BANK_NPARAM; p++)
            engine_controls.bank[l][p] = drone_bank_spec[p].start;
    engine_controls.tempo = DRONE_TEMPO_START;
}
static int engine_run_to(uint32_t lfo, uint32_t step, uint32_t loop, uint32_t phase)
{
    const drone_bank_lfo_t *at = &bank_engine.bank.lfo[lfo];
    uint32_t calls;
    drone_init(&bank_engine);
    for (calls = 0; calls < 2000000u; calls++) {
        drone_bank_run(&bank_engine.bank, &engine_controls, DRONE_BLOCK_FRAMES);
        if (at->step == step && at->loop == loop && at->phase >= phase)
            return 1;
    }
    return 0;
}
/* the engine's picture of the bank, taken into the model as main.c takes it */
static void engine_take(view_model_t *m, uint32_t lfo, uint32_t source, uint32_t set)
{
    drone_bank_ask(&bank_engine.bank.view);
    drone_bank_run(&bank_engine.bank, &engine_controls, DRONE_BLOCK_FRAMES);
    view_bank_take(m, &engine_controls, &bank_engine.bank.view, lfo, source, set);
}
/* the bank's picture: the screen's column of the point at `phase` in the step `k` after the one the LFO is in (-1:
 * the one before). The yellow mark stays at 8 + VIEW_BANK_NOW; the wave goes left under it */
static int bank_col(const view_model_t *m, int k, uint32_t phase)
{
    return 8 + (int)VIEW_BANK_NOW + k * (int)VIEW_BANK_POINTS + (int)(((phase >> 16) * VIEW_BANK_POINTS) >> 16)
        - (int)(((m->bank_phase >> 16) * VIEW_BANK_POINTS) >> 16);
}
/* the picture of LFO `lfo` on the screen against the engine run on from where it is: in each column from the mark to
 * the right end, the engine's output is white at its height. Columns at the yellow mark are left out. Gives the
 * columns checked, or -1 when one is not white. For shapes that are flat along a step: the screen samples a column at
 * its start, the engine anywhere in it */
static int picture_follows_engine(const view_model_t *m, uint32_t lfo)
{
    const drone_bank_lfo_t *at = &bank_engine.bank.lfo[lfo];
    uint32_t step[4] = { m->bank_step }, loop[4] = { m->bank_loop }, calls, k;
    int checked = 0, wrong = 0, mark = 8 + (int)VIEW_BANK_NOW;
    for (k = 1; k < 4u; k++) {
        step[k] = step[k - 1u];
        loop[k] = loop[k - 1u];
        drone_bank_step_after(bank_engine.bank.view.value[lfo], &step[k], &loop[k]);
    }
    for (calls = 0; calls < 2000000u; calls++) {
        int col;
        for (k = 0; k < 4u && !(at->step == step[k] && at->loop == loop[k]); k++)
            ;
        col = k < 4u ? bank_col(m, (int)k, at->phase) : 8 + 224;
        if (col >= 8 + 224)
            break;
        if (col + 3 < mark || col > mark + 3) {
            checked++;
            wrong += screen[VIEW_BANK_Y + view_bank_y(at->out)][col] != VIEW_WHITE;
        }
        drone_bank_run(&bank_engine.bank, &engine_controls, DRONE_BLOCK_FRAMES);
    }
    return wrong ? -1 : checked;
}
static uint16_t screen_was[240][240];
/* the picture now, up to column `end`, is the one in screen_was moved `by` columns to the left, all but the yellow
 * mark's columns */
static int picture_moved_to(int by, int end)
{
    int x, y, mark = 8 + (int)VIEW_BANK_NOW;
    for (y = (int)VIEW_BANK_Y; y < (int)VIEW_BANK_Y + 64; y++)
        for (x = 8; x + by < end; x++)
            if ((x < mark - 2 || x > mark + 2) && (x + by < mark - 2 || x + by > mark + 2) && screen[y][x] != screen_was[y][x + by])
                return 0;
    return 1;
}
static int picture_moved(int by)
{
    return picture_moved_to(by, 8 + 224);
}
static uint16_t screen_drawn[240][240];
static int as_if_drawn_again(const view_model_t *m)    /* the screen, drawn bit by bit, is the one drawn all at once */
{
    memcpy(screen_drawn, screen, sizeof screen);
    view_reset();
    view_show(m);
    return !memcmp(screen_drawn, screen, sizeof screen);
}
/* the same, but for the bank picture's past: drawn bit by bit, it stays as it was; drawn at once, from the values now */
static int scene_shown(uint32_t which)          /* the sound's place, 224 x 62, has that scene, each pixel of it, with no frame */
{
    int i, j, ok = SCENE_W == 224 && SCENE_H == 62;
    for (j = 0; j < SCENE_H; j++)
        for (i = 0; i < SCENE_W; i++) {
            const scene_t *scene = &scene_list[which];
            int at = j * SCENE_W + i;
            ok &= screen[30 + j][8 + i] == view_ink[scene->ink[scene->pixels[at / 4] >> at % 4 * 2 & 3]];
        }
    return ok;
}
static void cover_the_scene(void)               /* a colour that is in no palette on the sound's place: what is drawn there after this is seen */
{
    int i, j;
    for (j = 30; j < 92; j++)
        for (i = 8; i < 232; i++)
            screen[j][i] = SENTINEL;
}
static int as_if_drawn_again_but_the_past(const view_model_t *m)
{
    int y, same = 1;
    memcpy(screen_drawn, screen, sizeof screen);
    view_reset();
    view_show(m);
    for (y = 0; y < 240; y++)
        if (y >= (int)VIEW_BANK_Y && y < (int)VIEW_BANK_Y + 64)
            same &= !memcmp(&screen_drawn[y][8 + VIEW_BANK_NOW], &screen[y][8 + VIEW_BANK_NOW], (240 - 8 - VIEW_BANK_NOW) * sizeof screen[0][0])
                && !memcmp(screen_drawn[y], screen[y], 8 * sizeof screen[0][0]);
        else
            same &= !memcmp(screen_drawn[y], screen[y], sizeof screen[y]);
    return same;
}

/* step 2 of Kevin's plan (2026-12-17: "A knob is a global function to any parameters, that function accept the knob value and other feature like the lfo and the envelope"): the ENV key held on
 * every page where the LFO key makes the knobs cables, as it does on the VCA: the top line says the envelope, in turquoise; the row of the twelve envelopes with it framed; a knob's marks are the
 * envelopes', its turquoise range the envelope's; the value line its amount, or "3 MAX" when the knob has its three cables and none of it */
static void env_key_pages_tests(const char *directory)
{
    char text[32];
    view_model_t k = plain(), b = bank_model(), e = bank_model(), q = plain();
    uint32_t n;
    k.page = PANEL_KICK, k.selected = PANEL_KICK_OP, k.voices_heard = 7 | 1u << MIXER_KICK;
    for (n = 0; n < DRONE_KICK_NKNOB; n++)
        k.kick_knob[n] = drone_kick_spec[n].start;
    k.env_held = 1, k.env_shown = 2, k.env_level[2] = 32767, k.env_used = 1u << 2;
    k.amount_touched = PANEL_ENC_VALUES + 3u;   /* DRIVE */
    cable(k.kick_mod[DRONE_KICK_DRIVE], KNOB_FROM_LFO + 2, 40);
    cable(k.kick_mod[DRONE_KICK_DRIVE], KNOB_FROM_ENV + 2, 50);
    view_reset();
    view_show(&k);
    view_kick_value_text(text, &k);
    check("the kick's page, the ENV key held: ENV 3 in turquoise at the top, DRIVE +50, its dial in turquoise from 0 to half its travel, the envelopes' row with ENV 3 framed",
          same(text, "DRIVE +50") && pixels_of(VIEW_TURQUOISE, 56, 4, 60, 18) > 30 && pixels_of(VIEW_TURQUOISE, VIEW_DIAL_X(3) - 25, VIEW_DIAL_Y - 25, 51, 51) > 20
          && pixels_of(VIEW_TURQUOISE, 8 + 2 * VIEW_ROW_STEP - 1, VIEW_LINKS_Y, VIEW_ROW_STEP, VIEW_ROW_H) > 40 && as_if_drawn_again(&k));
    check("and DRIVE's marks are the envelopes': ENV 3 turquoise, no LFO's", pixels_of(VIEW_TURQUOISE, VIEW_DIAL_X(3) - 23 + 8, VIEW_MARKS_Y - 5, 3, 5) == 15
          && pixels_of(VIEW_LILAC, VIEW_DIAL_X(3) - 23, VIEW_MARKS_Y - 5, 47, 5) == 0);
    save(directory, "9v0_kick_env_held");
    cable(k.kick_mod[DRONE_KICK_DRIVE], KNOB_FROM_ENV + 7, -10);
    k.env_shown = 5;
    view_show(&k);
    view_kick_value_text(text, &k);
    check("its three cables and another envelope chosen: DRIVE 3 MAX", same(text, "DRIVE " KNOB_FULL_TEXT) && as_if_drawn_again(&k));

    q.page = PANEL_SEQ, q.selected = PANEL_KICK_OP, q.voices_heard = 7 | 1u << MIXER_KICK;
    for (n = 0; n < KICKSEQ_NVALUE; n++)
        q.seq_knob[n] = q.seq_value[n] = (uint8_t)kickseq_spec[n].start;
    q.env_held = 1, q.env_shown = 0, q.amount_touched = PANEL_ENC_VALUES;
    cable(q.seq_mod[panel_seq_banked(PANEL_ENC_VALUES, 0)], KNOB_FROM_ENV, -30);
    view_reset();
    view_show(&q);
    view_seq_value_text(text, &q);
    check("the sequencer's page, the ENV key held: ENV 1 at the top, the first knob's envelope's amount, the envelopes' row", !strncmp(text, view_seq_name[panel_seq_banked(PANEL_ENC_VALUES, 0)], 3)
          && strstr(text, "-30") && pixels_of(VIEW_TURQUOISE, 56, 4, 60, 18) > 30 && pixels_of(VIEW_TURQUOISE, 7, VIEW_LINKS_Y, VIEW_ROW_STEP, VIEW_ROW_H) > 40 && as_if_drawn_again(&q));

    b.env_held = 1, b.env_source = 1, b.bank_lfo = 4, b.amount_touched = PANEL_ENC_VALUES + 1u;
    cable(b.bank_cables[1], KNOB_FROM_ENV + 1, 60);
    view_reset();
    view_show(&b);
    view_bank_value_text(text, &b);
    check("the bank's page, the ENV key held: the path ENV 2 > LFO 5, the source's amount on the knob turned last, the envelopes' row with ENV 2 framed",
          !strncmp(text, view_bank_param_name[drone_bank_cabled_param[panel_bank_cable(PANEL_BANK_WAVE, 1)]], 4) && strstr(text, "+60") && pixels_of(VIEW_TURQUOISE, 8, 4, 60, 18) > 30
          && pixels_of(VIEW_TURQUOISE, 8 + VIEW_ROW_STEP - 1, VIEW_BANK_ROW_Y, VIEW_ROW_STEP, VIEW_ROW_H) > 40 && as_if_drawn_again(&b));
    save(directory, "9v1_bank_env_held");

    e.page = PANEL_ENV, e.env_shown = 2, e.env_held = 1, e.env_source = 0, e.amount_touched = PANEL_ENC_VALUES + 2u;
    for (n = 0; n < DRONE_ENV_NPARAM; n++)
        e.env_knob[n] = e.env_value[n] = (uint8_t)drone_env_spec[n].start;
    cable(e.env_cables[2], KNOB_FROM_ENV, 25);
    cable(e.env_cables[2], KNOB_FROM_ENV + 2, -25);     /* its own: the level of the call before (drone.h) */
    view_reset();
    view_show(&e);
    view_env_value_text(text, &e);
    check("the ENV page, the ENV key held: the path ENV 1 > ENV 3, SUSTAIN +25, the envelopes' row with ENV 1 framed in turquoise and ENV 3 in yellow",
          same(text, "SUSTAIN +25") && pixels_of(VIEW_TURQUOISE, 8, 4, 60, 18) > 30 && pixels_of(VIEW_TURQUOISE, 7, VIEW_BANK_ROW_Y, VIEW_ROW_STEP, VIEW_ROW_H) > 40
          && pixels_of(VIEW_YELLOW, 8 + 2 * VIEW_ROW_STEP - 1, VIEW_BANK_ROW_Y, VIEW_ROW_STEP, VIEW_ROW_H) > 40 && as_if_drawn_again(&e));
    save(directory, "9v2_env_env_held");

    e.page = PANEL_SEL, e.env_source = 6, e.touched = PANEL_ENC_VALUES;
    cable(e.tempo_mod, KNOB_FROM_ENV + 6, 40);
    view_reset();
    view_show(&e);
    view_sel_value_text(text, &e);
    check("the SEL page, the ENV key held: the path ENV 7 > TEMPO, TEMPO +40, the envelopes' row with ENV 7 framed", same(text, "TEMPO +40") && pixels_of(VIEW_TURQUOISE, 8, 4, 60, 18) > 30
          && pixels_of(VIEW_TURQUOISE, 8 + 6 * VIEW_ROW_STEP - 1, VIEW_LINKS_Y, VIEW_ROW_STEP, VIEW_ROW_H) > 40 && as_if_drawn_again(&e));
}

/* ---- the triggers (Kevin, 2026-12-18; the mock-up local/trig_mockups.png): the pictures' pure parts, then the pages ---- */
/* a stage's level in a column of view_env_levels, at the middle of its columns, against the straight line: a curve is on one side of it */
static void trig_stage_tests(void)
{
    uint8_t value[DRONE_ENV_NPARAM], mark[VIEW_TRIG_COLS];
    uint16_t level[VIEW_TRIG_COLS], lin[VIEW_TRIG_COLS];
    uint32_t p, stage, curve, ok = 1, fpp = 13u, cols;
    for (p = 0; p < DRONE_ENV_NPARAM; p++)
        value[p] = (uint8_t)drone_env_spec[p].start;
    value[DRONE_ENV_ATTACK] = 40, value[DRONE_ENV_DECAY] = 40, value[DRONE_ENV_RELEASE] = 40, value[DRONE_ENV_SUSTAIN] = 50;     /* 803 frames each: 61 columns at 13 frames */
    cols = drone_env_frames[40] / fpp;
    for (stage = 0; stage < 3u; stage++)        /* the ATTACK from the trig, the DECAY after it, the RELEASE when the gate lets go (column 5 + 2 stages + 20) */
        for (curve = 0; curve <= 127u; curve += 127u) {
            uint32_t at = 5u + stage * cols + (stage == 2u ? 20u : 0u), x, was = 0, middle = at + cols / 2u - 1u;
            memset(mark, 0, sizeof mark);
            mark[5] |= VIEW_MARK_TRIG;
            if (stage == 2u)
                mark[5u + 2u * cols + 20u] |= VIEW_MARK_OFF;
            value[DRONE_ENV_ATTACK_CURVE] = value[DRONE_ENV_DECAY_CURVE] = value[DRONE_ENV_RELEASE_CURVE] = DRONE_ENV_LIN;
            view_env_levels(value, mark, fpp, 1, lin);
            value[DRONE_ENV_ATTACK_CURVE + stage] = (uint8_t)curve;
            view_env_levels(value, mark, fpp, 1, level);
            ok &= curve > DRONE_ENV_LIN ? level[middle] < lin[middle] - 500 : level[middle] > lin[middle] + 500;      /* EXP under the straight line, LOG over it: up or down */
            for (x = at; x + 1u < at + cols; x++)        /* never back: up in the ATTACK, down in the others */
                ok &= stage ? level[x + 1u] <= level[x] : level[x + 1u] >= level[x];
            was = stage == 0u ? 32768u : stage == 1u ? 16384u : 0u;           /* where each ends: the top, the SUSTAIN (50 %), 0 */
            ok &= level[at + cols - 1u] == was;
            ok &= level[at - 1u] == lin[at - 1u];                             /* and before the stage the same: the curve is its own */
        }
    check("the picture's envelope: each stage's EXP is under the straight line and its LOG over it, up or down, never back, and each ends on its level on its column", ok);
}
static void trig_gate_tests(void)
{
    uint8_t value[DRONE_ENV_NPARAM], mark[VIEW_TRIG_COLS] = { 0 };
    uint16_t held[VIEW_TRIG_COLS], only[VIEW_TRIG_COLS];
    uint32_t p, fpp = 8u, attack, x, peak_x = 0, peak = 0;
    for (p = 0; p < DRONE_ENV_NPARAM; p++)
        value[p] = (uint8_t)drone_env_spec[p].start;
    value[DRONE_ENV_ATTACK] = 40, value[DRONE_ENV_DECAY] = 30, value[DRONE_ENV_SUSTAIN] = 40, value[DRONE_ENV_RELEASE] = 40;
    attack = drone_env_frames[40] / fpp;        /* 100 columns */
    mark[10] |= VIEW_MARK_TRIG;
    mark[10u + attack / 2u] |= VIEW_MARK_OFF;   /* the gate lets go in the middle of the ATTACK */
    view_env_levels(value, mark, fpp, 1, held);
    for (x = 10; x < 10u + attack + 4u; x++)
        if (held[x] > peak)
            peak = held[x], peak_x = x;
    check("a gate that lets go before the ATTACK is at its top: the level goes on up to the top, and only then falls (the engine's rule)", peak == 32768u && peak_x == 10u + attack - 1u
          && held[10u + attack + 20u] < 32768u && held[10u + attack + 20u] > held[10u + attack + 60u]);
    memset(mark, 0, sizeof mark);
    mark[10] |= VIEW_MARK_TRIG;
    view_env_levels(value, mark, fpp, 0, only);
    check("GATE TRIG (a trig only): the ATTACK then at once the RELEASE, to 0", only[10u + attack - 1u] == 32768u && only[10u + attack + 5u] < 32768u && only[VIEW_TRIG_COLS - 1u] == 0u);
    fpp = 16u;
    attack = drone_env_frames[40] / fpp;        /* 50 columns: the ATTACK 10 .. 59, the RELEASE 60 .. 109 */
    mark[10u + attack + 25u] |= VIEW_MARK_TRIG; /* a second trig in the RELEASE starts the ATTACK from where the level is: no jump */
    view_env_levels(value, mark, fpp, 0, only);
    check("a trig in the RELEASE: the ATTACK from the level it is at, up to the top", only[10u + attack + 24u] > 0 && only[10u + attack + 25u] >= only[10u + attack + 24u]
          && only[10u + attack + 24u + attack] == 32768u);
}
/* a sequencer's marks: its hits, its GATE */
static void trig_marks_tests(void)
{
    uint8_t seq[KICKSEQ_NVALUE], mark[VIEW_TRIG_COLS] = { 0 }, shaken[VIEW_TRIG_COLS] = { 0 }, rise[VIEW_TRIG_COLS] = { 0 }, fall[VIEW_TRIG_COLS] = { 0 };
    int16_t wave[VIEW_TRIG_COLS];
    uint32_t k, x, ok = 1, on = 0, off = 0;
    for (k = 0; k < KICKSEQ_NVALUE; k++)
        seq[k] = (uint8_t)drone_seq_start(k);
    view_seq_marks(seq, 13u * 256u, 8, mark);
    for (x = 0; x < VIEW_TRIG_COLS; x++)       /* HITS 4 of 16 at 1/16, GATE 2 steps of 13: a hit at 8, 60, 112, 164 and again from 216; each lets go 26 columns on */
        ok &= !!(mark[x] & VIEW_MARK_TRIG) == (x == 8u || x == 60u || x == 112u || x == 164u || x == 216u) && !!(mark[x] & VIEW_MARK_OFF) == (x == 34u || x == 86u || x == 138u || x == 190u);
    check("a SEQ at its start: its four hits of a loop of 16 steps at 13 columns, each held two steps, and the loop again from column 216", ok);
    seq[KICKSEQ_GATE] = 0;
    memset(mark, 0, sizeof mark);
    view_seq_marks(seq, 13u * 256u, 8, mark);
    for (x = 0, ok = 1; x < VIEW_TRIG_COLS; x++)
        ok &= !(mark[x] & VIEW_MARK_OFF);
    check("a GATE of 0 gives no mark where it lets go: a trig only", ok && (mark[8] & VIEW_MARK_TRIG));
    {   /* each loop drawn is its own: loop 0 at column 8, then 1, 2 ... (the branch of each: BRANCHES 2 and a DICE that moves a hit), and the gate of its place on the curve (PER BAR: STEPS 12, a bar of 16) */
        static int32_t t[KICKSEQ_HITS_TOP], was[KICKSEQ_HITS_TOP];
        uint8_t again[VIEW_TRIG_COLS] = { 0 };
        uint32_t dice, loop, j, n, moved = 0, gate_moves = 0, step_q8 = 13u * 256u, steps;
        for (k = 0; k < KICKSEQ_NVALUE; k++)
            seq[k] = (uint8_t)kickseq_spec[k].start;
        seq[KICKSEQ_STEPS] = 12, seq[KICKSEQ_HITS] = 4, seq[KICKSEQ_CURVE] = 100, seq[KICKSEQ_BRANCHES] = 1, seq[KICKSEQ_SHAPE] = 106, seq[KICKSEQ_CYCLES] = 3, seq[KICKSEQ_GATE] = 85, seq[KICKSEQ_DEPTH] = 127;
        for (dice = 0; dice < 128u && !moved; dice++) {
            seq[KICKSEQ_DICE] = (uint8_t)dice;
            n = seqlaw_loop(seq, 0u, was);
            moved = n == seqlaw_loop(seq, 1u, t) && memcmp(was, t, n * sizeof t[0]);
        }
        check("a DICE moves a hit of branch 2 of STEPS 12, HITS 4", moved);
        steps = kickseq_steps(seq);
        for (j = 0, n = seqlaw_loop(seq, 0u, t); j < n; j++)
            gate_moves |= seqlaw_gate(seq, t[j], 0u) != seqlaw_gate(seq, t[j], 1u);
        check("and PER BAR the gate of a hit is not the same in loop 1", gate_moves);
        memset(mark, 0, sizeof mark);
        view_seq_marks(seq, step_q8, 8, mark);
        for (loop = 0; loop < 5u; loop++)       /* the oracle: the loops one by one, each from seqlaw_loop and seqlaw_gate of its own number; the loop before the first is the chain's last (loop 1) */
            for (j = 0, n = seqlaw_loop(seq, loop, t); j < n; j++) {
                int32_t at = 8 * 256 + (int32_t)(loop * steps * step_q8) + (int32_t)seqlaw_frames((uint32_t)t[j], step_q8);
                uint32_t gate = seqlaw_gate(seq, t[j], loop);
                view_mark_put(again, at / 256, VIEW_MARK_TRIG);
                view_mark_put(again, (at + (int32_t)seqlaw_frames(gate, step_q8)) / 256, VIEW_MARK_OFF);
            }
        for (j = 0, n = seqlaw_loop(seq, 1u, t); j < n; j++) {
            int32_t at = 8 * 256 - (int32_t)(steps * step_q8) + (int32_t)seqlaw_frames((uint32_t)t[j], step_q8);
            view_mark_put(again, at >= 0 ? at / 256 : -1, VIEW_MARK_TRIG);
            view_mark_put(again, (at + (int32_t)seqlaw_frames(seqlaw_gate(seq, t[j], 1u), step_q8)) / 256, VIEW_MARK_OFF);
        }
        check("a SEQ with BRANCHES 2, PER BAR: the marks of each loop come from its own hits and its own gates; the loop before the first is the last of the chain", !memcmp(mark, again, sizeof mark)
              && (mark[8] & VIEW_MARK_TRIG));
        seq[KICKSEQ_BRANCHES] = 0;
        memset(mark, 0, sizeof mark);
        view_seq_marks(seq, step_q8, 8, mark);
        for (x = 0, ok = 1; x < steps * 13u && x + 8u + steps * 13u < VIEW_TRIG_COLS; x++)       /* BRANCHES 1 and PER LOOP: every loop alike, a loop of 156 columns on */
            ok &= (mark[x + 8u] & VIEW_MARK_TRIG) == (mark[x + 8u + steps * 13u] & VIEW_MARK_TRIG);
        check("BRANCHES 1: each loop's hits are where the loop before's are, a loop on", ok);
    }
    for (x = 0; x < VIEW_TRIG_COLS; x++)       /* a sine of 100 columns, 0 to 100 % of its top, and the same with a shake of 1 % on THRESH */
        wave[x] = (int16_t)(32767.0 * sin(6.283185307 * x / 100.0));
    view_lfo_marks(wave, 140u, DRONE_SLOPE_RISE, 4u, 4u, rise);
    view_lfo_marks(wave, 140u, DRONE_SLOPE_FALL, 4u, 4u, fall);
    for (x = 0, ok = 1; x < VIEW_TRIG_COLS; x++) {      /* +40 %: the sine is there at 6.4 columns and again at 43.6 (RISE trigs going up, FALL going down), a period on */
        on += !!(rise[x] & VIEW_MARK_TRIG), off += !!(rise[x] & VIEW_MARK_OFF);
        ok &= !(rise[x] & VIEW_MARK_TRIG) || (x % 100u >= 6u && x % 100u <= 7u);      /* sin = 0.4 at 6.5 */
        ok &= !(fall[x] & VIEW_MARK_TRIG) || x == 0u || (x % 100u >= 43u && x % 100u <= 44u);      /* a wave below THRESH at the start trigs a FALL at once, as the engine does */
    }
    check("an LFO as the source: RISE trigs where its wave goes up past +40 % (a sine, a period of 100 columns), FALL where it goes down, once a cycle, the gate lets go below the band", ok
          && on == 3u && off >= 2u);
    for (x = 0; x < VIEW_TRIG_COLS; x++)
        wave[x] = (int16_t)(13107 + (x % 2u ? 300 : -300));    /* +40 % shaken by 1 % */
    view_lfo_marks(wave, 140u, DRONE_SLOPE_RISE, 1u, 1u, shaken);
    for (x = 0, on = 0; x < VIEW_TRIG_COLS; x++)
        on += !!(shaken[x] & VIEW_MARK_TRIG);
    check("and a wave that shakes by 1 % round THRESH trigs once, not at each shake", on == 1u);
    memset(mark, 0, sizeof mark);
    view_lfo_marks(wave, 140u, DRONE_SLOPE_RISE, 4u, 1u, mark);
    check("the marks are put in the columns of the picture they are for: a source's column of 4 frames is 4 columns of 1 (its trig at column 1 is at 4)", (mark[4] & VIEW_MARK_TRIG) && !(mark[1] & VIEW_MARK_TRIG));
}
/* the sources a trigger picture is drawn from: LFO 3 a sine, a beat a cycle; SEQ 4 five hits of 16 (the mock-up's); the kick's sequencer at its start */
static drone_bank_view_t trig_bank_view;
static drone_seqs_view_t trig_seqs_view;
static uint8_t trig_kick_value[KICKSEQ_NVALUE];
static void trig_sources(void)
{
    uint32_t l, s, k;
    memset(&trig_bank_view, 0, sizeof trig_bank_view);
    memset(&trig_seqs_view, 0, sizeof trig_seqs_view);
    for (l = 0; l < DRONE_BANK_LFOS; l++)
        for (k = 0; k < DRONE_BANK_NPARAM; k++)
            trig_bank_view.value[l][k] = (uint8_t)drone_bank_spec[k].start;
    trig_bank_view.value[2][DRONE_BANK_SHAPE] = DRONE_BANK_SINE;
    trig_bank_view.value[2][DRONE_BANK_RANGE] = 0;
    trig_bank_view.value[2][DRONE_BANK_SYNC] = 1;
    trig_bank_view.value[2][DRONE_BANK_RATIO] = 13;     /* a beat a cycle */
    for (s = 0; s < DRONE_SEQS; s++)
        for (k = 0; k < KICKSEQ_NVALUE; k++)
            trig_seqs_view.value[s][k] = (uint8_t)drone_seq_start(k);
    trig_seqs_view.value[3][KICKSEQ_HITS] = 5, trig_seqs_view.value[3][KICKSEQ_ROT] = 3, trig_seqs_view.value[3][KICKSEQ_CURVE] = 20;
    trig_seqs_view.value[3][KICKSEQ_GATE] = 99, trig_seqs_view.value[3][KICKSEQ_STEPS] = 16;
    for (k = 0; k < KICKSEQ_NVALUE; k++)
        trig_kick_value[k] = (uint8_t)kickseq_spec[k].start;
    trig_kick_value[KICKSEQ_HITS] = 3;
}
static view_model_t trig_env_model(uint32_t env, uint32_t set, uint32_t trigger, uint32_t gate)
{
    static drone_controls_t c;
    drone_env_view_t ev;
    view_model_t e = plain();
    uint32_t k, p;
    memset(&c, 0, sizeof c);
    memset(&ev, 0, sizeof ev);
    for (k = 0; k < DRONE_ENVS; k++)
        for (p = 0; p < DRONE_ENV_NPARAM; p++)
            c.env[k][p] = ev.value[k][p] = (uint8_t)drone_env_start(k, p);
    c.env[env][DRONE_ENV_TRIGGER] = ev.value[env][DRONE_ENV_TRIGGER] = (uint8_t)trigger;
    c.env[env][DRONE_ENV_GATE] = ev.value[env][DRONE_ENV_GATE] = (uint8_t)gate;
    ev.level[env] = 20000;
    ev.since[env] = 600;
    e.page = PANEL_ENV;
    e.tempo = 120;
    e.touched = (uint8_t)panel_env_cable(set, 0);
    view_env_take(&e, &c, &ev, env, set);
    view_trigger_take(&e, &trig_bank_view, &trig_seqs_view, trig_kick_value);
    return e;
}
static view_model_t trig_seq_model(uint32_t which)
{
    static drone_controls_t c;
    view_model_t q = plain();
    uint32_t k;
    memset(&c, 0, sizeof c);
    q.page = PANEL_SEQ;
    q.tempo = 120;
    q.touched = PANEL_ENC_VALUES + 1u;           /* HITS */
    for (k = 0; k < KICKSEQ_NVALUE; k++) {
        q.seq_knob[k] = q.seq_value[k] = (uint8_t)kickseq_spec[k].start;
        c.seq[3][k] = trig_seqs_view.value[3][k];
    }
    q.selected = 1;
    q.voices_heard = 7 | 1u << MIXER_KICK;
    view_seq_take(&q, &c, &trig_seqs_view, which);
    q.env_trigger[1] = q.env_trigger[6] = DRONE_TRIG_SEQ + 3u;
    q.lfo_trigger[4] = DRONE_TRIG_SEQ + 3u;
    q.lfo_trigger[0] = DRONE_TRIG_SEQ + 5u;
    return q;
}
static view_model_t trig_bank_model(uint32_t lfo, uint32_t trigger)
{
    view_model_t b = bank_model();
    b.page = PANEL_BANK;
    b.bank_lfo = (uint8_t)lfo;
    b.bank_set = PANEL_BANK_TRIG;
    b.touched = DRONE_BANK_TRIGGER;
    b.tempo = 120;
    b.bank_knob[DRONE_BANK_TRIGGER] = b.bank_value[DRONE_BANK_TRIGGER] = (uint8_t)trigger;
    b.bank_knob[DRONE_BANK_SYNC] = b.bank_value[DRONE_BANK_SYNC] = 1;
    b.bank_knob[DRONE_BANK_RATIO] = b.bank_value[DRONE_BANK_RATIO] = 13;
    b.bank_synced = 0xFFF;
    view_trigger_take(&b, &trig_bank_view, &trig_seqs_view, trig_kick_value);
    return b;
}
/* the SEQ page's "ENV 2 LFO 5": who takes SEQ n; what does not fit is "+3" */
static void trig_users_tests(void)
{
    view_model_t q = trig_seq_model(4);
    char text[64];
    uint32_t e, room, ok = 1, worst = 0, least = 232;
    view_seq_users_text(text, &q, 200);
    check("SEQ 4: the envelopes that take it, then the LFOs: ENV 2 ENV 7 LFO 5", same(text, "ENV 2 ENV 7 LFO 5"));
    view_seq_users_text(text, &q, font_text_width("ENV 2 ENV 7 LFO 5", 1) - 1u);
    check("with less room: the ones that fit and how many are left, ENV 2 ENV 7 +1", same(text, "ENV 2 ENV 7 +1"));
    view_seq_users_text(text, &q, font_text_width("ENV 2 +2", 1));
    check("and with room for one: ENV 2 +2", same(text, "ENV 2 +2"));
    view_seq_users_text(text, &q, 20);
    check("and for none: +3", same(text, "+3"));
    q.seq_which = 6;
    view_seq_users_text(text, &q, 200);
    check("SEQ 6: LFO 1 alone", same(text, "LFO 1"));
    q.seq_which = 9;
    view_seq_users_text(text, &q, 200);
    check("SEQ 9: nothing takes it, no text", same(text, ""));
    q.seq_which = 4;
    for (e = 0; e < DRONE_ENVS; e++)
        q.env_trigger[e] = DRONE_TRIG_SEQ + 3u;
    for (e = 0; e < DRONE_BANK_LFOS; e++)
        q.lfo_trigger[e] = DRONE_TRIG_SEQ + 3u;
    view_seq_users_text(text, &q, view_seq_users_room(&q));
    check("all twenty-four take it: the first that fit, and how many are left", font_text_width(text, 1) <= view_seq_users_room(&q) && strstr(text, " +") && !strncmp(text, "ENV 1 ENV 2", 11));
    for (e = 1; e <= DRONE_SEQS; e++) {     /* every SEQ with every dice, and as many users: the name, the dice and the users never meet; each fits its place */
        uint32_t users, dice;
        for (users = 0; users <= 24u; users += 6u)
            for (dice = 0; dice < 128u; dice += 127u) {
                uint32_t k;
                q.seq_which = (uint8_t)e;
                q.seq_knob[KICKSEQ_DICE] = (uint8_t)dice;
                for (k = 0; k < DRONE_ENVS; k++)
                    q.env_trigger[k] = users > k ? (uint8_t)(DRONE_TRIG_SEQ + e - 1u) : 0;
                for (k = 0; k < DRONE_BANK_LFOS; k++)
                    q.lfo_trigger[k] = users > DRONE_ENVS + k ? (uint8_t)(DRONE_TRIG_SEQ + e - 1u) : 0;
                view_seq_dice_text(text, &q);
                room = view_seq_users_room(&q);
                least = room < least ? room : least;
                ok &= view_seq_dice_x(&q) + font_text_width(text, 2) + 8u <= 232u - room;       /* the room starts a gap after the dice */
                view_seq_users_text(text, &q, room);
                ok &= font_text_width(text, 1) <= room;
                worst = font_text_width(text, 1) > worst ? font_text_width(text, 1) : worst;
            }
    }
    printf("    SEQ n's top line: the least room for its users %u px, the longest text %u\n", (unsigned)least, (unsigned)worst);
    check("SEQ 1 to 12, any dice, up to all 24 users: the users' text fits the room that the name and the dice leave, a gap after the dice", ok && least >= 80u);
}
/* the pages: the ENV page's three layers with each kind of source (dims, pictures), SEQ n's page, the bank's fifth layer */
static void trig_env_dim_tests(const char *directory)
{
    static const char *const word[4] = { "TRGR", "THRS", "SLP", "GATE" };
    uint32_t n, ok = 1, live, dim;
    view_model_t e = trig_env_model(5, PANEL_ENV_TRIG, DRONE_TRIG_LFO + 2u, DRONE_GATE_OPEN);
    view_reset();
    view_show(&e);
    live = (uint32_t)pixels_of(VIEW_LILAC, VIEW_DIAL_X(1) - 26, 150, 52, 14) + (uint32_t)pixels_of(VIEW_LILAC, VIEW_DIAL_X(2) - 26, 150, 52, 14);
    check("the third layer, an LFO as the TRIGGER: TRGR THRS SLP GATE, THRS and SLP live (lilac words, not dim), the dial of THRS in its own ink",
          live == tall_pixels(word[1]) + tall_pixels(word[2]) && pixels_of(VIEW_DIM, VIEW_DIAL_X(1) - 26, 150, 52, 14) == 0 && screen[VIEW_DIAL_Y][VIEW_DIAL_X(1)] == knob_scaled(1, 205) && screen[VIEW_DIAL_Y][VIEW_DIAL_X(2)] == knob_scaled(2, 205));
    check("with an LFO as the source: its wave in turquoise, THRESH's dashes in lilac, a white mark at each trig, the envelope in yellow", pixels_of(VIEW_TURQUOISE, 8, VIEW_BANK_Y, 224, 64) > 150
          && pixels_of(VIEW_LILAC, 8, VIEW_BANK_Y, 224, 64) > 30 && pixels_of(VIEW_WHITE, 8, VIEW_BANK_Y + 10, 224, 25) >= 3 * 25 && pixels_of(VIEW_YELLOW, 8, VIEW_BANK_Y + 36, 224, 28) > 60);
    save(directory, "9u0_env_trig_lfo");
    for (n = 0; n < 4u; n++) {                  /* a SEQ, the kick's sequencer and none: THRESH and SLOPE are dim: the dials, the words */
        static const uint8_t source[3] = { DRONE_TRIG_SEQ + 3u, DRONE_TRIG_KICK, DRONE_TRIG_OFF };
        if (n < 3u) {
            e = trig_env_model(5, PANEL_ENV_TRIG, source[n], DRONE_GATE_TRIG);
            view_reset();
            view_show(&e);
            dim = (uint32_t)pixels_of(VIEW_DIM, VIEW_DIAL_X(1) - 26, 150, 52, 14) + (uint32_t)pixels_of(VIEW_DIM, VIEW_DIAL_X(2) - 26, 150, 52, 14);
            ok &= dim == tall_pixels(word[1]) + tall_pixels(word[2]) && pixels_of(VIEW_DIM, VIEW_DIAL_X(0) - 26, 150, 52, 14) == 0 && pixels_of(VIEW_DIM, VIEW_DIAL_X(3) - 26, 150, 52, 14) == 0
                  && screen[VIEW_DIAL_Y][VIEW_DIAL_X(1)] == knob_scaled(1, 59) && screen[VIEW_DIAL_Y][VIEW_DIAL_X(2)] == knob_scaled(2, 59)
                  && screen[VIEW_DIAL_Y][VIEW_DIAL_X(0)] == knob_scaled(0, 205) && screen[VIEW_DIAL_Y][VIEW_DIAL_X(3)] == knob_scaled(3, 205);
            if (n == 0u)
                save(directory, "9u1_env_trig_seq");
            if (n == 2u)
                save(directory, "9u2_env_trig_off");
        }
    }
    check("with a SEQ, the kick's sequencer or no source: THRS and SLP dim (the dials and the words), TRGR and GATE not", ok);
}
static void trig_env_picture_tests(const char *directory)
{
    view_model_t e;
    e = trig_env_model(5, PANEL_ENV_TRIG, DRONE_TRIG_SEQ + 3u, DRONE_GATE_OPEN);
    view_reset();
    view_show(&e);
    check("a SEQ as the source: its five hits as white ticks on a time line, the envelope below in yellow; no turquoise", pixels_of(VIEW_WHITE, 8, VIEW_BANK_Y, 224, 24) >= 5 * 30
          && pixels_of(VIEW_YELLOW, 8, VIEW_BANK_Y + 24, 224, 40) > 80 && pixels_of(VIEW_TURQUOISE, 8, VIEW_BANK_Y, 224, 64) == 0);
    save(directory, "9u3_env_trig_seq_open");
    e = trig_env_model(5, PANEL_ENV_ADSR, DRONE_TRIG_SEQ + 3u, DRONE_GATE_TRIG);
    view_reset();
    view_show(&e);
    check("layer 1: the shape with its mark, no lilac tick for a trig only (GATE TRIG), a dim line at the trig", pixels_of(VIEW_LILAC, 8, VIEW_BANK_Y, 224, 64) == 0 && pixels_of(VIEW_YELLOW, 8, VIEW_BANK_Y, 224, 64) > 64
          && pixels_of(VIEW_WHITE, 8, VIEW_BANK_Y, 224, 64) > 150);
    e = trig_env_model(5, PANEL_ENV_ADSR, DRONE_TRIG_SEQ + 3u, DRONE_GATE_OPEN);
    view_reset();
    view_show(&e);
    check("with GATE OPEN and a SEQ: the gate's tick in lilac (its GATE, half a beat: a lilac line of 3)", pixels_of(VIEW_LILAC, 8, VIEW_BANK_Y + 61, 224, 3) == 3);
    save(directory, "9u4_env_layer1_open");
    e = trig_env_model(5, PANEL_ENV_CURVES, DRONE_TRIG_SEQ + 3u, DRONE_GATE_TRIG);
    view_reset();
    view_show(&e);
    check("layer 2: each stage's curve named in small lilac letters: LIN LIN LIN", pixels_of(VIEW_LILAC, 8, VIEW_BANK_Y, 224, 64) == (int)(3u * glyph_pixels("LIN")));
    e.env_value[DRONE_ENV_ATTACK_CURVE] = e.env_knob[DRONE_ENV_ATTACK_CURVE] = 127;
    e.env_value[DRONE_ENV_DECAY_CURVE] = e.env_knob[DRONE_ENV_DECAY_CURVE] = 10;
    view_show(&e);
    check("EXP on the attack, LOG on the decay", pixels_of(VIEW_LILAC, 8, VIEW_BANK_Y, 224, 64) == (int)(glyph_pixels("EXP") + glyph_pixels("LOG") + glyph_pixels("LIN")) && as_if_drawn_again(&e));
    save(directory, "9u5_env_layer2_curves");
}
/* what is drawn after each change is what is drawn all at once: layer, source, GATE, a curve, the tempo */
static void trig_env_redraw_tests(void)
{
    view_model_t t[9];
    uint32_t i, same_all = 1;
    t[0] = trig_env_model(5, PANEL_ENV_ADSR, DRONE_TRIG_SEQ + 3u, DRONE_GATE_OPEN);
    t[1] = trig_env_model(5, PANEL_ENV_CURVES, DRONE_TRIG_SEQ + 3u, DRONE_GATE_OPEN);
    t[2] = trig_env_model(5, PANEL_ENV_TRIG, DRONE_TRIG_SEQ + 3u, DRONE_GATE_OPEN);
    t[3] = trig_env_model(5, PANEL_ENV_TRIG, DRONE_TRIG_LFO + 2u, DRONE_GATE_OPEN);
    t[4] = trig_env_model(5, PANEL_ENV_TRIG, DRONE_TRIG_LFO + 2u, DRONE_GATE_TRIG);
    t[5] = trig_env_model(5, PANEL_ENV_TRIG, DRONE_TRIG_OFF, DRONE_GATE_TRIG);
    t[6] = trig_env_model(5, PANEL_ENV_ADSR, DRONE_TRIG_LFO + 2u, DRONE_GATE_OPEN);
    t[7] = trig_env_model(5, PANEL_ENV_ADSR, DRONE_TRIG_KICK, DRONE_GATE_OPEN);
    t[8] = t[7];
    t[8].tempo = 90;
    view_reset();
    for (i = 0; i < 9u; i++) {
        view_show(&t[i]);
        same_all &= as_if_drawn_again(&t[i]);
    }
    check("the ENV page's pictures, drawn bit by bit from one to the next (layers, sources, GATE, tempo), are the ones drawn all at once", same_all);
}
static void trig_seq_pages_tests(const char *directory)
{
    view_model_t q = trig_seq_model(4), k = trig_seq_model(0), r;
    char text[24];
    uint32_t ok = 1, i;
    view_reset();
    view_show(&q);
    check("SEQ 4's page: SEQ 4 in yellow at the left, no voice's box, the dice in lilac, who takes it at the right, the DIVISION under it", pixels_of(VIEW_YELLOW, 8, 4, 60, 18) > 40
          && pixels_of(VIEW_WHITE, 8, 4, 40, 18) == 0 && pixels_of(VIEW_LILAC, 70, 4, 60, 18) > 15 && pixels_of(VIEW_WHITE, 150, 4, 82, 8) > 20 && pixels_of(VIEW_LILAC, 190, 13, 42, 8) > 8 && !outside);
    view_seq_value_text(text, &q);
    check("its first knob is its own HITS: HITS 5 OF 16, the dial and the picture from its values (the five hits)", same(text, "HITS 5 OF 16") && pixels_of(VIEW_WHITE, 8, 30, 224, 14) > 60);   /* the step now's bar and dash, in the box's first row (the box is four rows of 15: y 30 to 43) */
    check("no OP6 in the bottom boxes: the yellow mark under the voice selected, not the kick's", pixels_of(VIEW_YELLOW, 8 + VIEW_VOICE_STEP, VIEW_VOICES_Y + 20, VIEW_VOICE_W, 4) == 4 * (int)VIEW_VOICE_W
          && pixels_of(VIEW_YELLOW, 8 + 5 * VIEW_VOICE_STEP, VIEW_VOICES_Y + 20, VIEW_VOICE_W, 4) == 0);
    save(directory, "9v3_seq4_page");
    view_reset();
    view_show(&k);
    check("the kick's page of the SEQ key is the same as before: OP6's box in white, SEQ in white, no yellow in the top line", pixels_of(VIEW_WHITE, 8, 4, 40, 18) > 300 && pixels_of(VIEW_YELLOW, 56, 4, 176, 18) == 0
          && pixels_of(VIEW_WHITE, 56, 4, 40, 18) > 30);
    save(directory, "9v4_seq_kick_page");
    for (i = 0; i < 6u; i++) {                  /* KICK to SEQ 4, to SEQ 5, to SEQ 12, back to KICK, with a layer and the LFO key between: bit by bit as all at once */
        static const uint8_t which[6] = { 4, 5, 12, 0, 4, 0 };
        r = trig_seq_model(which[i]);
        r.seq_layer = (uint8_t)(i % 3u);
        r.lfo_held = (uint8_t)(i == 4u);
        view_show(&r);
        ok &= as_if_drawn_again(&r);
    }
    check("SELECT through KICK, SEQ 4, 5, 12 and back, with a layer and the LFO key in between: drawn bit by bit as all at once", ok);
    q = trig_seq_model(4);
    view_reset();
    view_show(&q);
    check("SEQ 4, layer 1: LENGTH alone under who takes it, 1/16 in lilac, small", pixels_of(VIEW_LILAC, 232 - (int)font_text_width("1/16", 1), 14, (int)font_text_width("1/16", 1), 8) == (int)glyph_pixels("1/16")
          && pixels_of(VIEW_LILAC, 150, 14, 82 - (int)font_text_width("1/16", 1), 8) == 0);
    q.seq_layer = 2;
    view_show(&q);
    check("layer 3: LENGTH and PER, 1/16 BAR, then (PER switched, OCT+) 1/16 LOOP: lilac, small, right-aligned; the line drawn bit by bit as all at once",
          pixels_of(VIEW_LILAC, 232 - (int)font_text_width("1/16 BAR", 1), 14, (int)font_text_width("1/16 BAR", 1), 8) == (int)glyph_pixels("1/16 BAR") && as_if_drawn_again(&q));
    q.seq_knob[KICKSEQ_PER] = q.seq_value[KICKSEQ_PER] = 1;
    view_show(&q);
    check("... LOOP",  pixels_of(VIEW_LILAC, 232 - (int)font_text_width("1/16 LOOP", 1), 14, (int)font_text_width("1/16 LOOP", 1), 8) == (int)glyph_pixels("1/16 LOOP") && as_if_drawn_again(&q));
    q.seq_knob[KICKSEQ_LENGTH] = q.seq_value[KICKSEQ_LENGTH] = 4;
    view_show(&q);
    check("with the widest, 1/16T LOOP: it stays clear of the dice and fits the line", pixels_of(VIEW_LILAC, 232 - (int)font_text_width("1/16T LOOP", 1), 14, (int)font_text_width("1/16T LOOP", 1), 8) == (int)glyph_pixels("1/16T LOOP")
          && view_seq_dice_x(&q) + font_text_width("#1", 2) + 8u < 232u - font_text_width("1/16T LOOP", 1) && as_if_drawn_again(&q));
    r = trig_seq_model(12);                     /* the widest: SEQ 12, the dice #128, 1/16T LOOP on layer 3: LENGTH is clear of the dice */
    r.seq_layer = 2;
    r.seq_knob[KICKSEQ_DICE] = r.seq_value[KICKSEQ_DICE] = 127;
    r.seq_knob[KICKSEQ_PER] = r.seq_value[KICKSEQ_PER] = 1;
    r.seq_knob[KICKSEQ_LENGTH] = r.seq_value[KICKSEQ_LENGTH] = 4;
    view_reset();
    view_show(&r);
    view_seq_dice_text(text, &r);
    check("SEQ 12, #128, layer 3, 1/16T LOOP: the dice ends before the word starts, the word is whole at the right (lilac, small) and the line is drawn bit by bit as all at once",
          same(text, "#128") && view_seq_dice_x(&r) + font_text_width(text, 2) + 8u < 232u - font_text_width("1/16T LOOP", 1)
          && pixels_of(VIEW_LILAC, 232 - (int)font_text_width("1/16T LOOP", 1), 14, (int)font_text_width("1/16T LOOP", 1), 8) == (int)glyph_pixels("1/16T LOOP") && as_if_drawn_again(&r));
    k = trig_seq_model(0);
    k.seq_layer = 2;
    k.seq_knob[KICKSEQ_PER] = k.seq_value[KICKSEQ_PER] = 1;
    k.seq_knob[KICKSEQ_LENGTH] = k.seq_value[KICKSEQ_LENGTH] = 4;
    view_reset();
    view_show(&k);
    check("the kick's, layer 3: LENGTH and PER in white and small at the right, clear of its dice (#128 at the widest): 1/16T LOOP", pixels_of(VIEW_WHITE, 232 - (int)font_text_width("1/16T LOOP", 1), 4, (int)font_text_width("1/16T LOOP", 1), 18)
          == (int)glyph_pixels("1/16T LOOP") && 100u + font_text_width("#128", 2) + 8u < 232u - font_text_width("1/16T LOOP", 1) && as_if_drawn_again(&k));
    k.seq_layer = 0;
    view_show(&k);
    check("and back to layer 1: 1/16T alone, in the big letters, the small ones gone", pixels_of(VIEW_WHITE, 232 - (int)font_text_width("1/16T", 2), 6, (int)font_text_width("1/16T", 2), 14) == (int)(4u * glyph_pixels("1/16T"))
          && pixels_of(VIEW_WHITE, 150, 4, 82, 18) == (int)(4u * glyph_pixels("1/16T")) && as_if_drawn_again(&k));
    q = trig_seq_model(4);
    q.env_held = 1;
    q.env_shown = 3;
    view_reset();
    view_show(&q);
    check("the ENV key held on SEQ 4: ENV 4 in turquoise at the left of the top line (no box), the twelve envelopes' row", pixels_of(VIEW_TURQUOISE, 8, 4, 60, 18) > 30 && as_if_drawn_again(&q));
    q = trig_seq_model(4);
    q.lfo_held = 1;
    q.bank_lfo = 2;
    view_reset();
    view_show(&q);
    check("the LFO key held on SEQ 4: LFO 3 in turquoise at the left of the top line (no box), its wave's name at the right, the twelve LFOs' row", pixels_of(VIEW_TURQUOISE, 8, 4, 60, 18) > 30
          && pixels_of(VIEW_WHITE, 8, 4, 40, 18) == 0 && as_if_drawn_again(&q));
}
static void trig_bank_pages_tests(const char *directory)
{
    static const char *const word[4] = { "TRGR", "THRS", "SLP", "" };
    view_model_t b = trig_bank_model(4, DRONE_TRIG_SEQ + 3u), c;
    char text[24];
    uint32_t n, ok = 1, i;
    view_reset();
    view_show(&b);
    for (n = 0; n < 4u; n++)
        ok &= !word[n][0] ? pixels_of(VIEW_LILAC, VIEW_DIAL_X(n) - 26, 150, 52, 14) + pixels_of(VIEW_WHITE, VIEW_DIAL_X(n) - 26, 150, 52, 14) + pixels_of(VIEW_DIM, VIEW_DIAL_X(n) - 26, 150, 52, 14) == 0
                          : pixels_of(n == 0u ? VIEW_WHITE : VIEW_DIM, VIEW_DIAL_X(n) - 26, 150, 52, 14) == (int)tall_pixels(word[n]);
    view_bank_value_text(text, &b);
    check("the fifth layer, a SEQ as the TRIGGER: TRGR (white, turned last), THRS and SLP dim, the fourth place empty; the line says TRIGGER SEQ 4", ok && same(text, "TRIGGER SEQ 4")
          && pixels_of(VIEW_YELLOW, 4, 117 + 8 * 4, 5, 5) == 25);
    check("the twelve LFOs' row at the bottom, LFO 5 in the yellow frame; the shape's name at the right of the line", pixels_of(VIEW_YELLOW, 8 + 4 * VIEW_ROW_STEP - 1, VIEW_BANK_ROW_Y, VIEW_ROW_STEP, VIEW_ROW_H) > 40
          && pixels_of(VIEW_LILAC, 150, VIEW_BANK_VALUE_Y, 82, 14) > 10);
    check("the picture with a SEQ as the trigger: the wave started again at each hit (a dim line, a white mark under it)", pixels_of(VIEW_DIM, 8, VIEW_BANK_Y, 224, 64) > 120
          && pixels_of(VIEW_WHITE, 8, VIEW_BANK_Y + 59, 224, 5) >= 5 * 15 && pixels_of(VIEW_YELLOW, 8, VIEW_BANK_Y, 224, 64) > 64);
    save(directory, "9w0_bank_trig_seq");
    b = trig_bank_model(4, DRONE_TRIG_LFO + 2u);
    view_reset();
    view_show(&b);
    check("an LFO as the trigger: THRS and SLP live, no dim words", pixels_of(VIEW_DIM, VIEW_DIAL_X(1) - 26, 150, 52, 14) == 0 && pixels_of(VIEW_LILAC, VIEW_DIAL_X(1) - 26, 150, 52, 14) == (int)tall_pixels("THRS"));
    save(directory, "9w1_bank_trig_lfo");
    b = trig_bank_model(4, DRONE_TRIG_OFF);
    view_reset();
    view_show(&b);
    check("no trigger: the picture is the wave as it comes (no restart marks), the words THRS and SLP dim", pixels_of(VIEW_DIM, VIEW_DIAL_X(2) - 26, 150, 52, 14) == (int)tall_pixels("SLP")
          && pixels_of(VIEW_WHITE, 8, VIEW_BANK_Y + 62, 224, 2) == 0);
    for (i = 0; i < 8u; i++) {                  /* the layers and the triggers one after the other: bit by bit as all at once */
        static const uint8_t set[8] = { PANEL_BANK_WAVE, PANEL_BANK_TRIG, PANEL_BANK_TRIG, PANEL_BANK_TRIG, PANEL_BANK_MORE, PANEL_BANK_TRIG, PANEL_BANK_STEPS, PANEL_BANK_TRIG };
        static const uint8_t source[8] = { 0, DRONE_TRIG_SEQ + 3u, DRONE_TRIG_LFO + 2u, DRONE_TRIG_KICK, 0, DRONE_TRIG_SEQ + 3u, DRONE_TRIG_SEQ + 3u, DRONE_TRIG_OFF };
        c = trig_bank_model(i == 2u ? 3u : 4u, source[i]);
        c.bank_set = set[i];
        c.touched = (uint8_t)(set[i] == PANEL_BANK_WAVE ? DRONE_BANK_RATE : set[i] == PANEL_BANK_MORE ? DRONE_BANK_PHASE : set[i] == PANEL_BANK_STEPS ? DRONE_BANK_PROB : DRONE_BANK_SLOPE);
        view_show(&c);
        ok &= as_if_drawn_again(&c);
    }
    check("the bank's layers and the TRIGGER's sources one after the other (SEQ, LFO, the kick's, none; another LFO): bit by bit as all at once", ok);
    b = trig_bank_model(4, DRONE_TRIG_SEQ + 3u);
    b.lfo_held = 1;
    b.bank_source = 1;
    b.amount_touched = PANEL_ENC_VALUES + 3u;
    view_reset();
    view_show(&b);
    view_bank_amount_text(text, &b);
    check("the LFO key held on the fifth layer: KNOB4 holds nothing (no line), the other three take an LFO's amount; the dial of its place is empty", same(text, "") && as_if_drawn_again(&b));
}
/* every text of the new values fits its line: each TRIGGER, THRESH and SLOPE on the bank's page and the ENV page, at the full size (224 pixels) */
static void trig_text_tests(void)
{
    view_model_t b = trig_bank_model(4, 0), e = trig_env_model(0, PANEL_ENV_TRIG, 0, DRONE_GATE_OPEN);
    char text[40];
    uint32_t v, ok = 1;
    for (v = 0; v < 256u; v++) {                /* every value of each, the engine's tops and beyond: kept to the top */
        uint32_t p;
        for (p = DRONE_BANK_TRIGGER; p <= DRONE_BANK_SLOPE; p++) {
            b.bank_knob[p] = (uint8_t)v;
            b.touched = (uint8_t)p;
            view_bank_value_text(text, &b);
            ok &= font_text_width(text, 2) <= 224u && text[0];
        }
        for (p = DRONE_ENV_TRIGGER; p <= DRONE_ENV_GATE; p++) {
            e.env_knob[p] = (uint8_t)v;
            e.touched = (uint8_t)p;
            view_env_value_text(text, &e);
            ok &= font_text_width(text, 2) <= 224u && text[0];
        }
    }
    check("TRIGGER, THRESH and SLOPE of an LFO, and the envelope's TRIGGER .. GATE, at every value: a text that fits its 224 pixels", ok);
    b.bank_knob[DRONE_BANK_THRESH] = 100;
    b.touched = DRONE_BANK_THRESH;
    view_bank_value_text(text, &b);
    check("THRESH at 0 says \"THRESH 0%\", no sign", same(text, "THRESH 0%"));
}
static void trig_take_tests(void)
{
    view_model_t e = trig_env_model(2, PANEL_ENV_TRIG, DRONE_TRIG_LFO + 2u, DRONE_GATE_OPEN), b;
    uint32_t ok = 1, k;
    for (k = 0; k < DRONE_BANK_NPARAM; k++)
        ok &= e.trig_lfo[k] == trig_bank_view.value[2][k];
    check("the ENV page's source LFO 3: its values as the engine has them", ok && e.trig_seq[KICKSEQ_HITS] == 0);
    e = trig_env_model(2, PANEL_ENV_TRIG, DRONE_TRIG_SEQ + 3u, DRONE_GATE_OPEN);
    check("SEQ 4: its values", e.trig_seq[KICKSEQ_HITS] == 5 && e.trig_seq[KICKSEQ_ROT] == 3 && e.trig_lfo[DRONE_BANK_SHAPE] == 0);
    e = trig_env_model(2, PANEL_ENV_TRIG, DRONE_TRIG_KICK, DRONE_GATE_OPEN);
    check("the kick's sequencer: the values main.c gives", e.trig_seq[KICKSEQ_HITS] == 3);
    e = trig_env_model(2, PANEL_ENV_TRIG, DRONE_TRIG_OFF, DRONE_GATE_OPEN);
    check("no source: nothing taken", e.trig_seq[KICKSEQ_HITS] == 0 && e.trig_lfo[DRONE_BANK_SHAPE] == 0);
    b = trig_bank_model(1, DRONE_TRIG_SEQ + 6u);
    check("the bank's page: the shown LFO's TRIGGER, SEQ 7: its values", b.trig_seq[KICKSEQ_HITS] == DRONE_SEQ_HITS_START && b.trig_seq[KICKSEQ_GATE] == DRONE_SEQ_GATE_START);
    b.page = PANEL_PLAY;
    memset(b.trig_seq, 0, sizeof b.trig_seq);
    view_trigger_take(&b, &trig_bank_view, &trig_seqs_view, trig_kick_value);
    check("on another page nothing is taken", b.trig_seq[KICKSEQ_HITS] == 0);
}
static void trigger_tests(const char *directory)
{
    trig_sources();
    trig_stage_tests();
    trig_gate_tests();
    trig_marks_tests();
    trig_users_tests();
    trig_take_tests();
    trig_text_tests();
    trig_env_dim_tests(directory);
    trig_env_picture_tests(directory);
    trig_env_redraw_tests();
    trig_seq_pages_tests(directory);
    trig_bank_pages_tests(directory);
}

/* ---- the SEQ page's box (step 3 of local/specs/seq_branches_port.md, the mock-up local/seq_mockups.png, Kevin's D8: F) ----
 * The oracle is the mock-up's own drawing (local/seq_mock.c box(), in doubles: floor, lround) written out again here, the ink of each of the 224 x 62 pixels; the view's is in whole numbers. */
static void oracle_rect(uint8_t ink[62][224], int32_t x, int32_t y, int32_t w, int32_t h, uint8_t colour)
{
    int32_t i, j;
    for (j = y < 0 ? 0 : y; j < y + h && j < 62; j++)
        for (i = x < 0 ? 0 : x; i < x + w && i < 224; i++)
            ink[j][i] = colour;
}
static void oracle_rows(int32_t *rows, int32_t *pitch, int32_t *high, int32_t *dash)      /* always four rows of 16 steps (Kevin, 2026-12-20: "make the seq height always the same", his D8 "B: four rows") */
{
    *rows = 4;
    *pitch = 15;
    *high = 13;
    *dash = 2;
}
static void oracle_curve(const view_model_t *m, uint8_t ink[62][224])      /* the gate curve over the bars, a part on each row (not with GATE OFF) */
{
    const uint8_t *v = m->seq_value;
    uint32_t steps = kickseq_steps(v), loop = m->seq_count / steps, r;
    int32_t rows, pitch, high, dash;
    oracle_rows(&rows, &pitch, &high, &dash);
    if (!kickseq_value(v, KICKSEQ_GATE))
        return;
    for (r = 0; r < (uint32_t)rows; r++) {
        int32_t x, before = -1, reach = high / 2 - 1, last = (int32_t)(steps - r * 16u) * 14;
        for (x = 0; x < 224 && x < last; x++) {
            uint32_t t = (uint32_t)floor(r * 16.0 * 65536.0 + x * 65536.0 / 14.0);
            int32_t c = seqlaw_shape_q15(v, seqlaw_place(v, (int32_t)t, loop)) * (int32_t)kickseq_value(v, KICKSEQ_DEPTH) / 127;
            int32_t y = (int32_t)r * pitch + high / 2 - (int32_t)lround(c / 32768.0 * reach), from = before < 0 ? y : before;
            oracle_rect(ink, x, y < from ? y : from, 1, (y < from ? from - y : y - from) + 1, VIEW_INK_TURQUOISE);
            before = y;
        }
    }
}
/* a hit's bar (Kevin, 2026-12-20: "the width of the gate icon should reflect the reality"), as the spec has it: along the rows laid end to end (a row is 16 steps of 14 pixels, 224), from the hit's pixel
 * (a hit a hair before a step rounds to the step's pixel) to 1 pixel before the pixel of the end of its gate; the end of its gate is cut by the next hit's time, and the last hit's by the loop's end. At
 * least 2 pixels wide; GATE OFF: 2. A bar goes on at x 2 of the next row; the bars stop 1 pixel above the dashes. White when its hit is on the step now, as before the bars took their gate's width */
static void oracle_bar(uint8_t ink[62][224], const uint8_t *v, const int32_t *t, uint32_t j, uint32_t hits, uint32_t loop, uint32_t now)
{
    uint32_t steps = kickseq_steps(v), first = ((uint32_t)t[j] + 64u) >> 16, gate = seqlaw_gate(v, t[j], loop);
    double at = t[j], cut = j + 1u < hits ? t[j + 1u] : steps * 65536.0, end = at + gate < cut ? at + gate : cut;
    int32_t rows, pitch, high, dash, from = (int32_t)lround(at * 14.0 / 65536.0), to = (int32_t)lround(end * 14.0 / 65536.0) - 1, row;
    oracle_rows(&rows, &pitch, &high, &dash);
    to = gate && to >= from + 2 ? to : from + 2;
    for (row = from / 224; from < to; row++) {
        int32_t stop = to < (row + 1) * 224 ? to : (row + 1) * 224;
        oracle_rect(ink, 2 + from - row * 224, row * pitch, stop - from, high - dash - 1, first == now ? VIEW_INK_WHITE : VIEW_INK_YELLOW);
        from = stop;
    }
}
static void seq_box_oracle(const view_model_t *m, uint8_t ink[62][224])
{
    static int32_t t[KICKSEQ_HITS_TOP];
    const uint8_t *v = m->seq_value;
    uint32_t steps = kickseq_steps(v), zone = seqlaw_zone(v), loop = m->seq_count / steps, now = m->seq_count % steps, hits = seqlaw_loop(v, loop, t), i, j;
    int32_t rows, pitch, high, dash;
    memset(ink, VIEW_INK_NIGHT, 62u * 224u);
    oracle_rows(&rows, &pitch, &high, &dash);
    for (i = 0; i < steps; i++) {
        int32_t x = (int32_t)(i % 16u) * 14 + 2, y = (int32_t)(i / 16u) * pitch;
        uint8_t colour = i == now ? VIEW_INK_WHITE : VIEW_INK_DIM;
        if (i >= zone)
            oracle_rect(ink, x + 4, y + high - dash, 2, dash, colour);
        else
            oracle_rect(ink, x, y + high - dash, 10, dash, colour);
    }
    for (j = 0; j < hits; j++)
        oracle_bar(ink, v, t, j, hits, loop, now);
    if (m->seq_layer >= 1u)                     /* layers 2 and 3 */
        oracle_curve(m, ink);
}
/* how many of the screen's box's 224 x 62 pixels differ from the oracle's */
static int seq_box_wrong(const view_model_t *m)
{
    static uint8_t ink[62][224];
    int x, y, wrong = 0;
    seq_box_oracle(m, ink);
    for (y = 0; y < 62; y++)
        for (x = 0; x < 224; x++)
            wrong += screen[30 + y][8 + x] != view_ink[ink[y][x]];
    return wrong;
}
static view_model_t seq_box_model(uint32_t layer, uint32_t steps, uint32_t hits, uint32_t loop, uint32_t now)
{
    view_model_t q = plain();
    uint32_t n;
    q.page = PANEL_SEQ;
    q.selected = PANEL_KICK_OP;
    q.voices_heard = 7 | 1u << MIXER_KICK;
    q.tempo = 125;
    for (n = 0; n < KICKSEQ_NVALUE; n++)
        q.seq_knob[n] = q.seq_value[n] = kickseq_spec[n].start;
    q.seq_knob[KICKSEQ_STEPS] = q.seq_value[KICKSEQ_STEPS] = (uint8_t)steps;
    q.seq_knob[KICKSEQ_HITS] = q.seq_value[KICKSEQ_HITS] = (uint8_t)hits;
    q.seq_layer = (uint8_t)layer;
    q.seq_count = loop * steps + now;
    q.touched = PANEL_ENC_VALUES;
    return q;
}
static void seq_box_set(view_model_t *q, uint32_t which, uint32_t value)
{
    q->seq_knob[which] = q->seq_value[which] = (uint8_t)value;
}
/* the shape of the box: rows, dashes, dots, bars */
static void seq_box_shape_tests(void)
{
    static const uint8_t steps_of[4] = { 16, 32, 48, 64 };
    uint32_t n, rows_ok = 1, night_ok = 1, tall_ok = 1;
    view_model_t q = seq_box_model(0, 16, 4, 0, 4);
    view_reset();
    view_show(&q);
    check("the box, 16 steps and 4 hits (LIN: 0, 4, 8, 12), GATE OFF, the fifth step now: the first of four rows (the other three night), the hit of the step now white, the others yellow, each bar 2 wide (a trig) and 10 tall (the row's 13 less the dashes and 1), the step now's dash white under its bar, no outline",
          pixels_of(VIEW_WHITE, 8 + 58, 30, 2, 10) == 20 && pixels_of(VIEW_YELLOW, 8 + 2, 30, 2, 10) == 20 && pixels_of(VIEW_YELLOW, 8 + 114, 30, 2, 10) == 20
          && pixels_of(VIEW_YELLOW, 8 + 170, 30, 2, 10) == 20 && pixels_of(VIEW_WHITE, 8, 30, 224, 62) == 20 + 20 && pixels_of(VIEW_YELLOW, 8, 30, 224, 62) == 3 * 20
          && pixels_of(VIEW_NIGHT, 8, 30, 2, 62) == 124 && pixels_of(VIEW_DIM, 8, 30, 224, 11) == 0 && pixels_of(VIEW_NIGHT, 8, 30 + 15, 224, 47) == 224 * 47 && seq_box_wrong(&q) == 0);
    check("a dash under each step with no hit: dim, 10 wide and 2 high at the row's foot (13 down)", pixels_of(VIEW_DIM, 8 + 16, 30 + 11, 10, 2) == 20 && pixels_of(VIEW_DIM, 8 + 16, 30 + 10, 10, 1) == 0
          && pixels_of(VIEW_DIM, 8 + 30, 30 + 11, 10, 2) == 20);
    seq_box_set(&q, KICKSEQ_HITS, 0);
    view_show(&q);
    check("no hit: the step now's dash is white, the others dim", pixels_of(VIEW_WHITE, 8 + 58, 30 + 11, 10, 2) == 20 && pixels_of(VIEW_WHITE, 8, 30, 224, 62) == 20 && pixels_of(VIEW_YELLOW, 8, 30, 224, 62) == 0
          && pixels_of(VIEW_DIM, 8, 30, 224, 62) == 15 * 20);
    seq_box_set(&q, KICKSEQ_REST, 8);
    q.seq_count = 10;
    view_show(&q);
    check("REST 8 of 16: the eight last steps are dots, 2 by 2 in the middle of the dash's place, the step now (a rest) a white one",
          pixels_of(VIEW_DIM, 8 + 14 * 8 + 6, 30 + 11, 2, 2) == 4 && pixels_of(VIEW_DIM, 8 + 14 * 8 + 2, 30 + 11, 10, 2) == 4 && pixels_of(VIEW_WHITE, 8 + 14 * 10 + 6, 30 + 11, 2, 2) == 4
          && pixels_of(VIEW_DIM, 8 + 14 * 7 + 2, 30 + 11, 10, 2) == 20 && seq_box_wrong(&q) == 0);
    for (n = 0; n < 4u; n++) {                  /* 16, 32, 48 and 64 steps: the last step of the last row used, its dash at the row's foot (13 down), a row 15 down from the one before */
        view_model_t r = seq_box_model(0, steps_of[n], 0, 0, 0);
        int used = steps_of[n] / 16, last_y = (used - 1) * 15 + 11;
        view_show(&r);
        rows_ok &= pixels_of(VIEW_DIM, 8 + 14 * 15 + 2, 30 + last_y, 10, 2) == 20 && pixels_of(VIEW_WHITE, 8 + 2, 30 + 11, 10, 2) == 20
                   && pixels_of(VIEW_DIM, 8, 30, 224, 62) == (int)(steps_of[n] - 1u) * 20 && seq_box_wrong(&r) == 0;
        night_ok &= pixels_of(VIEW_NIGHT, 8, 30 + used * 15, 224, 62 - used * 15) == 224 * (62 - used * 15);     /* the rows past the loop: all night, no dash, no bar, no curve */
    }
    check("STEPS 16, 32, 48, 64: 1, 2, 3 and 4 rows used of the four, the row pitch 15 at every length (the dash 2 pixels high at 11), and no 8 rows: a loop is 64 steps at most", rows_ok);
    check("the rows past the loop are all night, at 16, 32 and 48 steps", night_ok);
    for (n = 0; n < 3u; n++) {                  /* a hit on the third step from the loop's end, GATE OFF: its bar is 10 tall on the last row used, whatever the length of the loop */
        view_model_t r = seq_box_model(0, steps_of[n == 2u ? 3 : n], 1, 0, 0);
        int last = steps_of[n == 2u ? 3 : n] - 3, row = last / 16, x = 8 + 2 + 14 * (last % 16);
        seq_box_set(&r, KICKSEQ_ROT, (uint32_t)last);
        view_show(&r);
        tall_ok &= pixels_of(VIEW_YELLOW, x, 30 + row * 15, 2, 10) == 20 && pixels_of(VIEW_YELLOW, 8, 30, 224, 62) == 20 && pixels_of(VIEW_NIGHT, x, 30 + row * 15 + 10, 2, 1) == 2 && seq_box_wrong(&r) == 0;
    }
    check("the bars are 10 pixels tall at 16, 32 and 64 steps, on the last row used, at the row's top", tall_ok);
    q = seq_box_model(0, 64, 2, 0, 31);
    view_show(&q);
    check("STEPS 64: HITS 2 of 64 are on steps 0 and 32: the second is the third row's first bar (row 2, 10 high: 13 less the dash and 1), the first the first row's",
          pixels_of(VIEW_YELLOW, 8 + 2, 30 + 30, 2, 10) == 20 && pixels_of(VIEW_YELLOW, 8 + 2, 30, 2, 10) == 20 && pixels_of(VIEW_YELLOW, 8, 30, 224, 62) == 40 && seq_box_wrong(&q) == 0);
    q = seq_box_model(0, 32, 2, 0, 16);
    view_show(&q);
    check("STEPS 32, HITS 2: the second hit is on step 16, the first of row 1, at its left edge and white (it is the step now)",
          pixels_of(VIEW_WHITE, 8 + 2, 30 + 15, 2, 10) == 20 && pixels_of(VIEW_WHITE, 8, 30, 224, 62) == 20 + 20 && seq_box_wrong(&q) == 0);
}
/* a hit alone in a loop (HITS 1 at the loop's start, or ROT steps later) with GATE `gate`, a flat gate (SHAPE 0, DEPTH 0): its bar as the picture draws it, step `now` the step now */
static view_model_t seq_box_bar_model(uint32_t steps, uint32_t rot, uint32_t gate, uint32_t now)
{
    view_model_t q = seq_box_model(0, steps, 1, 0, now);
    seq_box_set(&q, KICKSEQ_ROT, rot);
    seq_box_set(&q, KICKSEQ_GATE, gate);
    return q;
}
/* Kevin, 2026-12-20: "the width of the gate icon should reflect the reality". GATE 71 is half a step, 85 one step, 99 two, 113 four, 127 eight (flat: SHAPE 0, DEPTH 0) */
static void seq_box_bar_tests(const char *directory)
{
    view_model_t q = seq_box_bar_model(16, 0, 85, 8);
    uint32_t n, same = 1u;
    view_reset();
    view_show(&q);
    check("a bar is as wide as its gate: GATE 1 step on a hit alone, 13 pixels (14 a step, the last the space after), 10 tall, from the hit's x of 2",
          pixels_of(VIEW_YELLOW, 8 + 2, 30, 13, 10) == 13 * 10 && pixels_of(VIEW_YELLOW, 8, 30, 224, 62) == 13 * 10 && seq_box_wrong(&q) == 0);
    q = seq_box_bar_model(16, 0, 71, 8);
    view_show(&q);
    check("GATE half a step: 6 pixels", pixels_of(VIEW_YELLOW, 8 + 2, 30, 6, 10) == 6 * 10 && pixels_of(VIEW_YELLOW, 8, 30, 224, 62) == 6 * 10 && seq_box_wrong(&q) == 0);
    q = seq_box_bar_model(16, 0, 113, 8);
    view_show(&q);
    check("GATE 4 steps: 55 pixels", pixels_of(VIEW_YELLOW, 8 + 2, 30, 55, 10) == 55 * 10 && pixels_of(VIEW_YELLOW, 8, 30, 224, 62) == 55 * 10 && seq_box_wrong(&q) == 0);
    q = seq_box_bar_model(16, 0, 0, 8);
    view_show(&q);
    check("GATE OFF: a thin bar of 2 pixels, a trig", pixels_of(VIEW_YELLOW, 8 + 2, 30, 2, 10) == 2 * 10 && pixels_of(VIEW_YELLOW, 8, 30, 224, 62) == 2 * 10 && seq_box_wrong(&q) == 0);
    q = seq_box_bar_model(16, 0, 1, 8);
    view_show(&q);
    check("the shortest gate (1/64 step) is 2 pixels too", pixels_of(VIEW_YELLOW, 8, 30, 224, 62) == 2 * 10 && seq_box_wrong(&q) == 0);
    q = seq_box_model(0, 16, 4, 0, 0);
    seq_box_set(&q, KICKSEQ_GATE, 127);
    view_show(&q);
    check("HITS 4 of 16 with a gate of 8 steps: each stops 1 pixel before the next hit's x (55 pixels: 56 to the next), the last at the loop's end (its 55 are at the box's right edge: 54 show)",
          pixels_of(VIEW_WHITE, 8 + 2, 30, 55, 10) == 55 * 10 && pixels_of(VIEW_YELLOW, 8 + 58, 30, 55, 10) == 55 * 10 && pixels_of(VIEW_YELLOW, 8 + 114, 30, 55, 10) == 55 * 10
          && pixels_of(VIEW_YELLOW, 8 + 170, 30, 54, 10) == 54 * 10 && pixels_of(VIEW_YELLOW, 8, 30, 224, 62) == (2 * 55 + 54) * 10 && seq_box_wrong(&q) == 0);
    q = seq_box_bar_model(16, 12, 127, 0);
    view_show(&q);
    check("the last hit of the loop (step 12, a gate of 8 steps): the bar stops at the loop's end, the box's right edge (54 pixels show of its 55), and goes no further (no piece on a row 2)",
          pixels_of(VIEW_YELLOW, 8 + 170, 30, 54, 10) == 54 * 10 && pixels_of(VIEW_YELLOW, 8, 30, 224, 62) == 54 * 10 && seq_box_wrong(&q) == 0);
    q = seq_box_bar_model(32, 28, 127, 28);
    view_show(&q);
    check("STEPS 32, the last hit on step 28, a gate of 8 steps: row 1's last 4 steps (the loop's end), 54 pixels, and nothing on a third row",
          pixels_of(VIEW_WHITE, 8 + 2 + 14 * 12, 30 + 15, 54, 10) == 54 * 10 && pixels_of(VIEW_YELLOW, 8, 30, 224, 62) == 0 && pixels_of(VIEW_WHITE, 8, 30, 224, 62) == 54 * 10 + 20 && seq_box_wrong(&q) == 0);
    q = seq_box_bar_model(16, 0, 127, 0);
    seq_box_set(&q, KICKSEQ_REST, 12);
    view_show(&q);
    check("the last hit of 4 steps before 12 rests, a gate of 8 steps: over the rests, to the end of its gate (111 pixels), the dots of the rests under it",
          pixels_of(VIEW_WHITE, 8 + 2, 30, 111, 10) == 111 * 10 && pixels_of(VIEW_DIM, 8 + 14 * 8 + 6, 30 + 11, 2, 2) == 4 && pixels_of(VIEW_DIM, 8 + 14 * 4 + 6, 30 + 11, 2, 2) == 4 && seq_box_wrong(&q) == 0);
    q = seq_box_bar_model(32, 14, 113, 20);
    view_show(&q);
    check("STEPS 32, a hit on step 14 and a gate of 4 steps: it runs to the end of row 0 (26 pixels in the 224) and goes on at x 2 of row 1 (27 pixels), 10 tall on each (13 less the dashes and 1)",
          pixels_of(VIEW_YELLOW, 8 + 198, 30, 26, 10) == 26 * 10 && pixels_of(VIEW_YELLOW, 8 + 2, 30 + 15, 27, 10) == 27 * 10 && pixels_of(VIEW_YELLOW, 8, 30, 224, 62) == (26 + 27) * 10
          && seq_box_wrong(&q) == 0);
    q = seq_box_bar_model(64, 62, 127, 62);
    view_show(&q);
    check("STEPS 64, a hit on step 62, a gate of 8 steps: row 3's 2 steps and no more (the loop ends; 26 of its 27 pixels show), 10 tall (13 less the dashes and 1), white: its hit is on the step now (62)",
          pixels_of(VIEW_WHITE, 8 + 2 + 14 * 14, 30 + 45, 26, 10) == 26 * 10 && pixels_of(VIEW_WHITE, 8, 30, 224, 62) == 26 * 10 + 20 && seq_box_wrong(&q) == 0);
    q = seq_box_bar_model(16, 0, 113, 3);
    view_show(&q);
    check("the dashes stay under a long bar: 1 pixel of night between the bar's foot and them, every step's dash at the row's foot, the step now's white (under the bar: the hit is on step 0, the step now 3)",
          pixels_of(VIEW_NIGHT, 8 + 2, 30 + 10, 55, 1) == 55 && pixels_of(VIEW_YELLOW, 8, 30 + 10, 224, 3) == 0 && pixels_of(VIEW_YELLOW, 8 + 2, 30, 55, 10) == 55 * 10
          && pixels_of(VIEW_DIM, 8, 30 + 11, 224, 2) == 15 * 20 && pixels_of(VIEW_WHITE, 8, 30 + 11, 224, 2) == 20);
    for (n = 0; n < 5u; n++) {                  /* white only when its hit is on the step now, as before: a gate of 4 steps on step 0 is white at step 0 alone, yellow at 2 though its gate holds */
        q = seq_box_bar_model(16, 0, 113, n * 2u);
        view_show(&q);
        same &= pixels_of(n == 0u ? VIEW_WHITE : VIEW_YELLOW, 8 + 2, 30, 55, 10) == 55 * 10 && seq_box_wrong(&q) == 0;
    }
    check("the bar of a gate of 4 steps on step 0 is white on step 0 alone, yellow on the steps after it", same);
    q = seq_box_bar_model(16, 0, 85, 1);
    view_show(&q);
    same = pixels_of(VIEW_WHITE, 8 + 2, 30, 13, 10) == 0 && pixels_of(VIEW_YELLOW, 8 + 2, 30, 13, 10) == 13 * 10;
    q.seq_count = 0;
    view_show(&q);
    check("a gate of exactly 1 step ends in its own step: white at step 0, not at step 1", same && pixels_of(VIEW_WHITE, 8 + 2, 30, 13, 10) == 13 * 10);
    q = seq_box_bar_model(16, 0, 71, 8);
    view_show(&q);
    check("redrawn bit by bit as drawn all at once", as_if_drawn_again(&q));
    q = seq_box_bar_model(32, 14, 113, 20);
    seq_box_set(&q, KICKSEQ_SHAPE, 106);
    seq_box_set(&q, KICKSEQ_DEPTH, 100);
    q.seq_layer = 2;
    view_show(&q);
    check("layer 3 over the bars: the same bars, the curve in turquoise over them", seq_box_wrong(&q) == 0 && pixels_of(VIEW_TURQUOISE, 8, 30, 224, 62) > 224 && as_if_drawn_again(&q));
    save(directory, "9y_seq_bars_wrap");
}
/* the box against the mock-up's, pixel by pixel, over many loops; and the loop of a branch */
static void seq_box_sweep_tests(void)
{
    static const uint8_t rest_of[4] = { 0, 2, 6, 14 }, curve_of[3] = { 64, 100, 20 }, gate_of[4] = { 0, 71, 113, 127 };
    static int32_t t[KICKSEQ_HITS_TOP], trunk[KICKSEQ_HITS_TOP];
    uint32_t steps, hits, c, h, count, hair = 0, drawn_ok = 1, found = 0, dice, a, b;
    view_model_t r;
    view_reset();
    for (steps = 1; steps <= 64u; steps = steps < 24u ? steps + 1u : steps * 3u / 2u > 64u && steps < 64u ? 64u : steps * 3u / 2u)
        for (hits = 0; hits <= 40u; hits += hits < 6u ? 1u : 17u)
            for (c = 0; c < 3u; c++) {
                r = seq_box_model(0, steps, hits, 1, steps / 2u);
                seq_box_set(&r, KICKSEQ_CURVE, curve_of[c]);
                seq_box_set(&r, KICKSEQ_GATE, gate_of[(steps + hits + c) % 4u]);      /* OFF, half a step, 4 steps, 10 steps: short, long, past the next hit and the loop's end */
                seq_box_set(&r, KICKSEQ_SHAPE, c == 1u ? 106 : 0);
                seq_box_set(&r, KICKSEQ_DEPTH, c == 1u ? 100 : 0);
                seq_box_set(&r, KICKSEQ_REST, steps > 8u ? rest_of[(steps + hits) % 4u] : 0);
                view_show(&r);
                drawn_ok &= seq_box_wrong(&r) == 0;
                count = seqlaw_loop(r.seq_value, 1u, t);
                for (h = 0; h < count; h++)
                    hair += (uint32_t)t[h] % 65536u > 65536u - 64u;
            }
    check("the box of every loop length from 1 to 64 steps with 0 to 40 hits, three curves, rests, four gates, a flat gate and a sine one: each of its 224 x 62 pixels is the mock-up's", drawn_ok);
    check("those sets have hits a hair before a step (LIN puts hit k of h a few 1/65536 early): their bar is on that step's row and white when it is the step now", hair > 0);
    r = seq_box_model(0, 16, 6, 0, 3);
    seq_box_set(&r, KICKSEQ_BRANCHES, 1);
    seq_box_set(&r, KICKSEQ_CURVE, 100);
    for (dice = 0; dice < 128u && !found; dice++) {
        seq_box_set(&r, KICKSEQ_DICE, dice);
        a = seqlaw_loop(r.seq_value, 0u, trunk);
        b = seqlaw_loop(r.seq_value, 1u, t);
        found = a == b && memcmp(trunk, t, a * sizeof trunk[0]);
    }
    check("a DICE that moves a hit in branch 2 is found", found);
    r.seq_count = 3;
    view_show(&r);
    drawn_ok = seq_box_wrong(&r) == 0;
    r.seq_count = 16 + 3;
    view_show(&r);
    check("BRANCHES 2: loop 0 is the trunk, loop 1 branch 2: each drawn from its own hits", drawn_ok && seq_box_wrong(&r) == 0);
}
/* PER BAR: a bar is 16 steps at 1/16, so a loop of 12 steps starts its next loop 12 steps into the bar: its curve is not the same */
static void seq_box_per_bar_test(void)
{
    static uint8_t first[62][224], second[62][224];
    uint32_t x, y, drawn_ok, differ;
    view_model_t r, s;
    r = seq_box_model(2, 12, 5, 0, 2);
    seq_box_set(&r, KICKSEQ_SHAPE, 106);
    seq_box_set(&r, KICKSEQ_CYCLES, 3);
    seq_box_set(&r, KICKSEQ_GATE, 71);
    seq_box_set(&r, KICKSEQ_DEPTH, 127);
    view_show(&r);
    drawn_ok = seq_box_wrong(&r) == 0;
    for (y = 0; y < 62u; y++)
        for (x = 0; x < 224u; x++)
            first[y][x] = screen[30 + y][8 + x] == view_ink[VIEW_INK_TURQUOISE];
    s = r;
    s.seq_count = 12 + 2;
    view_show(&s);
    drawn_ok &= seq_box_wrong(&s) == 0;
    for (y = 0; y < 62u; y++)
        for (x = 0; x < 224u; x++)
            second[y][x] = screen[30 + y][8 + x] == view_ink[VIEW_INK_TURQUOISE];
    differ = memcmp(first, second, sizeof first) != 0;
    check("PER BAR: loop 1 of 12 steps in a bar of 16 draws its curve from where the bar is, not from the start: each as the mock-up's, and not the same", drawn_ok && differ && as_if_drawn_again(&s));
}
/* layers 2 and 3: the gate curve over the bars (layer 2's since PHASE: Kevin's D1 of 2026-12-20, "curve also drawn on layer 2") */
static void seq_box_curve_tests(const char *directory)
{
    uint32_t n, drawn_ok;
    view_model_t r;
    view_reset();
    for (n = 0; n < 3u; n++) {                  /* layer 1 has no curve; layers 2 and 3 have it over the bars, in turquoise */
        r = seq_box_model(n, 16, 12, 0, 6);
        seq_box_set(&r, KICKSEQ_GRID, 4);
        seq_box_set(&r, KICKSEQ_SHAPE, 106);
        seq_box_set(&r, KICKSEQ_GATE, 71);
        seq_box_set(&r, KICKSEQ_DEPTH, 64);
        view_show(&r);
        drawn_ok = seq_box_wrong(&r) == 0;
        if (n < 1u) {
            check("layer 1: no turquoise in the box", drawn_ok && pixels_of(VIEW_TURQUOISE, 8, 30, 224, 62) == 0);
            continue;
        }
        check("layers 2 and 3 (D8, cell F; D1 of PHASE): the gate curve over the bars in turquoise, a sine of one turn a loop at DEPTH 64: a turquoise point in every column of the first row, none on the three rows past the loop, the bars of layer 1 under it",
              drawn_ok && pixels_of(VIEW_TURQUOISE, 8, 30, 224, 13) >= 224 && pixels_of(VIEW_TURQUOISE, 8, 30 + 13, 224, 49) == 0 && pixels_of(VIEW_YELLOW, 8, 30, 224, 62) > 400
              && first_column_of(VIEW_TURQUOISE, 8, 30, 1, 62) == 8 && last_column_of(VIEW_TURQUOISE, 8, 30, 224, 62) == 8 + 223 && as_if_drawn_again(&r));
        save(directory, n == 1u ? "9x_seq_box_layer2" : "9x_seq_box_layer3");
    }
    r = seq_box_model(2, 64, 24, 0, 22);
    seq_box_set(&r, KICKSEQ_SHAPE, 106);
    seq_box_set(&r, KICKSEQ_CYCLES, 5);
    seq_box_set(&r, KICKSEQ_GATE, 15);
    seq_box_set(&r, KICKSEQ_DEPTH, 64);
    view_show(&r);
    check("layer 3 at 64 steps (cell I): a part of the curve on each of the 4 rows, inside its row (13 high: none in the 2 pixels under each row, nor in the last 2 of the box)",
          seq_box_wrong(&r) == 0 && pixels_of(VIEW_TURQUOISE, 8, 30, 224, 62) > 4 * 200 && pixels_of(VIEW_TURQUOISE, 8, 30 + 60, 224, 2) == 0 && pixels_of(VIEW_TURQUOISE, 8, 30 + 13, 224, 2) == 0
          && pixels_of(VIEW_TURQUOISE, 8, 30 + 28, 224, 2) == 0 && pixels_of(VIEW_TURQUOISE, 8, 30 + 43, 224, 2) == 0 && as_if_drawn_again(&r));
    save(directory, "9x_seq_box_layer3_64");
    seq_box_set(&r, KICKSEQ_STEPS, 32);
    view_show(&r);
    check("layer 3 at 32 steps: the curve on the first two rows only, the last two night",
          seq_box_wrong(&r) == 0 && pixels_of(VIEW_TURQUOISE, 8, 30, 224, 28) > 2 * 200 && pixels_of(VIEW_NIGHT, 8, 30 + 30, 224, 32) == 224 * 32 && as_if_drawn_again(&r));
    seq_box_set(&r, KICKSEQ_STEPS, 64);
    seq_box_set(&r, KICKSEQ_GATE, 0);
    view_show(&r);
    check("GATE OFF: no curve at all", pixels_of(VIEW_TURQUOISE, 8, 30, 224, 62) == 0 && seq_box_wrong(&r) == 0 && as_if_drawn_again(&r));
    seq_box_set(&r, KICKSEQ_GATE, 15);
    seq_box_set(&r, KICKSEQ_DEPTH, 0);
    view_show(&r);
    check("DEPTH 0: the curve is flat, a line across the middle of each row", seq_box_wrong(&r) == 0 && pixels_of(VIEW_TURQUOISE, 8, 30 + 6, 224, 1) == 224);
    seq_box_set(&r, KICKSEQ_DEPTH, 64);
    r.seq_layer = 0;
    view_show(&r);
    r.seq_layer = 2;
    view_show(&r);
    check("layer 1 to layer 3: the curve comes, as drawn at once", pixels_of(VIEW_TURQUOISE, 8, 30, 224, 62) > 0 && seq_box_wrong(&r) == 0 && as_if_drawn_again(&r));
    r.seq_layer = 0;
    view_show(&r);
    check("... and goes at layer 1", pixels_of(VIEW_TURQUOISE, 8, 30, 224, 62) == 0 && as_if_drawn_again(&r));
    r.seq_layer = 2;
    seq_box_set(&r, KICKSEQ_PER, 1);
    view_show(&r);
    check("PER LOOP: the curve from the loop's start, as drawn at once", seq_box_wrong(&r) == 0 && as_if_drawn_again(&r));
    seq_box_per_bar_test();
}
/* PHASE (Kevin, 2026-12-20): layer 2 draws the curve as layer 3 does, and PHASE turns it: a sine of one turn a loop starts at the middle at PHASE 0 and at its top at PHASE 32 (90 degrees) */
static void seq_box_phase_tests(const char *directory)
{
    static uint16_t at_0[62][224];
    view_model_t r = seq_box_model(1, 16, 12, 0, 6);
    uint32_t y, moved = 0;
    seq_box_set(&r, KICKSEQ_GRID, 4);
    seq_box_set(&r, KICKSEQ_SHAPE, 106);
    seq_box_set(&r, KICKSEQ_GATE, 71);
    seq_box_set(&r, KICKSEQ_DEPTH, 64);
    view_reset();
    view_show(&r);
    for (y = 0; y < 62u; y++)
        memcpy(at_0[y], &screen[30 + y][8], sizeof at_0[y]);
    check("layer 2 at PHASE 0: the curve starts at the middle of the row, drawn as the oracle's", seq_box_wrong(&r) == 0 && pixels_of(VIEW_TURQUOISE, 8, 30, 1, 5) == 0
          && pixels_of(VIEW_TURQUOISE, 8, 30 + 5, 1, 3) > 0);
    r.seq_layer = 2;
    view_show(&r);
    for (y = 0; y < 62u; y++)
        moved += memcmp(at_0[y], &screen[30 + y][8], sizeof at_0[y]) != 0;
    check("layer 3 at PHASE 0 draws the same box as layer 2", moved == 0 && seq_box_wrong(&r) == 0);
    r.seq_layer = 1;
    seq_box_set(&r, KICKSEQ_PHASE, 32);
    view_show(&r);
    for (y = 0, moved = 0; y < 62u; y++)
        moved += memcmp(at_0[y], &screen[30 + y][8], sizeof at_0[y]) != 0;
    check("layer 2 at PHASE 32 (90 degrees): the pixels are not those of PHASE 0, the curve starts at its top, as the oracle's (seqlaw_place), and as if drawn at once",
          moved > 0 && seq_box_wrong(&r) == 0 && pixels_of(VIEW_TURQUOISE, 8, 30, 1, 5) > 0 && pixels_of(VIEW_TURQUOISE, 8, 30 + 5, 1, 3) == 0 && as_if_drawn_again(&r));
    save(directory, "9x_seq_box_layer2_phase32");
    seq_box_set(&r, KICKSEQ_PHASE, 0);
    view_show(&r);
    check("PHASE back to 0: the box of PHASE 0 again, the bit by bit drawing the same as all at once", seq_box_wrong(&r) == 0 && pixels_of(VIEW_TURQUOISE, 8, 30, 1, 5) == 0 && as_if_drawn_again(&r));
}
static void seq_box_tests(const char *directory)
{
    seq_box_shape_tests();
    seq_box_bar_tests(directory);
    seq_box_sweep_tests();
    seq_box_curve_tests(directory);
    seq_box_phase_tests(directory);
}

/* ---- the mixer's screen: fills and no contours (T-032 part 3; Kevin, 2026-12-22: "change the color of the controls, the handles, to the same color as the buttons I set, the same color as the
 * knobs in the background, in all the channels"; "in normal, set a background color and remove the contour, that will make less lines, same for the top icons"; his D9: "FULL, with my two
 * fixes") ---- */
static int lum(uint16_t colour)                 /* the brightness of an RGB565 colour, 0 .. 255 */
{
    return ((colour >> 11) * 8 * 30 + (colour >> 5 & 63) * 4 * 59 + (colour & 31) * 8 * 11) / 100;
}
static int ring_is(int x, int y, int w, int h, uint16_t colour)     /* every pixel on the border of the box is `colour`: no frame of another one */
{
    return pixels_of(colour, x, y, w, 1) == w && pixels_of(colour, x, y + h - 1, w, 1) == w && pixels_of(colour, x, y, 1, h) == h && pixels_of(colour, x + w - 1, y, 1, h) == h;
}
static int strip_ring_is(uint32_t c, uint16_t fill)
{
    return ring_is((int)VIEW_STRIP_X(c), (int)VIEW_STRIP_Y, (int)VIEW_STRIP_W, (int)VIEW_STRIP_H, fill);
}
static uint16_t strip_fill(uint32_t c)          /* the fill of strip c: its corner (no frame there) */
{
    return screen[VIEW_STRIP_Y][VIEW_STRIP_X(c)];
}
static int handle_at(uint32_t c, int y)         /* strip c has a level handle (13 x 5, one colour that is not its fill) with its top at row y */
{
    int x = (int)VIEW_STRIP_X(c) + 5;
    return pixels_of(screen[y][x], x, y, 13, 5) == 65 && screen[y][x] != strip_fill(c);
}
/* the smallest brightness gap between the PRE or POST text of strip c and its fill, or -1 with no text */
static int text_gap(uint32_t c)
{
    int x = (int)VIEW_STRIP_X(c), y = (int)(VIEW_STRIP_Y + VIEW_STRIP_H) - 10, i, j, gap = 255, seen = 0;
    for (j = 0; j < 7; j++)
        for (i = 0; i < (int)VIEW_STRIP_W; i++)
            if (screen[y + j][x + i] != strip_fill(c)) {
                int g = lum(screen[y + j][x + i]) - lum(strip_fill(c));
                gap = (g < 0 ? -g : g) < gap ? (g < 0 ? -g : g) : gap;
                seen++;
            }
    return seen ? gap : -1;
}
static view_model_t mixer_fixture(void)         /* the mixer, all six heard, every value at its start, no channel open, the selection of a start; OP2's level on 0 dB */
{
    view_model_t m = plain();
    uint32_t c, p;
    m.page = PANEL_MIXER;
    m.selected = DRONE_VOICES;
    m.mixer_pick = MIXER_PICK_START;
    m.voices_heard = 0x3Fu;
    for (c = 0; c < PANEL_CHANNELS; c++)
        for (p = 0; p < MIXER_NVALUE; p++)
            m.mixer[c][p] = mixer_spec[p].start;
    m.mixer[1][MIXER_LEVEL] = DRONE_FADER_UNITY;
    return m;
}
#define LOCK_X(n, text) (8 + (n) * 58 + (int)font_text_width(text, 2) + 4 + 16)     /* the padlock's place in the row's value n (its text first, "DB", then it) */
#define LOCK_Y ((int)VIEW_MIXER_ROW_Y + 12)
#define LOCK_PIXELS 74                          /* the white pixels of the padlock's nine rectangles: 10 (top) + 6 + 6 (legs) + 52 (body less its keyhole) */
static int lock_is_at(int n, const char *text)  /* the DJ filter's padlock is by the value of knob n */
{
    return pixels_of(VIEW_WHITE, LOCK_X(n, text), LOCK_Y, 9, 11) == LOCK_PIXELS;
}
/* how many of the four values of the row have the padlock by them, `text` being the four value texts as drawn (the padlock follows its own value's text) */
static int locks_drawn(const char *t0, const char *t1, const char *t2, const char *t3)
{
    const char *const text[4] = { t0, t1, t2, t3 };
    int n, count = 0;
    for (n = 0; n < 4; n++)
        count += lock_is_at(n, text[n]);
    return count;
}
/* no channel open: the strips, the row, the DUCK bar, the slots, the selection */
static void mixer_strip_tests(void)
{
    view_model_t m = mixer_fixture(), q;
    uint32_t c;
    int ok;
    const int duck_ink_gap = 50;                /* the brightness gap that keeps a night bar apart from its slot */
    const int text_min_gap = 70;                /* the brightness gap that keeps PRE / POST apart from the fill: set after measuring, the weakest is night on KNOB4's pink (79); a muted strip's was under 30 */
    view_reset();
    view_show(&m);
    /* ---- no channel open: the strips the knobs hold are filled in the knob's colour, the others have the calm fill; no frame on any ---- */
    ok = 1;
    for (c = 0; c < PANEL_CHANNELS; c++)
        ok &= strip_ring_is(c, c == 0 ? knob_scaled(0, 255) : c == 1 ? knob_scaled(1, 255) : c == 2 ? knob_scaled(2, 255) : c == MIXER_KICK ? knob_scaled(3, 255) : VIEW_FAINT);
    check("no channel open, the selection of a start: OP1, OP2, OP3 and the kick are filled in KNOB1 to KNOB4's colours, OP4 and OP5 in the calm fill; the whole border of each strip is that fill: no frame",
          ok && VIEW_FAINT != VIEW_DIM && pixels_of(VIEW_DIM, 0, 74, 240, 90) == 0 && pixels_of(VIEW_YELLOW, 0, 74, 240, 90) == 0);
    ok = 1;
    for (c = 0; c < PANEL_CHANNELS; c++) {      /* the controls: night on a strip a knob holds, white on the others (OP2's handle is at 0 dB, higher than the others', at their start) */
        int x0 = (int)VIEW_STRIP_X(c), handle = c == 1 ? 109 : 127;
        uint16_t ink = c < 3u || c == MIXER_KICK ? VIEW_NIGHT : VIEW_WHITE;
        ok &= pixels_of(ink, x0 + 5, handle, 13, 5) == 65 && pixels_of(ink, x0 + 15, 80, 4, 7) == 28 && pixels_of(ink, x0 + 22, 120, 3, 28) == 84 && pixels_of(ink, x0 + 27, 120, 3, 28) == 84;
    }
    check("no channel: a held strip's handle, pan mark and two send bars are night, a strip no knob holds has them white", ok);
    m.voices_heard = 0x3Fu & ~(1u << 2) & ~(1u << 4);       /* OP3 (held by KNOB3) and OP5 (no knob) are muted */
    view_show(&m);
    ok = lum(strip_fill(2)) < lum(knob_scaled(2, 255)) * 7 / 10 && lum(strip_fill(2)) > lum(VIEW_NIGHT) + 20 && lum(strip_fill(4)) < lum(VIEW_FAINT)
        && strip_ring_is(2, strip_fill(2)) && strip_ring_is(4, strip_fill(4)) && strip_fill(2) != knob_scaled(2, 255) && strip_fill(4) != VIEW_FAINT;
    check("a muted strip is dim: a held one is a dark form of its knob's colour, one no knob holds a dark form of the calm fill; both still have no frame", ok);
    for (c = 0; c < PANEL_CHANNELS; c++)
        ok &= text_gap(c) >= text_min_gap;
    check("PRE and POST stay readable on every strip, muted or not, held by a knob or not (a gap of 70 in brightness at least: the weakest is night on KNOB4's pink, 79; a muted strip's was under 30), no channel open", ok);
    m.voices_heard = 0x3Fu;
    /* ---- a knob's name in the row is in its colour ---- */
    view_show(&m);
    check("no channel: the names OP1, OP2, OP3 and KICK are in KNOB1 to KNOB4's colours",
          pixels_of(knob_scaled(0, 255), 8, 166, 56, 7) == (int)glyph_pixels("OP1") && pixels_of(knob_scaled(1, 255), 66, 166, 56, 7) == (int)glyph_pixels("OP2")
          && pixels_of(knob_scaled(2, 255), 124, 166, 56, 7) == (int)glyph_pixels("OP3") && pixels_of(knob_scaled(3, 255), 182, 166, 56, 7) == (int)glyph_pixels("KICK"));
    check("and after each value in dB a small DB, in lilac (OP2's 0 dB: its 0, then DB)", pixels_of(VIEW_LILAC, 66 + (int)font_text_width("0", 2) + 4, 184, 12, 7) == (int)glyph_pixels("DB"));
    /* ---- the DUCK's bar: white on the turquoise strip (KNOB2's), turquoise elsewhere ---- */
    q = m;
    q.duck_amount[0] = 31;
    q.duck_amount[1] = 31;
    q.duck_amount[3] = 31;
    view_show(&q);
    {
        int bar = 3 * duck_tall(64, 31) + 12, bar_on_127 = 3 * duck_tall(127, 31) + 12;
        check("DUCK's bar: white on OP2's turquoise strip (nothing else there is white), turquoise on a violet strip and on a strip no knob holds",
              pixels_of(VIEW_WHITE, (int)VIEW_STRIP_X(1), 76, 34, 86) == bar_on_127 && pixels_of(VIEW_TURQUOISE, (int)VIEW_STRIP_X(0), 76, 34, 86) == bar
              && pixels_of(VIEW_TURQUOISE, (int)VIEW_STRIP_X(3), 76, 34, 86) == bar && as_if_drawn_again(&q));
    }
    /* ---- a night bar does not merge with the slot it is in, on any of the four knob colours ---- */
    ok = 1;
    for (c = 0; c < 3u; c++)
        ok &= lum(screen[VIEW_STRIP_Y + 20][VIEW_STRIP_X(c) + 22]) - lum(VIEW_NIGHT) >= duck_ink_gap;
    ok &= lum(screen[VIEW_STRIP_Y + 20][VIEW_STRIP_X(MIXER_KICK) + 22]) - lum(VIEW_NIGHT) >= duck_ink_gap;
    check("the empty part of a send bar (its slot) is lighter than the night bar by 50 in brightness at least on all four knobs' strips", ok);
    /* ---- the selection moves: a strip loses the fill of its knob, another takes it, nothing stale ---- */
    q = m;
    q.mixer_pick = 1u << 1 | 1u << 3 | 1u << 4;
    watch();
    view_show(&q);
    check("the selection changes alone to OP2, OP4, OP5: OP1, OP3 and the kick lose their fill, OP2 keeps KNOB1's (violet) and the others take KNOB2 and KNOB3; drawn as if all at once",
          strip_ring_is(0, VIEW_FAINT) && strip_ring_is(1, knob_scaled(0, 255)) && strip_ring_is(3, knob_scaled(1, 255)) && strip_ring_is(4, knob_scaled(2, 255))
          && strip_ring_is(2, VIEW_FAINT) && strip_ring_is(5, VIEW_FAINT) && top_drawn >= 76 && bottom_drawn <= 191 && as_if_drawn_again(&q));
}
/* the padlock (FILTER's) by a level locked on 0 dB */
static void mixer_lock_tests(const char *directory)
{
    view_model_t m = mixer_fixture(), q;
    view_reset();
    view_show(&m);
    /* ---- the padlock (FILTER's) by the value of the knob that holds a level locked on 0 dB: only a knob of this page ---- */
    check("no bit of level_locked set: no padlock by any value", locks_drawn("-12", "0", "-12", "-12") == 0);
    q = m;
    q.level_locked = 1u << 1;
    watch();
    view_show(&q);
    check("OP2's level locked (it is KNOB2's): the padlock is by its 0 dB, white, whole; the row only is drawn again; none by another knob", locks_drawn("-12", "0", "-12", "-12") == 1 && lock_is_at(1, "0") && top_drawn >= 166 && bottom_drawn <= 191 && as_if_drawn_again(&q));
    save(directory, "11_mixer_lock");
    q.level_locked = 1u << 3;
    view_show(&q);
    check("OP4's locked, but no knob holds OP4's level (the selection is OP1, OP2, OP3, the kick): no padlock, the old one gone", locks_drawn("-12", "0", "-12", "-12") == 0 && as_if_drawn_again(&q));
    q.level_locked = 1u << 1 | 1u << MIXER_KICK | 1u << 6;
    view_show(&q);
    check("bits past the voices (the kick's, a bit no strip has) draw no padlock of their own: only OP2's", locks_drawn("-12", "0", "-12", "-12") == 1 && lock_is_at(1, "0") && as_if_drawn_again(&q));
    q = m;
    q.level_locked = 1u << 1;
    q.duck_held = 1;
    view_show(&q);
    check("OCT- held: KNOB2 holds OP2's DUCK, not its level: no padlock", locks_drawn("-12", "OFF", "-12", "-12") == 0 && as_if_drawn_again(&q));
    q = m;
    q.level_locked = 1u << 1;
    q.mixer_pick = 1u << 1;
    view_show(&q);
    check("the selection of OP2 alone: its padlock goes to KNOB1's place (x 8)", lock_is_at(0, "0") && as_if_drawn_again(&q));
}
/* a channel open, and a muted strip: the controls in the knobs' colours, PRE and POST readable */
static void mixer_channel_tests(void)
{
    view_model_t m = mixer_fixture(), q;
    uint32_t c, k;
    int ok;
    const int text_min_gap = 70;                /* the brightness gap that keeps PRE / POST apart from the fill: set after measuring, the weakest is night on KNOB4's pink (79); a muted strip's was under 30 */
    view_reset();
    view_show(&m);
    /* ---- a channel open: every strip's controls in the knobs' colours, the open strip and its key in the open fill, the row's names in the knobs' colours ---- */
    q = m;
    q.channel = 2;
    q.selected = 1;
    watch();
    view_show(&q);
    ok = 1;
    for (c = 0; c < PANEL_CHANNELS; c++) {
        int x0 = (int)VIEW_STRIP_X(c);
        ok &= strip_ring_is(c, c == 1 ? VIEW_OPEN : VIEW_FAINT) && pixels_of(knob_scaled(0, 255), x0 + 5, c == 1 ? 109 : 127, 13, 5) == 65 && pixels_of(knob_scaled(3, 255), x0 + 15, 80, 4, 7) == 28
              && pixels_of(knob_scaled(1, 255), x0 + 22, 120, 3, 28) == 84 && pixels_of(knob_scaled(2, 255), x0 + 27, 120, 3, 28) == 84;
    }
    check("a channel open (OP2): its strip has the open fill, the five others the calm one, no frame; in every strip the level handle is violet, the pan mark pink, send 1 turquoise, send 2 yellow",
          ok && pixels_of(VIEW_YELLOW, 0, 74, 240, 90) == 0);
    check("the open fill is clearly lighter than the calm fill: twice the brightness step of the first mock-up's (0x4A0F), and in no other palette role",
          lum(VIEW_OPEN) - lum(VIEW_FAINT) >= 2 * (lum(0x4A0F) - lum(VIEW_FAINT)) && VIEW_OPEN != VIEW_DIM && VIEW_OPEN != VIEW_LILAC && VIEW_OPEN != VIEW_FAINT);
    check("the row's names are in the knobs' colours: LEVEL violet, SEND 1 turquoise, SEND 2 yellow, PAN pink",
          pixels_of(knob_scaled(0, 255), 8, 166, 56, 7) == (int)glyph_pixels("LEVEL") && pixels_of(knob_scaled(1, 255), 66, 166, 56, 7) == (int)glyph_pixels("SEND 1")
          && pixels_of(knob_scaled(2, 255), 124, 166, 56, 7) == (int)glyph_pixels("SEND 2") && pixels_of(knob_scaled(3, 255), 182, 166, 56, 7) == (int)glyph_pixels("PAN"));
    check("its key (OP2) is in the open fill, the others white; no frame on any; the digits dark", ring_is((int)VIEW_STRIP_X(1), (int)VIEW_MIXER_OP_Y, 34, 16, VIEW_OPEN)
          && ring_is((int)VIEW_STRIP_X(0), (int)VIEW_MIXER_OP_Y, 34, 16, VIEW_WHITE) && pixels_of(VIEW_YELLOW, 0, 193, 240, 20) == 0 && as_if_drawn_again(&q));
    q.level_locked = 1u << 1;
    view_show(&q);
    check("channel open on OP2, its level locked: the padlock is by KNOB1's value (LEVEL)", lock_is_at(0, "0") && as_if_drawn_again(&q));
    q.level_locked = 1u << 2;
    view_show(&q);
    check("channel open on OP2, OP3's level locked: no knob holds OP3's level now: no padlock", locks_drawn("0", "-12", "-12", "0") == 0 && as_if_drawn_again(&q));
    q.level_locked = 0;
    q.duck_held = 1;
    q.duck_amount[1] = 31;
    view_show(&q);
    check("channel open, OCT- held: the name of KNOB1 stays turquoise (DUCK's colour), the others in their knobs' colours", pixels_of(VIEW_TURQUOISE, 8, 166, 56, 7) == (int)glyph_pixels("DUCK")
          && pixels_of(knob_scaled(1, 255), 66, 166, 56, 7) == (int)glyph_pixels("SEND 1") && as_if_drawn_again(&q));
    /* ---- muted, with a channel open: dim fill and dim controls, PRE and POST readable; the OP box pink ---- */
    q = m;
    q.channel = 2;
    q.selected = 1;
    q.voices_heard = 0x3Fu & ~(1u << 1) & ~(1u << 3);       /* OP2 (open) and OP4 muted */
    view_show(&q);
    ok = lum(strip_fill(1)) < lum(VIEW_OPEN) * 7 / 10 && lum(strip_fill(3)) < lum(VIEW_FAINT) && lum(strip_fill(1)) >= lum(strip_fill(3)) && strip_ring_is(1, strip_fill(1))
        && strip_ring_is(3, strip_fill(3));
    /* what is true, measured: a muted open strip is (6, 11, 13) in RGB565 parts, a heard calm one (6, 9, 13): the open signal of a muted strip is its key's fill, the strip's own is nearly gone */
    check("channel open, OP2 (open) and OP4 muted: both fills dim, the open one not darker than OP4's (muted and calm); no frame", ok);
    ok = 1;
    for (c = 0; c < PANEL_CHANNELS; c++)
        ok &= text_gap(c) >= text_min_gap;
    check("channel open, two strips muted: PRE and POST readable on all six (a gap of 70 in brightness at least)", ok);
    check("a muted voice's key is a pink box, no frame; the open one (muted too) keeps the open fill with its digit in pink",
          ring_is((int)VIEW_STRIP_X(3), (int)VIEW_MIXER_OP_Y, 34, 16, VIEW_PINK) && ring_is((int)VIEW_STRIP_X(1), (int)VIEW_MIXER_OP_Y, 34, 16, VIEW_OPEN)
          && pixels_of(VIEW_PINK, (int)VIEW_STRIP_X(1) + 4, (int)VIEW_MIXER_OP_Y + 1, 26, 14) > 20 && as_if_drawn_again(&q));
    /* PRE and POST on a muted strip that each of the four knobs holds in turn (a start's selection: OP1, OP2, OP3, the kick), no channel */
    ok = 1;
    for (k = 0; k < 4u; k++) {
        uint32_t strip = k == 3u ? MIXER_KICK : k;
        q = m;
        q.voices_heard = 0x3Fu & ~(1u << strip);
        view_show(&q);
        ok &= strip_fill(strip) != knob_scaled(k, 255) && lum(strip_fill(strip)) < lum(knob_scaled(k, 255)) && text_gap(strip) >= text_min_gap;
        q.post[strip] = 1;
        view_show(&q);
        ok &= text_gap(strip) >= text_min_gap;
    }
    check("a muted strip that KNOB1 to KNOB4 holds in turn: dim in its knob's colour, PRE and POST readable on each of the four", ok);
}
/* the end of the chain's row: icons with no frame */
static void mixer_row_tests(const char *directory)
{
    view_model_t m = mixer_fixture(), q;
    uint32_t k;
    int ok, x;
    view_reset();
    view_show(&m);
    /* ---- the end of the chain's row: icons with no frame, the open module's in the open fill; on the mixer and on another page ---- */
    for (x = 0; x < 2; x++) {
        uint32_t cell;
        q = m;
        q.page = x ? PANEL_DELAY : PANEL_MIXER;
        view_reset();
        view_show(&q);
        ok = 1;
        for (cell = 0; cell < VIEW_EOC_CELLS; cell++)
            ok &= ring_is(eoc_x((int)cell), (int)VIEW_CELL_Y, (int)VIEW_CELL_W, (int)VIEW_CELL_H, cell == (x ? VIEW_EOC_DELAY : VIEW_EOC_MIX) ? VIEW_OPEN : VIEW_FAINT)
                  && pixels_of(VIEW_WHITE, eoc_x((int)cell) + 4, (int)VIEW_CELL_Y + 4, 20, 18) > 8;
        check(x ? "the delay's page: the seven icons of the row have no frame, the delay's in the open fill, the others in the calm one, each with its white picture"
                : "the mixer: the seven icons of the row have no frame, MIX's in the open fill, the others in the calm one, each with its white picture",
              ok && pixels_of(VIEW_YELLOW, 8, (int)VIEW_CELL_Y - 4, 224, (int)VIEW_CELL_H + 4) == 0 && pixels_of(VIEW_DIM, 8, (int)VIEW_CELL_Y, 224, (int)VIEW_CELL_H) == 0 && as_if_drawn_again(&q));
        save(directory, x ? "11_eoc_row_delay" : "11_eoc_row_mixer");
    }
    for (k = PANEL_DUCK; k <= PANEL_COMP; k++) {   /* every other page of the row reads the same */
        uint32_t at = k == PANEL_DUCK ? VIEW_EOC_DUCK : VIEW_EOC_DUCK + k - PANEL_DUCK;
        q = m;
        q.page = (uint8_t)k;
        view_reset();
        view_show(&q);
        check("each other page of the row: its icon in the open fill, no frame", ring_is(eoc_x((int)at), (int)VIEW_CELL_Y, (int)VIEW_CELL_W, (int)VIEW_CELL_H, VIEW_OPEN)
              && ring_is(eoc_x(VIEW_EOC_MIX), (int)VIEW_CELL_Y, (int)VIEW_CELL_W, (int)VIEW_CELL_H, VIEW_FAINT));
    }
}
/* any values: nothing outside the screen */
static void mixer_fuzz_tests(void)
{
    view_model_t m = mixer_fixture(), q;
    view_reset();
    view_show(&m);
    /* ---- any values, any selection, any lock, any channel: nothing outside the screen ---- */
    outside = 0;
    {
        uint32_t seed = 77;
        int i;
        q = m;
        for (i = 0; i < 3000; i++) {
            uint32_t p;
            seed = seed * 1664525u + 1013904223u;
            q.channel = (uint8_t)(seed >> 6 & 7u);
            q.mixer_pick = (uint8_t)(seed >> 9);
            q.level_locked = (uint8_t)(seed >> 17);
            q.duck_held = (uint8_t)(seed >> 25 & 1u);
            q.voices_heard = (uint8_t)(seed >> 3);
            for (p = 0; p < PANEL_CHANNELS * MIXER_NVALUE; p++)
                q.mixer[p / MIXER_NVALUE][p % MIXER_NVALUE] = (uint8_t)(seed >> (p % 24u + 8u));
            view_show(&q);
        }
        check("any selection, any lock, any channel and any values: nothing drawn outside the screen", !outside);
        q.channel = 0;
        q.mixer_pick = MIXER_PICK_START;
        view_show(&q);
    }
}
static void mixer_screen_tests(const char *directory)
{
    mixer_strip_tests();
    mixer_lock_tests(directory);
    mixer_channel_tests();
    mixer_row_tests(directory);
    mixer_fuzz_tests();
}
int main(int argc, char **argv)
{
    const char *directory = argc > 1 ? argv[1] : 0;
    view_model_t m = plain();
    char text[24];                              /* as view_bank_value_line's: "SHAPE SOFT RANDOM" */
    uint32_t i, r = 12345;
    int low_edge;

    view_note_text(text, 42);
    check("pitch 42 is F#2", same(text, "F#2"));
    view_note_text(text, 60);
    check("pitch 60 is C4", same(text, "C4"));
    view_note_text(text, 1);
    check("the lowest octave is -1", same(text, "C#-1"));
    view_fine_text(text, 64);
    check("fine in tune is +0", same(text, "+0"));
    view_fine_text(text, 0);
    check("fine at the bottom is -64", same(text, "-64"));
    check("the cutoff's frequency is the engine's: 20 Hz, an octave every 15 steps",
          view_cutoff_hz(0) == 20 && view_cutoff_hz(15) == 40 && view_cutoff_hz(90) == 1280 && view_cutoff_hz(127) > 7000);
    view_hz_text(text, 640);
    check("below 1 kHz: the hertz", same(text, "640"));
    view_hz_text(text, 1280);
    check("above: kilohertz with one decimal", same(text, "1.3K"));
    view_time_text(text, 5);
    check("a short time in milliseconds", same(text, "5 MS"));
    view_time_text(text, 310);
    check("a time in seconds with one decimal", same(text, "0.3 S"));
    view_time_text(text, 30000);
    check("a long time in whole seconds", same(text, "30 S"));
    check("the fade's time is the engine's: 5 ms .. 6 s", view_fade_ms(0) <= 5 && view_fade_ms(127) > 5900 && view_fade_ms(127) < 6200);
    check("an LFO's time is the engine's: 40 is about 6 s", view_lfo_ms(40) > 6000 && view_lfo_ms(40) < 6500 && view_lfo_ms(0) > 62000);
    check("the decay's time is the engine's: 0.3 s .. 30 s, 64 is 3 s",
          view_decay_ms[0] == 300 && view_decay_ms[127] == 30000 && view_decay_ms[64] > 3000 && view_decay_ms[64] < 3100);

    view_reset();
    watch();
    view_show(&m);
    check("the first time, it draws", draws > 50 && top_drawn == 0);
    check("the selected voice's name is in a white box at the top left", pixels_of(VIEW_WHITE, 8, 4, 40, 18) > 300);
    save(directory, "1_patch");
    watch();
    view_show(&m);
    check("nothing changed: nothing is drawn", draws == 0);

    m.voices_heard = 0;
    view_show(&m);
    check("no voice on: the voices' boxes are outlines", pixels_of(VIEW_WHITE, 8, 212, 224, 18) == 0 && pixels_of(VIEW_DIM, 8, 212, 224, 18) > 300);
    m.voices_heard = 1;
    view_show(&m);
    check("the first voice on: its box is filled", pixels_of(VIEW_WHITE, BOX_X(0), 212, BOX_W, 18) > BOX_FILLED && pixels_of(VIEW_WHITE, BOX_X(1), 212, 232 - BOX_X(1), 18) == 0);
    m.voices_heard = 0x1F | 1u << MIXER_KICK;
    m.selected = 2;
    view_show(&m);
    {
        int boxes_ok = 1;
        for (i = 0; i < VIEW_BOXES; i++)
            boxes_ok &= pixels_of(VIEW_WHITE, BOX_X(i), 212, BOX_W, 18) > BOX_FILLED && (i + 1u == VIEW_BOXES || pixels_of(VIEW_NIGHT, BOX_X(i) + BOX_W, 212, 4, 18) == 4 * 18);
        check("five voices and the kick: six boxes of one width across the row, 34 wide, with a gap of 4 between them", boxes_ok && VIEW_BOXES == 6u && BOX_W == 34
              && BOX_X(5) + BOX_W == 232 && pixels_of(VIEW_WHITE, 0, 212, 8, 18) == 0 && pixels_of(VIEW_WHITE, 232, 212, 8, 18) == 0);
    }
    check("the selected voice has the yellow mark under its box", pixels_of(VIEW_YELLOW, BOX_X(2), 232, BOX_W, 4) == BOX_W * 4
          && pixels_of(VIEW_YELLOW, 0, 232, BOX_X(2), 4) == 0 && pixels_of(VIEW_YELLOW, BOX_X(3), 232, 240 - BOX_X(3), 4) == 0);
    save(directory, "2_voices");
    m.voices_heard = 0x1F;
    view_show(&m);
    check("the kick muted: its box, the sixth, is an outline", pixels_of(VIEW_WHITE, BOX_X(5), 212, BOX_W, 18) < 60 && pixels_of(VIEW_DIM, BOX_X(5), 212, BOX_W, 18) > 100);
    m.voices_heard = 0x18;
    m.selected = 4;
    view_show(&m);
    check("OP4 and OP5 heard alone: their boxes, the fourth and the fifth, filled, the others outlines; OP5 selected: the yellow mark under the fifth",
          pixels_of(VIEW_WHITE, BOX_X(3), 212, BOX_W, 18) > BOX_FILLED && pixels_of(VIEW_WHITE, BOX_X(4), 212, BOX_W, 18) > BOX_FILLED
          && pixels_of(VIEW_WHITE, 0, 212, BOX_X(3), 18) == 0 && pixels_of(VIEW_WHITE, BOX_X(5), 212, BOX_W, 18) == 0
          && pixels_of(VIEW_YELLOW, BOX_X(4), 232, BOX_W, 4) == BOX_W * 4 && pixels_of(VIEW_YELLOW, 0, 232, BOX_X(4), 4) == 0 && as_if_drawn_again(&m));
    save(directory, "2b_voices_op4_op5");
    watch();
    view_show(&m);
    check("shown again with nothing new: nothing is drawn", draws == 0);
    m = plain();

    /* ---- the end of the chain ---- */
    m.page = PANEL_REVERB;
    m.touched = PANEL_ENC_VALUES + 1;
    view_show(&m);
    check("the end of the chain: its effects and OUT in a row, the cursor on the open one",
          ring_is(eoc_x(VIEW_EOC_REVERB), 35, 28, 26, VIEW_OPEN) && ring_is(eoc_x(VIEW_EOC_DELAY), 35, 28, 26, VIEW_FAINT)
          && ring_is(eoc_x(VIEW_EOC_COMP), 35, 28, 26, VIEW_FAINT) && pixels_of(VIEW_WHITE, eoc_x(VIEW_EOC_OUT), 35, 28, 26) > 10);
    check("EOC in the voice's place", pixels_of(VIEW_NIGHT, 8, 4, 40, 18) > 60 && pixels_of(VIEW_WHITE, 8, 4, 40, 18) > 400);
    i = (uint32_t)picture_ink();
    check("the reverb's page: its tail, and the value turned last in white", i > 100 && pixels_of(VIEW_WHITE, 128, 104 + 18, 104, 14) > 50
          && pixels_of(VIEW_WHITE, 128, 104, 104, 14) == 0);
    save(directory, "5_eoc_reverb");
    m.reverb[DRONE_REVERB_DECAY] = 127;
    view_show(&m);
    check("a longer decay: a longer tail", (uint32_t)picture_ink() > i + i / 2);
    m.block[0] = panel_block_new(DRONE_BLOCK_FX);
    view_show(&m);
    check("a patch has an FX block: the reverb's page is as ever, no voice's name and its values not dim",
          pixels_of(VIEW_YELLOW, 128, 80, 104, 14) == 0 && pixels_of(VIEW_WHITE, 128, 104 + 18, 104, 14) > 50);
    m.block[0].type = DRONE_BLOCK_NONE;

    m.page = PANEL_DELAY;
    m.touched = PANEL_ENC_VALUES;
    m.delay[DRONE_DELAY_REPEATS] = 0;
    view_show(&m);
    i = (uint32_t)picture_ink();
    check("the delay's page: the cursor on it, the sound that goes in as one bar", ring_is(eoc_x(VIEW_EOC_DELAY), 35, 28, 26, VIEW_OPEN)
          && ring_is(eoc_x(VIEW_EOC_REVERB), 35, 28, 26, VIEW_FAINT) && i > 50);
    m.delay[DRONE_DELAY_REPEATS] = 100;
    view_show(&m);
    check("repeats: more bars", (uint32_t)picture_ink() > 2 * i);
    save(directory, "14_eoc_delay");
    i = (uint32_t)picture_ink();
    m.delay[DRONE_DELAY_TIME] = 255;
    view_show(&m);
    check("a longer time: the bars further apart", (uint32_t)picture_ink() < i);

    m.page = PANEL_COMP;
    m.comp[DRONE_COMP_THRESHOLD] = 64;
    m.comp[DRONE_COMP_RATIO] = 0;
    view_show(&m);
    check("the compressor's page: ratio 1, the line goes straight to the top", ring_is(eoc_x(VIEW_EOC_COMP), 35, 28, 26, VIEW_OPEN)
          && pixels_of(VIEW_WHITE, 10, 104, 108, 16) > 20);
    m.comp[DRONE_COMP_RATIO] = 127;
    view_show(&m);
    check("the ratio at the top: flat above the threshold", pixels_of(VIEW_WHITE, 10, 104, 108, 16) == 0 && pixels_of(VIEW_WHITE, 10, 104, 108, 58) > 100);
    save(directory, "28_eoc_comp");
    m.comp[DRONE_COMP_GAIN] = 127;
    view_show(&m);
    check("with gain: the line is higher", pixels_of(VIEW_WHITE, 10, 104, 108, 16) > 20);

    m = plain();
    view_show(&m);
    check("back on the patch: the chain again, nothing left of the end of the chain", pixels_of(VIEW_YELLOW, cell_x(1), 35, 28, 2) == 28 * 2
          && pixels_of(VIEW_LILAC, 0, 24, 46, 9) == 0 && pixels_of(VIEW_WHITE, 8, 4, 40, 18) > 400);

    view_ratio_text(text, 0);
    check("a ratio of 1", same(text, "1.0 TO 1"));
    view_ratio_text(text, 64);
    check("a ratio of 2", same(text, "2.0 TO 1"));
    view_ratio_text(text, 120);
    check("a high ratio has no tenths", same(text, "18 TO 1"));
    view_ratio_text(text, 127);
    check("the ratio at the top is a limiter", same(text, "LIMIT"));
    check("the delay's time in ms", view_delay_ms(0) == 1 && view_delay_ms(152) == 353 && view_delay_ms(255) == 992);
    check("the threshold in dB below a full sample", view_threshold_db(127) == 0 && view_threshold_db(95) == 12 && view_threshold_db(0) == 47);

    /* the end of the chain's light: LIM under OUT */
    m = plain();
    m.page = PANEL_MIXER;
    view_show(&m);
    i = (uint32_t)(pixels_of(VIEW_YELLOW, eoc_x(VIEW_EOC_MIX), 63, 28, 9) + pixels_of(VIEW_PINK, eoc_x(VIEW_EOC_OUT), 63, 28, 9));
    check("the mixer with nothing too loud: MIX in yellow letters (the cursor's), OUT in lilac; no box",
          pixels_of(VIEW_YELLOW, eoc_x(VIEW_EOC_MIX), 63, 28, 9) < 60 && pixels_of(VIEW_PINK, eoc_x(VIEW_EOC_OUT), 63, 28, 9) == 0
          && pixels_of(VIEW_LILAC, eoc_x(VIEW_EOC_OUT), 63, 28, 9) > 20);
    m.limited = 1;
    view_show(&m);
    check("the ceiling holds the output: a pink box with LIM under OUT; MIX as it was", pixels_of(VIEW_PINK, eoc_x(VIEW_EOC_OUT), 63, 28, 9) > 28 * 9 - 80
          && pixels_of(VIEW_NIGHT, eoc_x(VIEW_EOC_OUT), 63, 28, 9) > 20 && pixels_of(VIEW_YELLOW, eoc_x(VIEW_EOC_MIX), 63, 28, 9) < 60 && as_if_drawn_again(&m));
    save(directory, "10_mixer_lim");
    m.page = PANEL_COMP;
    view_show(&m);
    check("in the other modules of the end of the chain too", pixels_of(VIEW_PINK, eoc_x(VIEW_EOC_OUT), 63, 28, 9) > 28 * 9 - 80);
    m.limited = 0;
    view_show(&m);
    check("they go off: the names again", pixels_of(VIEW_PINK, eoc_x(VIEW_EOC_OUT), 63, 28, 9) == 0 && pixels_of(VIEW_YELLOW, eoc_x(VIEW_EOC_MIX), 63, 28, 9) == 0
          && pixels_of(VIEW_LILAC, eoc_x(VIEW_EOC_MIX), 63, 28, 9) > 15 && as_if_drawn_again(&m) && i < 60);

    /* the DJ filter: its cell after the reverb's, its curve, its three lines */
    m = plain();
    m.page = PANEL_FILTER;
    m.touched = PANEL_ENC_VALUES;
    view_show(&m);
    check("the DJ filter's page: the cursor on its cell, between the reverb's and the compressor's; all six cells on the screen",
          ring_is(eoc_x(VIEW_EOC_FILTER), 35, 28, 26, VIEW_OPEN) && ring_is(eoc_x(VIEW_EOC_COMP), 35, 28, 26, VIEW_FAINT)
          && ring_is(eoc_x(VIEW_EOC_REVERB), 35, 28, 26, VIEW_FAINT) && eoc_x(VIEW_EOC_REVERB) < eoc_x(VIEW_EOC_FILTER)
          && eoc_x(VIEW_EOC_FILTER) < eoc_x(VIEW_EOC_COMP) && eoc_x(VIEW_EOC_OUT) + 28 <= 234 && VIEW_EOC_CELLS == 7);
    /* the large picture's inside: x 16 .. 111, y 110 .. 155; 0 dB is a quarter of the way down, at 121 */
    check("in the middle: a straight line all across at 0 dB", pixels_of(VIEW_WHITE, 16, 121, 96, 2) == 96 * 2
          && pixels_of(VIEW_WHITE, 16, 110, 96, 11) == 0 && pixels_of(VIEW_WHITE, 16, 123, 96, 33) == 0);
    view_dj_text(text, m.dj, DRONE_DJ_KNOB_FILTER);
    check("its first line in the middle: OFF", same(text, "OFF"));
    m.dj[DRONE_DJ_KNOB_FILTER] = 32;
    view_dj_text(text, m.dj, DRONE_DJ_KNOB_FILTER);
    check("turned down: LP and the cut in Hz, not the knob's place (632 Hz, to the nearest 10)", same(text, "LP 630"));
    m.dj[DRONE_DJ_KNOB_FILTER] = 96;
    view_dj_text(text, m.dj, DRONE_DJ_KNOB_FILTER);
    check("turned up: HP and the cut", same(text, "HP 630"));
    m.dj[DRONE_DJ_KNOB_FILTER] = DRONE_DJ_LOW_LIMIT;
    view_dj_text(text, m.dj, DRONE_DJ_KNOB_FILTER);
    check("at its limit down: 100 Hz", same(text, "LP 100"));
    m.dj[DRONE_DJ_KNOB_FILTER] = DRONE_DJ_HIGH_LIMIT;
    view_dj_text(text, m.dj, DRONE_DJ_KNOB_FILTER);
    check("at its limit up: 4 kHz", same(text, "HP 4.0K"));
    m.dj[DRONE_DJ_KNOB_FILTER] = 0;
    view_dj_text(text, m.dj, DRONE_DJ_KNOB_FILTER);
    check("all the way down: 20 Hz", same(text, "LP 20"));
    m.dj[DRONE_DJ_KNOB_FILTER] = 128;
    view_dj_text(text, m.dj, DRONE_DJ_KNOB_FILTER);
    check("all the way up: 20 kHz", same(text, "HP 20K") && font_text_width("HP 12.3K", 2) <= 104u && font_text_width("LPQ 22DB", 2) <= 104u);
    m.dj[DRONE_DJ_KNOB_LOW_RES] = 127;
    m.dj[DRONE_DJ_KNOB_HIGH_RES] = 0;
    view_dj_text(text, m.dj, DRONE_DJ_KNOB_LOW_RES);
    check("a resonance: its peak's height at the cut in dB, not the knob's place", same(text, "LPQ 22DB"));
    view_dj_text(text, m.dj, DRONE_DJ_KNOB_HIGH_RES);
    check("none: 3 dB down at the cut", same(text, "HPQ -3DB"));
    m.dj[DRONE_DJ_KNOB_HIGH_RES] = 64;
    view_dj_text(text, m.dj, DRONE_DJ_KNOB_HIGH_RES);
    check("half of it", same(text, "HPQ 9DB"));
    m.dj[DRONE_DJ_KNOB_FILTER] = 32;            /* a high cut at 632 Hz: the middle of the picture; no resonance */
    m.dj[DRONE_DJ_KNOB_LOW_RES] = m.dj[DRONE_DJ_KNOB_HIGH_RES] = 0;
    view_show(&m);
    check("turned down: flat at the left, down at the right; nothing above 0 dB", pixels_of(VIEW_WHITE, 16, 121, 30, 2) == 30 * 2
          && pixels_of(VIEW_WHITE, 96, 110, 16, 20) == 0 && pixels_of(VIEW_WHITE, 96, 130, 16, 26) > 16 && pixels_of(VIEW_WHITE, 16, 110, 96, 11) == 0);
    m.dj[DRONE_DJ_KNOB_HIGH_RES] = 127;
    view_show(&m);
    check("the other side's resonance: no peak", pixels_of(VIEW_WHITE, 16, 110, 96, 11) == 0);
    m.dj[DRONE_DJ_KNOB_LOW_RES] = 127;
    m.touched = PANEL_ENC_VALUES + 1;
    view_show(&m);
    check("its own: a peak at the cut, above 0 dB; its line in white", pixels_of(VIEW_WHITE, 56, 110, 16, 10) > 10 && pixels_of(VIEW_WHITE, 16, 110, 30, 11) == 0
          && pixels_of(VIEW_WHITE, 128, 104 + 18, 104, 14) > 50 && pixels_of(VIEW_WHITE, 128, 104, 104, 14) == 0);
    save(directory, "29_eoc_filter_low_pass");
    m.dj[DRONE_DJ_KNOB_FILTER] = 96;            /* a low cut at 632 Hz, with half of its side's resonance */
    m.dj[DRONE_DJ_KNOB_LOW_RES] = 0;
    m.dj[DRONE_DJ_KNOB_HIGH_RES] = 64;
    m.touched = PANEL_ENC_VALUES;
    view_show(&m);
    check("turned up: down at the left, flat at the right, a smaller peak", pixels_of(VIEW_WHITE, 82, 121, 30, 2) == 30 * 2
          && pixels_of(VIEW_WHITE, 16, 110, 16, 20) == 0 && pixels_of(VIEW_WHITE, 16, 130, 16, 26) > 16 && pixels_of(VIEW_WHITE, 56, 110, 16, 10) > 0
          && pixels_of(VIEW_WHITE, 56, 110, 16, 5) == 0);
    save(directory, "29_eoc_filter_high_pass");

    /* the padlock: FILTER is in its middle and a click now would not move it (panel_dj_locked), so the knob seems to do nothing */
    m.dj[DRONE_DJ_KNOB_FILTER] = DRONE_DJ_MIDDLE;
    m.dj_locked = 0;
    view_show(&m);
    check("free: no padlock beside the title", pixels_of(VIEW_WHITE, VIEW_LOCK_X, VIEW_LOCK_Y, VIEW_LOCK_W, VIEW_LOCK_H) == 0 && as_if_drawn_again(&m));
    m.dj_locked = 1;
    watch();
    view_show(&m);
    check("locked: a padlock appears, and only it is drawn (the picture and the four lines stay)", pixels_of(VIEW_WHITE, VIEW_LOCK_X, VIEW_LOCK_Y, VIEW_LOCK_W, VIEW_LOCK_H) > 30
          && draws > 0 && draws < 8 && top_drawn >= (int)VIEW_LOCK_Y && bottom_drawn <= (int)(VIEW_LOCK_Y + VIEW_LOCK_H));
    check("the padlock is not on the title, nor on the picture's frame, nor on the value lines", VIEW_LOCK_X >= 8 + font_text_width("FILTER", 2) + 4u
          && VIEW_LOCK_X + VIEW_LOCK_W <= 128u && VIEW_LOCK_Y + VIEW_LOCK_H < VIEW_PLACE_Y + 30u && as_if_drawn_again(&m));
    save(directory, "29_eoc_filter_locked");
    watch();
    view_show(&m);
    check("a page shown again with the padlock: nothing drawn", draws == 0);
    m.dj_locked = 0;
    watch();
    view_show(&m);
    check("the half second passed: the padlock goes, and only it is drawn", pixels_of(VIEW_WHITE, VIEW_LOCK_X, VIEW_LOCK_Y, VIEW_LOCK_W, VIEW_LOCK_H) == 0
          && pixels_of(VIEW_NIGHT, VIEW_LOCK_X, VIEW_LOCK_Y, VIEW_LOCK_W, VIEW_LOCK_H) == (int)(VIEW_LOCK_W * VIEW_LOCK_H) && draws > 0 && draws < 8 && as_if_drawn_again(&m));
    m.dj_locked = 1;
    m.page = PANEL_DELAY;
    view_show(&m);
    check("on another effect's page the padlock is not drawn, wherever the model says it", pixels_of(VIEW_WHITE, VIEW_LOCK_X, VIEW_LOCK_Y, VIEW_LOCK_W, VIEW_LOCK_H) == 0 && as_if_drawn_again(&m));
    m.page = PANEL_FILTER;
    view_show(&m);
    check("back on the DJ filter's page, locked: it is drawn with the page", pixels_of(VIEW_WHITE, VIEW_LOCK_X, VIEW_LOCK_Y, VIEW_LOCK_W, VIEW_LOCK_H) > 30 && as_if_drawn_again(&m));

    m = plain();
    m.load_percent = 95;
    view_show(&m);
    check("a load above 80 %: the line at the bottom is pink", pixels_of(VIEW_PINK, 0, 238, 240, 2) > 400);

    /* ---- a patch ---- */
    m = plain();
    view_reset();
    view_show(&m);
    check("a patch: a picture for each block, the empty place and OUT, and no more",
          pixels_of(VIEW_WHITE, cell_x(0), 35, 28, 26) > 20 && pixels_of(VIEW_WHITE, cell_x(2), 35, 28, 26) > 20
          && pixels_of(VIEW_WHITE, cell_x(4), 35, 28, 26) > 10 && pixels_of(VIEW_NIGHT, cell_x(5), 35, 28, 26) == 28 * 26);
    check("the cursor's block has the yellow frame, the others have not",
          pixels_of(VIEW_YELLOW, cell_x(1), 35, 28, 2) == 28 * 2 && pixels_of(VIEW_YELLOW, cell_x(0), 35, 28, 2) == 0);
    check("and is below the row, large, with its values", pixels_of(VIEW_WHITE, 8, 102, 112, 62) > 100 && pixels_of(VIEW_WHITE, 128, 104, 104, 14) > 50);
    save(directory, "7_patch_filter");
    watch();
    view_show(&m);
    check("a patch, nothing changed: nothing is drawn", draws == 0);
    low_edge = last_column_of(VIEW_WHITE, 8, 104, 112, 20);
    m.block[1].param[DRONE_VCF_CUTOFF] = 20;
    watch();
    view_show(&m);
    check("the block's cutoff turned: its two pictures and its values are drawn again, no more", draws > 0 && top_drawn >= 23 && bottom_drawn <= 180
          && last_column_of(VIEW_WHITE, 8, 104, 112, 20) < low_edge - 15);
    m.place = 0;
    view_show(&m);
    check("the cursor moved: the frame is on the first block", pixels_of(VIEW_YELLOW, cell_x(0), 35, 28, 2) == 28 * 2
          && pixels_of(VIEW_YELLOW, cell_x(1), 35, 28, 2) == 0);
    save(directory, "8_patch_oscillator");
    m.place = 2;
    m.block[2].param[DRONE_VCA_LEVEL] = 127;
    view_show(&m);
    i = (uint32_t)pixels_of(VIEW_WHITE, 8, 102, 112, 62);
    m.block[2].param[DRONE_VCA_LEVEL] = 30;
    view_show(&m);
    check("a level block: its triangle is as large as its level", (uint32_t)pixels_of(VIEW_WHITE, 8, 102, 112, 62) < i / 2);
    save(directory, "9_patch_level");
    m.place = 3;
    view_show(&m);
    check("the cursor on the empty place: it has the frame, and no picture is below",
          pixels_of(VIEW_YELLOW, cell_x(3), 35, 28, 2) == 28 * 2 && pixels_of(VIEW_DIM, 8, 102, 112, 1) == 0);
    save(directory, "10_patch_empty");
    m.choosing = 1;
    m.choice = DRONE_BLOCK_VCF;
    view_show(&m);
    check("a block chosen there: the place shows it in yellow", pixels_of(VIEW_YELLOW, cell_x(3) + 3, 38, 22, 20) > 20);
    save(directory, "11_patch_put");
    i = (uint32_t)pixels_of(VIEW_YELLOW, 0, 100, 240, 40);
    m.choice = DRONE_BLOCK_VCA;
    watch();
    view_show(&m);
    check("another block chosen: the choice moves, with no more yellow than before",
          draws > 0 && (uint32_t)pixels_of(VIEW_YELLOW, 0, 100, 240, 40) < i + i / 4 && (uint32_t)pixels_of(VIEW_YELLOW, 0, 100, 240, 40) > i - i / 4);
    m.choosing = 0;
    m.block[3] = panel_block_new(DRONE_BLOCK_VCA);
    view_show(&m);
    check("the choice kept: the block is in the row, and OUT has moved right", pixels_of(VIEW_WHITE, cell_x(3), 35, 28, 26) > 20
          && pixels_of(VIEW_WHITE, cell_x(5), 35, 28, 26) > 10);
    m.place = 5;
    m.touched = PANEL_ENC_VALUES + 2;
    view_show(&m);
    check("the cursor on OUT: the voice's level, fade and send", pixels_of(VIEW_WHITE, 128, 104 + 36, 104, 14) > 50);
    save(directory, "12_patch_out");
    m.block[4] = m.block[5] = panel_block_new(DRONE_BLOCK_VCO);
    m.place = 6;
    view_show(&m);
    check("a full chain: six blocks and OUT fit the screen", pixels_of(VIEW_YELLOW, cell_x(6), 35, 28, 2) == 28 * 2 && !outside);
    save(directory, "13_patch_full");
    /* ---- a patch's LFOs and cables ---- */
    m = plain();
    view_show(&m);
    check("no cable: no mark above the blocks", pixels_of(VIEW_TURQUOISE, 0, 30, 240, 3) == 0 && pixels_of(VIEW_SEA, 0, 30, 240, 3) == 0);
    m.block[1].amount[DRONE_VCF_CUTOFF][0] = -25;
    m.block[2].amount[DRONE_VCA_LEVEL][1] = 40;
    m.out_amount[DRONE_OUT_SEND][2] = 10;
    view_show(&m);
    check("a cable from the open LFO: a bright mark above the block, in the LFO's place; from another LFO: a dim one",
          pixels_of(VIEW_TURQUOISE, cell_x(1) + 1, 30, 8, 3) == 24 && pixels_of(VIEW_SEA, cell_x(2) + 10, 30, 8, 3) == 24
          && pixels_of(VIEW_SEA, cell_x(4) + 19, 30, 8, 3) == 24 && pixels_of(VIEW_TURQUOISE, cell_x(0), 30, 28, 3) == 0);
    save(directory, "15_patch_cables");
    m.lfo_held = 1;
    watch();
    view_show(&m);
    check("the LFO key held on the filter: the amounts of its cables in place of the values, and the chain is not drawn again",
          pixels_of(VIEW_TURQUOISE, 128, 104, 104, 14) > 50 && pixels_of(VIEW_TURQUOISE, 128, 122, 104, 14) == 0 && top_drawn >= 72);
    save(directory, "16_patch_amounts");
    m.lfo_held = 0;
    m.page = 1;
    m.lfo_current = 0;
    m.touched = PANEL_ENC_VALUES;
    view_show(&m);
    check("a patch's LFO page: the LFO's wave in turquoise, its cable in the list, the cursor's frame still on the chain",
          pixels_of(VIEW_TURQUOISE, 8, 102, 112, 62) > 100 && pixels_of(VIEW_TURQUOISE, 128, 144, 104, 7) > 20 && pixels_of(VIEW_TURQUOISE, 128, 156, 104, 7) == 0
          && pixels_of(VIEW_YELLOW, cell_x(1), 35, 28, 2) == 28 * 2);
    save(directory, "17_patch_lfo");
    m.page = 2;
    m.lfo_current = 1;
    watch();
    view_show(&m);
    check("the next LFO: its own cable, and its mark is the bright one", pixels_of(VIEW_TURQUOISE, cell_x(2) + 10, 30, 8, 3) == 24
          && pixels_of(VIEW_SEA, cell_x(1) + 1, 30, 8, 3) == 24 && pixels_of(VIEW_TURQUOISE, 128, 144, 104, 7) > 20);
    for (i = 0; i < DRONE_SLOTS; i++) {         /* more cables than the list has rows */
        m.block[i] = panel_block_new(DRONE_BLOCK_VCF);
        m.block[i].amount[0][1] = 50;
        m.block[i].amount[1][1] = -50;
    }
    view_show(&m);
    check("more cables than rows: the last row says how many more", pixels_of(VIEW_LILAC, 128, 144 + 5 * 12, 104, 7) > 20 && !outside);
    save(directory, "18_patch_lfo_many");

    /* ---- an LFO's depth and its cables to the other LFOs; the feedback cable ---- */
    m = plain();
    m.page = 1;
    m.lfo[DRONE_LFO_DEPTH] = 127;
    view_show(&m);
    i = (uint32_t)pixels_of(VIEW_TURQUOISE, 8, 102, 112, 62);
    m.lfo[DRONE_LFO_DEPTH] = 20;
    view_show(&m);
    check("an LFO with less depth: a lower wave", (uint32_t)pixels_of(VIEW_TURQUOISE, 8, 102, 112, 62) < i * 2 / 3);
    m.lfo_amount[1][DRONE_LFO_TO_SPEED][0] = 40;
    m.fb_amount[0] = -20;
    view_show(&m);
    check("its cables to an LFO and to the feedback are in its list", pixels_of(VIEW_TURQUOISE, 128, 144, 104, 7) > 20 && pixels_of(VIEW_TURQUOISE, 128, 156, 104, 7) > 20
          && pixels_of(VIEW_TURQUOISE, 128, 168, 104, 7) == 0);
    save(directory, "19_patch_lfo_depth");
    m.lfo_held = 1;
    view_show(&m);
    check("the LFO key held on an LFO's page: its cables to the two other LFOs, the one with an amount in turquoise",
          pixels_of(VIEW_TURQUOISE, 8, 104, 224, 14) > 60 && pixels_of(VIEW_TURQUOISE, 8, 122, 224, 14) == 0 && pixels_of(VIEW_LILAC, 8, 158, 224, 14) > 60);
    save(directory, "20_patch_lfo_to");
    m.lfo_held = 0;
    m.fb_amount[0] = 0;
    m.page = PANEL_FEEDBACK;
    m.touched = PANEL_ENC_VALUES + 2;
    view_show(&m);
    check("the feedback's page with no level: no cable over the chain", pixels_of(VIEW_VIOLET, 0, 22, 240, 26) == 0
          && pixels_of(VIEW_VIOLET, 8, 80, 224, 14) > 60);
    m.fb[DRONE_FB_FROM] = 2;
    m.fb[DRONE_FB_TO] = 1;
    m.fb[DRONE_FB_LEVEL] = 64;
    watch();
    view_show(&m);
    check("a level: the cable from after the third block back to before the second, over the chain",
          pixels_of(VIEW_VIOLET, cell_x(2) + 30, 25, 2, 22) == 44 && pixels_of(VIEW_VIOLET, cell_x(1) - 4, 25, 2, 22) == 44
          && pixels_of(VIEW_VIOLET, cell_x(1) - 4, 25, cell_x(2) + 36 - cell_x(1), 2) == (cell_x(2) + 36 - cell_x(1)) * 2
          && pixels_of(VIEW_VIOLET, cell_x(0) - 4, 27, 2, 18) == 0);
    check("the cable has an arrow head where it goes back in, and none where it leaves",
          pixels_of(VIEW_VIOLET, cell_x(1) - 6, 42, 6, 5) == 22 && pixels_of(VIEW_VIOLET, cell_x(2) + 28, 42, 6, 5) == 10);
    check("an arrow on its line over the chain points to where it goes back in: here to the left",
          pixels_of(VIEW_VIOLET, cell_x(1), 23, 64, 1) == 2 && pixels_of(VIEW_VIOLET, cell_x(1), 28, 64, 1) == 2
          && pixels_of(VIEW_VIOLET, cell_x(1), 24, 64, 1) == 4
          && last_column_of(VIEW_VIOLET, cell_x(1), 24, 64, 1) == last_column_of(VIEW_VIOLET, cell_x(1), 23, 64, 1));
    check("its two ends have their names: the output of a block, the input of a block",
          last_column_of(VIEW_LILAC, 128, 104, 104, 14) == 128 + 93 && last_column_of(VIEW_LILAC, 128, 122, 104, 14) == 128 + 81);
    check("its values are at the right, the time in milliseconds", pixels_of(VIEW_WHITE, 128, 140, 104, 14) > 40 && pixels_of(VIEW_LILAC, 128, 158, 104, 14) > 40);
    save(directory, "21_patch_feedback");
    m.fb[DRONE_FB_TIME] = 237;
    view_show(&m);
    m.fb[DRONE_FB_TO] = 0;
    view_show(&m);
    check("its end moved: the old line is gone", pixels_of(VIEW_VIOLET, cell_x(1) - 4, 27, 2, 18) == 0 && pixels_of(VIEW_VIOLET, cell_x(0) - 4, 25, 2, 22) == 44);
    check("its arrow moved with it", pixels_of(VIEW_VIOLET, cell_x(1) - 6, 42, 6, 5) == 0 && pixels_of(VIEW_VIOLET, cell_x(0) - 6, 42, 6, 5) == 22
          && pixels_of(VIEW_VIOLET, cell_x(0), 23, 98, 1) == 2);
    m.fb[DRONE_FB_FROM] = 0;
    m.fb[DRONE_FB_TO] = 2;
    view_show(&m);
    check("a cable that goes on down the chain: its arrow points to the right",
          pixels_of(VIEW_VIOLET, cell_x(1), 23, 30, 1) == 2 && pixels_of(VIEW_VIOLET, cell_x(1), 24, 30, 1) == 4
          && last_column_of(VIEW_VIOLET, cell_x(1), 24, 30, 1) == last_column_of(VIEW_VIOLET, cell_x(1), 23, 30, 1) + 2);
    m.fb[DRONE_FB_TO] = 1;
    view_show(&m);
    check("a cable from a block to the next one has no line over the chain, so no arrow there",
          pixels_of(VIEW_VIOLET, 0, 25, 240, 2) == 4 && pixels_of(VIEW_VIOLET, 0, 23, 240, 2) == 0 && pixels_of(VIEW_VIOLET, cell_x(1) - 6, 42, 6, 5) == 22);
    m.fb[DRONE_FB_FROM] = 2;
    m.fb[DRONE_FB_TO] = 0;
    view_show(&m);
    m.lfo_held = 1;
    m.fb_amount[0] = 40;
    view_show(&m);
    check("the LFO key held there: the LFO's cable to the level, in turquoise", pixels_of(VIEW_TURQUOISE, 8, 140, 224, 14) > 60);
    save(directory, "22_patch_feedback_lfo");
    m.lfo_held = 0;
    m.page = PANEL_VOICE;
    m.block[1].type = DRONE_BLOCK_VCA;
    view_show(&m);
    check("on the chain's page the cable stays over the chain when a block changes", pixels_of(VIEW_VIOLET, cell_x(2) + 30, 25, 2, 22) == 44);
    save(directory, "23_patch_with_feedback");

    /* ---- the FX block: it has no sound of its own, the sound goes through it: its tail is always dim ---- */
    m = plain();
    m.block[3] = panel_block_new(DRONE_BLOCK_FX);
    m.place = 3;
    view_show(&m);
    check("an FX block: its tail is dim, in its cell and large below the row", pixels_of(VIEW_WHITE, cell_x(3) + 3, 38, 22, 20) == 0
          && pixels_of(VIEW_WHITE, 8, 102, 112, 62) == 0);
    save(directory, "24_patch_fx");
    m.block[3].param[DRONE_FX_DECAY] = 127;
    view_show(&m);
    check("a longer decay of it: still dim", pixels_of(VIEW_WHITE, cell_x(3) + 3, 38, 22, 20) == 0);
    save(directory, "25_patch_fx_idle");
    m.choosing = 1;
    m.choice = DRONE_BLOCK_FX;
    m.place = 4;
    view_show(&m);
    check("the blocks to choose from, FX with them, fit the screen", !outside && pixels_of(VIEW_YELLOW, 180, 110, 60, 20) > 30);
    save(directory, "26_patch_put_fx");
    m.choosing = 0;

    m = plain();
    for (i = 0; i < 20000; i++) {               /* every page with any values: nothing outside the screen */
        uint32_t p;
        r = r * 1664525u + 1013904223u;
        m.voices_heard = (uint8_t)(r >> 3 & 7u);
        m.selected = (uint8_t)((r >> 9) % DRONE_VOICES);
        m.page = (uint8_t)((r >> 12) % PANEL_NPAGE);
        m.choosing = (r >> 15 & 7u) == 0;
        m.touched = (uint8_t)((r >> 20) % VIEW_ENCODERS);
        m.load_percent = (uint8_t)(r >> 24);
        m.faults = (uint8_t)(r >> 30);
        for (p = 0; p < DRONE_NPARAM; p++)
            m.param[p] = (uint8_t)((r >> p ^ r >> (p + 7)) % (drone_param_spec[p].top + 1u));
        for (p = 0; p < DRONE_LFO_NPARAM; p++)
            m.lfo[p] = (uint8_t)((r >> (p + 2) ^ r >> 11) % (drone_lfo_spec[p].top + 1u));
        for (p = 0; p < DRONE_REVERB_NPARAM; p++)
            m.reverb[p] = (uint8_t)((r >> (p + 5) ^ r >> 13) % 128u);
        for (p = 0; p < DRONE_DELAY_NPARAM; p++) {
            m.delay[p] = (uint8_t)(r >> (p + 3) ^ r >> 15);
            m.comp[p] = (uint8_t)(r >> (p + 6) ^ r >> 18);
        }
        m.send = (uint8_t)((r >> 4 ^ r >> 17) % 128u);
        m.place = (uint8_t)((r >> 6) % 9u);
        m.choice = (uint8_t)((r >> 16) % 6u);
        m.lfo_held = (r >> 19 & 3u) == 0;
        m.lfo_current = (uint8_t)((r >> 26) % 4u);
        m.out_amount[r >> 5 & 1u][(r >> 7) % DRONE_LFOS] = (int8_t)(r >> 10);
        m.lfo_amount[(r >> 2) % DRONE_LFOS][r >> 9 & 1u][(r >> 12) % DRONE_LFOS] = (int8_t)(r >> 14);
        m.fb[(r >> 4) % DRONE_FB_NPARAM] = (uint8_t)(r >> 8);
        m.fb_amount[(r >> 6) % DRONE_LFOS] = (int8_t)(r >> 16 & 3u ? 0 : r >> 20);
        m.bank_lfo = (uint8_t)(r >> 22 & 15u);
        m.amount_touched = (uint8_t)(r >> 25 & 7u);
        m.tempo = (uint16_t)(r >> 9);
        m.bank_phase = r * 2654435761u;
        m.clock_phase = r * 40503u;
        m.bank_knob[(r >> 8) % DRONE_BANK_NPARAM] = (uint8_t)(r >> 12);
        m.bank_value[(r >> 4) % DRONE_BANK_NPARAM] = (uint8_t)(r >> 14);
        m.banked_mod[(r >> 5) % PLAY_NBANKED][(r >> 9) % KNOB_MODS] = (knob_mod_t){ (uint8_t)(r >> 11), (int8_t)(r >> 15) };     /* any source, past the 24 too, any amount */
        m.bank_out[(r >> 6) % DRONE_BANK_LFOS] = (int16_t)(r >> 13);
        for (p = 0; p < DRONE_SLOTS; p++) {     /* any blocks, also with gaps and values out of range */
            m.block[p].type = (uint8_t)((r >> (p + 1) ^ r >> 14) % 6u);
            m.block[p].kind = (uint8_t)(r >> (p + 3) & 7u);
            m.block[p].param[0] = (uint8_t)(r >> (p + 8));
            m.block[p].param[1] = (uint8_t)(r >> (p + 13));
            m.block[p].param[2] = (uint8_t)(r >> (p + 17));
            m.block[p].amount[p & 1u][(r >> p) % DRONE_LFOS] = (int8_t)(r >> (p + 2));
        }
        if (i % 97 == 0)
            view_reset();
        view_show(&m);
    }
    check("nothing is ever drawn outside the screen", !outside);

    /* ---- a dial: a round knob with a line where it is, in a ring with a lit arc and a lit dot ---- */
    check("the square root: whole, rounded down", view_root(0) == 0 && view_root(1) == 1 && view_root(15) == 3 && view_root(16) == 4
          && view_root(131072) == 362 && view_root(0xFFFFFFFFu) == 65535);
    check("the sine, in 1/4096: at 0, a quarter, a half, three quarters of a turn; at an eighth within 0.2 %",
          view_sin(0) == 0 && view_sin(1024) == 4096 && view_sin(2048) == 0 && view_sin(3072) == -4096 && view_sin(4096) == 0
          && view_sin(512) > 2890 && view_sin(512) < 2902 && view_sin(2560) < -2890);
    check("the angle of a point: clockwise from straight down, a quarter turn each way round",
          view_angle(0, 16) == 0 && view_angle(-16, 0) == 1024 && view_angle(0, -16) == 2048 && view_angle(16, 0) == 3072
          && view_angle(-16, 16) >= 510 && view_angle(-16, 16) <= 514 && view_angle(16, -16) >= 2558 && view_angle(16, -16) <= 2562);
    check("a value at its bottom, middle and top: the dial's first, middle and last position",
          view_dial_at(0, 127) == 0 && view_dial_at(127 * 128, 127) == VIEW_DIAL_STEPS / 2u && view_dial_at(127 * 256, 127) == VIEW_DIAL_STEPS
          && view_dial_at(-500, 127) == 0 && view_dial_at(200 * 256, 127) == VIEW_DIAL_STEPS);
    {
        view_moved_t moved = { -32 * 256, 32 * 256, -16 * 256, 1 };
        view_dial_t d = view_dial_of(64 * 256, 0, 127, VIEW_YELLOW);
        check("no LFO on a value: the knob only, no arc, no dot", d.knob == 97 && d.from > d.to && d.dot == VIEW_NO_DOT);
        d = view_dial_of(64 * 256, &moved, 127, VIEW_YELLOW);
        check("an LFO on it: the arc its range down and up, the dot where it has it now", d.knob == 97 && d.from == 48 && d.to == 145 && d.dot == 73
              && d.ink == VIEW_YELLOW);
        moved = (view_moved_t){ 0, 32 * 256, 16 * 256, 1 };
        d = view_dial_of(64 * 256, &moved, 127, VIEW_TURQUOISE);
        check("an LFO that goes up only: the arc from the knob's place up, not below it; in the ink asked for", d.from == 97 && d.to == 145
              && d.dot == 121 && d.ink == VIEW_TURQUOISE);
        moved = (view_moved_t){ -32 * 256, 0, -32 * 256, 1 };
        d = view_dial_of(64 * 256, &moved, 127, VIEW_YELLOW);
        check("an LFO that goes from -1 to 0: the arc from below the knob's place up to it, not above it", d.from == 48 && d.to == 97 && d.dot == 48);
        moved = (view_moved_t){ 16 * 256, 32 * 256, 16 * 256, 1 };
        d = view_dial_of(64 * 256, &moved, 127, VIEW_YELLOW);
        check("an LFO that never comes to 0: the arc is away from the knob's place", d.knob == 97 && d.from == 121 && d.to == 145);
        moved = (view_moved_t){ -200 * 256, 50 * 256, -200 * 256, 1 };
        d = view_dial_of(120 * 256, &moved, 127, VIEW_YELLOW);
        check("the range and the dot stay on the dial", d.from == 0 && d.to == VIEW_DIAL_STEPS && d.dot == 0);
        moved = (view_moved_t){ -32 * 256, 32 * 256, 0, 0 };
        d = view_dial_of(64 * 256, &moved, 127, VIEW_YELLOW);
        check("LFOs, but none with an amount on it: no arc, no dot", d.from > d.to && d.dot == VIEW_NO_DOT);
    }
    {   /* what the LFOs add: LFO 1 goes -1 .. 1, amount +50; LFO 2 goes 0 .. 1, amount -100; both at their top now */
        static view_model_t lfos;
        int8_t amount[DRONE_BANK_LFOS] = { 50, -100 };
        view_moved_t moved;
        swing(&lfos, 0, 0, 100, 0);
        swing(&lfos, 1, 1, 100, 0);
        lfos.bank_out[0] = lfos.bank_out[1] = 32767;
        moved = view_moved(&lfos, amount, 127, DRONE_BANK_LFOS);
        check("what LFOs add to a value: the least and the most over what each one gives, an amount below 0 turned over; and now",
              moved.any && near(moved.low / 256, -63 - 127) && near(moved.high / 256, 63) && near(moved.now / 256, 63 - 127));
        moved = view_moved(&lfos, amount, 127, 1);
        check("one LFO alone: up only, upside down: from all the way down to 0", moved.any && near(moved.low / 256, -127) && moved.high == 0
              && near(moved.now / 256, -127));
        moved = view_moved(&lfos, amount, 127, 5);
        check("an LFO without an amount: none", !moved.any && !moved.low && !moved.high && !moved.now);
        swing(&lfos, 0, 0, 50, -50);
        check("LEVEL 50 % and OFFSET -50 %: the LFO goes from -1 to 0", lfos.bank_low[0] < -32700 && lfos.bank_high[0] >= -1 && lfos.bank_high[0] <= 1);
        swing(&lfos, 0, 1, 60, 20);
        check("up only, LEVEL 60 %, OFFSET +20 %: from 0.2 to 0.8", near(lfos.bank_low[0] * 100 / 32767, 20) && near(lfos.bank_high[0] * 100 / 32767, 80)
              && lfos.bank_low[0] > 6000 && lfos.bank_high[0] < 26500);
        swing(&lfos, 0, 0, 100, 60);
        check("an OFFSET that takes it over the top: kept in a full output", lfos.bank_high[0] == 32767 && near(lfos.bank_low[0] * 100 / 32767, -40));
    }
    {
        static const uint8_t at[] = { 0, 24, 48, 96, 144, 168, 192 };
        int ok = 1;
        for (i = 0; i < sizeof at; i++) {
            view_dial_t d = { at[i], 1, 0, VIEW_NO_DOT, VIEW_YELLOW };
            memset(screen, 0, sizeof screen);
            outside = 0;
            view_dial(1, &d);
            ok &= near(knob_line(1), at[i]) && ring_dot(1) == -1 && no_arc(1) && contour_of(1) > 0 && !outside;
        }
        check("the knob's line on the screen where the dial says, round its three quarters; the contour; no arc, no dot", ok);
        for (i = 0, ok = 1; i < sizeof at; i++) {
            view_dial_t d = { VIEW_NO_DOT, 20, 150, at[i], VIEW_YELLOW };
            memset(screen, 0, sizeof screen);
            view_dial(2, &d);
            ok &= near(ring_dot(2), at[i]) && knob_line(2) == -1;
        }
        check("the lit dot on the ring where the dial says; a knob without its line", ok);
        {
            view_dial_t d = { 96, 20, 150, VIEW_NO_DOT, VIEW_YELLOW };
            memset(screen, 0, sizeof screen);
            view_dial(0, &d);
            check("the lit arc in yellow from its start to its end", arc_is(0, VIEW_YELLOW, 20, 150));
            fill_screen(SENTINEL);
            view_dial(0, &d);
            check("the dial stays in its block, 51 wide, down to its name's first row (43 rows): a dial that moves does not wipe its name",
                  pixels_of(SENTINEL, 0, 0, 240, 240) == 240 * 240 - 51 * 43 && pixels_of(SENTINEL, 11, 107, 51, 43) == 0);
            fill_screen(SENTINEL);
            view_dial_name(0, "TONE", 1);
            check("its name, 14 pixels high, in the middle of its own place: 40 x 14 under the dial, and nothing past it", pixels_of(SENTINEL, 0, 0, 240, 240) == 240 * 240 - 40 * 14
                  && pixels_of(SENTINEL, 16, 150, 40, 14) == 0 && pixels_of(VIEW_WHITE, 10, 150, 52, 14) == (int)tall_pixels("TONE") && pixels_of(VIEW_WHITE, 10, 150, 52, 1) > 0
                  && pixels_of(VIEW_WHITE, 10, 163, 52, 1) > 0 && first_column_of(VIEW_WHITE, 9, 150, 55, 14) == 36 - (int)font_tall_width("TONE") / 2 + 1
                  && last_column_of(VIEW_WHITE, 9, 150, 55, 14) - first_column_of(VIEW_WHITE, 9, 150, 55, 14) + 1 == (int)font_tall_width("TONE") - 2);
            view_dial_name(1, "FEEDBACK", 1);
            check("a longer name is there by its short word: FEEDBACK is FDBK", pixels_of(VIEW_WHITE, 72, 150, 40, 14) == (int)tall_pixels("FDBK"));
            view_dial_name(0, "", 1);
            check("no name: its place is the ground", pixels_of(VIEW_NIGHT, 16, 150, 40, 14) == 40 * 14);
            view_dial_name(0, "NO SHORT WORD", 0);
            check("a name wider than its place is cut to its first letters that fit (a designed knob's, as Kevin wrote it), and nothing past the place",
                  pixels_of(VIEW_LILAC, 16, 150, 40, 14) > 0 && pixels_of(VIEW_LILAC, 16, 150, 40, 14) < (int)tall_pixels("NO SHORT WORD") && !outside
                  && pixels_of(SENTINEL, 0, 0, 240, 240) == 240 * 240 - 2 * 40 * 14);
        }
        {   /* the dot at the top, where its glow is nearest the block's edge: it fades out before the edge */
            view_dial_t d = { 96, 1, 0, 96, VIEW_YELLOW };
            memset(screen, 0, sizeof screen);
            view_dial(0, &d);
            check("the dot's glow ends inside the block: its top row is the ground", pixels_of(VIEW_NIGHT, VIEW_DIAL_X(0) - VIEW_DIAL_HALF,
                  VIEW_DIAL_Y - VIEW_DIAL_HALF, VIEW_DIAL_SIZE, 1) == VIEW_DIAL_SIZE);
        }
        {   /* each of the four knobs has its own colour: its face is that colour at 120 .. 255 / 255 by its light, its contour at 210 / 255, its line is the ground's */
            view_dial_t d = { 96, 1, 0, VIEW_NO_DOT, VIEW_YELLOW }, bare = { VIEW_NO_DOT, 1, 0, VIEW_NO_DOT, VIEW_YELLOW };
            uint32_t n;
            int ok = 1, line_ok = 1, contour_ok = 1, in_range = 1;
            for (n = 0; n < 4u; n++) {
                int x, y;
                memset(screen, 0, sizeof screen);
                view_dial(n, &bare);
                ok &= screen[VIEW_DIAL_Y][VIEW_DIAL_X(n)] == knob_scaled(n, 205);   /* the centre: light 58, shade 38, much 205 */
                for (y = -9; y <= 9; y++)           /* a face without a line: every pixel is its colour, lighter or darker, never lilac */
                    for (x = -9; x <= 9; x++) {
                        int much, found = 0;
                        for (much = 120; much <= 255; much++)
                            found |= screen[VIEW_DIAL_Y + y][VIEW_DIAL_X(n) + x] == knob_scaled(n, much);
                        in_range &= found || x * x + y * y > 81;
                    }
                memset(screen, 0, sizeof screen);
                view_dial(n, &d);
                line_ok &= near(knob_line(n), 96) && pixels_of(VIEW_WHITE, VIEW_DIAL_X(n) - 14, VIEW_DIAL_Y - 14, 29, 29) == 0;
                contour_ok &= contour_of(n) > 40;
            }
            check("each knob's face is its own colour: violet, turquoise, yellow, pink, by its position on the row", ok && in_range);
            check("its line is the dark ground's colour, not white; the contour is the knob's colour", line_ok && contour_ok);
            check("the four faces differ", knob_scaled(0, 205) != knob_scaled(1, 205) && knob_scaled(1, 205) != knob_scaled(2, 205)
                  && knob_scaled(2, 205) != knob_scaled(3, 205) && knob_scaled(0, 205) != knob_scaled(3, 205));
        }
    }

    {   /* the words under the dials, on every page that has four dials (app/labels.h) */
        static const char *const voice[DRONE_VOICES] = { "OP1", "OP2", "OP3", "OP4", "OP5" };   /* a disruptor's amount */
        uint32_t k, d;
        int short_ok = 1, differ = 1, used = 1;
        name_is_used("FREQ");
        name_is_used("GAIN");
        for (k = 0; k < DRONE_HOWL_NPARAM; k++)
            name_is_used(view_play_name(PANEL_PLAY_HOWL + (int32_t)k, 0, STYLE_REED, 0));
        for (k = 0; k < PLAY_NKNOB; k++)
            if (k != PLAY_STYLE) {              /* ALGORITHM's: it has no dial */
                name_is_used(view_knob_name[k]);
                name_is_used(view_bow_knob_name[k]);
                name_is_used(view_play_name((int32_t)k, 0, STYLE_FLOOR, 0));
            }
        for (k = 0; k < DRONE_NSOURCE; k++)
            for (d = 0; d < DRONE_SOURCE_NCTL; d++)
                name_is_used(view_source_name[k][d]);
        for (k = 0; k < DRONE_BANK_NPARAM; k++)
            name_is_used(view_bank_param_name[k]);
        for (k = 0; k < DRONE_ENV_NPARAM; k++)                      /* the ENV page's eleven */
            name_is_used(view_env_param_name[k]);
        name_is_used(view_play_name(PANEL_PLAY_VCA, 0, STYLE_REED, 0));
        for (k = 0; k < STYLE_NSTYLE; k++)      /* the designed knobs' names, as Kevin wrote them in Macro Craft */
            for (d = 0; style_design(k) && d < DESIGN_SLOTS; d++)
                name_is_used(style_design(k)->knob_name[d]);
        for (k = 0; k < DRONE_KICK_NKNOB; k++)
            name_is_used(view_kick_name[k]);
        for (k = 0; k < KICKSEQ_NKNOB; k++)
            name_is_used(view_seq_name[k]);
        for (k = 0; k < PANEL_SEL_NKNOB; k++)
            name_is_used(view_sel_name[k]);
        for (k = 0; k < DRONE_DISRUPTORS; k++)
            for (d = 0; d < DRONE_DIS_NPARAM; d++)
                name_is_used(panel_dis_knob_name[k][d]);
        for (k = 0; k < DRONE_VOICES; k++)
            name_is_used(voice[k]);
        for (k = 0; k < knob_name_count; k++) {
            const char *word = label_of(knob_names[k]), *c;
            int ok = strlen(word) >= 1u && strlen(word) <= 4u && font_tall_width(word) <= VIEW_DIAL_NAME_W;
            for (c = word; *c; c++)
                ok &= font_tall_glyph(*c)->c == *c;
            if (!ok)
                printf("  %s is \"%s\"\n", knob_names[k], word);
            short_ok &= ok;
            for (d = 0; d < k; d++)
                if (strcmp(knob_names[k], knob_names[d]) && !strcmp(word, label_of(knob_names[d]))) {
                    printf("  %s and %s are both \"%s\"\n", knob_names[k], knob_names[d], word);
                    differ = 0;
                }
        }
        for (k = 0; k < sizeof label_short / sizeof label_short[0]; k++) {
            for (d = 0; d < knob_name_count && strcmp(label_short[k][0], knob_names[d]); d++)
                ;
            if (d == knob_name_count) {
                printf("  no knob is called %s\n", label_short[k][0]);
                used = 0;
            }
        }
        check("each knob's word under its dial has four letters at most, all in the tall font, and fits its place", short_ok && knob_name_count > 60u);
        check("no two names have the same word", differ);
        check("each name in the list of short words is a knob's", used);
    }

    /* ---- the play page ---- */
    view_freq_text(text, 42u * 128u);
    check("a frequency below 1 kHz: tenths of a hertz", same(text, "92.5 HZ"));
    view_freq_text(text, 84u * 128u);
    check("from 1 kHz: whole hertz", same(text, "1047 HZ"));
    check("a frequency on a note has the note's name: pitch 69 is A4, pitch 42 is F#2, pitch 0 is C-1",
          view_freq_note_text(text, 69u * 128u) && same(text, "A4") && view_freq_note_text(text, 42u * 128u) && same(text, "F#2")
          && view_freq_note_text(text, 0) && same(text, "C-1") && view_freq_note_text(text, PLAY_FREQ_TOP) && same(text, "G9"));
    check("a frequency between two notes has no name", !view_freq_note_text(text, 69u * 128u + 1u) && !view_freq_note_text(text, 69u * 128u - 1u));
    m = plain();
    m.page = PANEL_PLAY;
    m.style = STYLE_GROWL;                      /* a style of white keys 1 and 2 and its loop's two (a GLASS until 2026-12-21: its third key is its cable's now) */
    m.freq = 43u * 128u;
    m.touched = PANEL_ENC_VALUES;
    view_reset();
    view_show(&m);
    check("the play page, the frequency on a note of the key (G2 in C major): the note's name in white at the right of the top line, and no hertz",
          pixels_of(VIEW_WHITE, 196, 4, 36, 18) > 40 && pixels_of(VIEW_LILAC, 140, 4, 92, 18) == 0);
    m.freq = 42u * 128u;
    view_reset();
    view_show(&m);
    check("a note that is not in the key (F#2 in C major) has its name in lilac, and none of it in white",
          pixels_of(VIEW_LILAC, 180, 4, 52, 18) > 40 && pixels_of(VIEW_WHITE, 140, 4, 92, 18) == 0);
    m.key_root = 7;
    view_reset();
    view_show(&m);
    check("and in white again when the key has it (F#2 in G major)", pixels_of(VIEW_WHITE, 180, 4, 52, 18) > 40 && pixels_of(VIEW_LILAC, 140, 4, 92, 18) == 0);
    m.key_root = 0;
    m.key_mode = 4;
    view_reset();
    view_show(&m);
    check("the MODE counts: C major's mode 4 (C lydian) has F#", pixels_of(VIEW_WHITE, 180, 4, 52, 18) > 40 && pixels_of(VIEW_LILAC, 140, 4, 92, 18) == 0);
    m.key_scale = DRONE_SCALE_OFF;
    m.key_mode = 1;
    view_reset();
    view_show(&m);
    check("SCALE OFF: every note's name is white, F#2 in C too", pixels_of(VIEW_WHITE, 180, 4, 52, 18) > 40 && pixels_of(VIEW_LILAC, 140, 4, 92, 18) == 0);
    m.key_scale = DRONE_SCALE_MAJOR;
    m.key_mode = 0;
    check("a pitch is in the key by its note alone, in any octave: C major has C, E and B, and no C# or A#",
          view_pitch_in_key(&m, 0) && view_pitch_in_key(&m, 64) && view_pitch_in_key(&m, 71) && !view_pitch_in_key(&m, 61) && !view_pitch_in_key(&m, 70));
    m.freq = 42u * 128u + 3u;
    m.touched = PANEL_ENC_VALUES;
    for (i = 0; i < PLAY_NKNOB; i++)
        m.knob[i] = play_knob_spec[i].start;
    view_reset();
    view_show(&m);
    check("the play page: the voice in its white box, its style and its frequency in the top line",
          pixels_of(VIEW_WHITE, 8, 4, 40, 18) > 300 && pixels_of(VIEW_WHITE, 56, 4, 60, 18) > 60 && pixels_of(VIEW_LILAC, 140, 4, 92, 18) > 60);
    check("the voice type's scene is across the screen", scene_shown(m.style));
    check("a knob in its middle: its line straight up; no LFO on it: no arc, no dot", near(knob_line(0), 96) && no_arc(0)
          && ring_dot(0) == -1 && contour_of(0) > 0);
    check("KNOB4 holds nothing in the first layer: no dial, no name; nothing at the right of the value line, and no link drawn between the voices",
          knob_line(3) == -1 && pixels_of(VIEW_LILAC, 178, 150, 52, 14) == 0 && pixels_of(VIEW_WHITE, 178, 150, 52, 14) == 0
          && pixels_of(VIEW_NIGHT, 138, 174, 94, 14) == 94 * 14 && pixels_of(VIEW_NIGHT, 0, 190, 240, 22) == 240 * 22);
    check("the knob turned last has its name in white, the others in lilac; its name and value are below, large",
          pixels_of(VIEW_WHITE, 10, 150, 52, 14) == (int)tall_pixels("TONE") && pixels_of(VIEW_LILAC, 66, 150, 52, 14) == (int)tall_pixels("SPD")
          && pixels_of(VIEW_LILAC, 122, 150, 52, 14) == (int)tall_pixels("GRIT") && pixels_of(VIEW_WHITE, 66, 150, 52, 14) == 0 && pixels_of(VIEW_WHITE, 8, 174, 224, 14) > 100);
    check("the voices' boxes are below, as on the other pages", pixels_of(VIEW_WHITE, BOX_X(0), 212, BOX_W, 18) > BOX_FILLED);
    save(directory, "8_play");
    view_show(&m);
    watch();
    view_show(&m);
    check("the play page, nothing changed: nothing is drawn", draws == 0);
    m.knob[PLAY_TONE] = 127;
    watch();
    view_show(&m);
    check("TONE at the top: its line at the end, and only the dials and the value are drawn again",
          near(knob_line(0), 192) && top_drawn >= DIALS_TOP && bottom_drawn <= 190);
    m.knob[PLAY_TONE] = 0;
    view_show(&m);
    check("TONE at 0: its line at the start", near(knob_line(0), 0));
    m.freq += 50;
    watch();
    view_show(&m);
    check("another frequency: only the top line is drawn again", draws > 0 && bottom_drawn <= 23);
    {   /* the scene: each voice type has its own in the sound's place, drawn once; only another style draws it again */
        view_model_t type = m;
        uint32_t other, st;
        int same_all = 1, still = 1, pink = 0;
        for (st = 0; st < STYLE_NSTYLE; st++) {
            type.style = (uint8_t)st;
            view_show(&type);
            same_all &= scene_shown(st) && as_if_drawn_again(&type);
            pink |= pixels_of(VIEW_PINK, 8, 30, 224, 62);
            for (other = 0; other < SCENE_NSCENE; other++)
                same_all &= other == st || !scene_shown(other);
            type.knob[PLAY_TONE] = (uint8_t)(type.knob[PLAY_TONE] ^ 8u);
            type.freq += 7;
            type.lfo_held = 1;
            cover_the_scene();
            view_show(&type);
            type.lfo_held = 0;
            type.layer = 1;
            view_show(&type);
            type.layer = 0;
            view_show(&type);
            still &= pixels_of(SENTINEL, 8, 30, 224, 62) == 224 * 62;
        }
        check("each style has its scene in the sound's place, and no other's", same_all);
        check("a knob, the FREQ, the LFO key, another layer: the scene stays, not a pixel of its place is drawn", still);
        check("no scene has the pink of a muted voice", !pink);
        type.style = 255;
        view_show(&type);
        check("a style that is not in the list: the first one's scene", scene_shown(STYLE_FLOOR));
        view_show(&m);
    }
    /* no link between the voices: whichever voice is selected, nothing is drawn between the boxes and at the right of the value line */
    for (i = 0; i < DRONE_VOICES; i++) {
        m.selected = (uint8_t)i;
        m.bow_source = (uint8_t)(i + 1u);       /* a source is a BOW's: on a REED it draws nothing */
        view_show(&m);
        check("a voice selected, its style no BOW: the band over the boxes and the right of the value line are empty", pixels_of(VIEW_NIGHT, 0, 190, 240, 22) == 240 * 22
              && pixels_of(VIEW_NIGHT, 138, 174, 94, 14) == 94 * 14 && as_if_drawn_again(&m));
    }
    m.selected = 0;
    m.bow_source = 0;
    view_show(&m);
    {   /* OP5 is the BOW always: five layers, its top line says BOW, and ALGORITHM is its SOURCE in each (no STYLE name); OP1 to OP4 have the STYLE there, with 3 layers
         * (a RUNGLER, METAL or FORMULA 4), and no BOW's layers or knobs */
        view_model_t op5 = m, op1 = m;
        uint32_t layer, ok = 1, squares = 1;
        op5.selected = DRONE_STRING_VOICE;
        op5.style = STYLE_BOW;
        op5.knob[PLAY_STYLE] = STYLE_BOW;
        op5.bow_source = 1;
        op5.touched = PANEL_ENC_KIND;
        for (layer = 0; layer < PANEL_PLAY_LAYERS; layer++) {    /* its own five: the howl's two are tested with the howl */
            op5.layer = (uint8_t)layer;
            view_show(&op5);
            ok &= pixels_of(VIEW_WHITE, 56, 4, 60, 18) > 60 && as_if_drawn_again(&op5);          /* BOW at the left of the top line */
            squares &= squares_are(panel_play_layers(PANEL_PLAY_BOW), layer);
            view_play_value_text(text, &op5, panel_play_knob(op5.touched, op5.layer, PANEL_PLAY_BOW));
            ok &= same(text, "SOURCE OP1") && pixels_of(VIEW_WHITE, 8, 174, 224, 14) > 60;       /* ALGORITHM was turned last */
            if (layer == 3u) {
                op5.touched = PANEL_ENC_VALUES + 1;
                view_show(&op5);
                view_bow_source_text(text, &op5);
                ok &= same(text, "OP1") && pixels_of(VIEW_LILAC, 232 - 46, 174, 46, 14) > 20 && as_if_drawn_again(&op5);
                op5.touched = PANEL_ENC_KIND;
            }
            save(directory, layer == 0u ? "9a0_play_op5_bow_layer1" : layer == 3u ? "9a3_play_op5_bow_layer4" : layer == 4u ? "9a4_play_op5_bow_layer5" : layer == 1u ? "9a1_play_op5_bow_layer2" : "9a2_play_op5_bow_layer3");
        }
        check("OP5, the BOW, on its five layers: BOW in the top line, five squares with the one in hand yellow, ALGORITHM is the SOURCE in each, SOURCE OP1 on the value line, and at its right in the fourth", ok && squares);
        {
            static const uint8_t kinds[2] = { STYLE_FLOOR, STYLE_RUNGLER };
            uint32_t st;
            for (st = 0, ok = 1, squares = 1; st < 2u; st++) {
                op1 = m;
                op1.selected = 0;
                op1.style = kinds[st];
                op1.knob[PLAY_STYLE] = kinds[st];
                op1.touched = PANEL_ENC_KIND;
                op1.layer = 0;
                view_show(&op1);
                view_play_value_text(text, &op1, panel_play_knob(op1.touched, op1.layer, panel_play_kind(op1.style)));
                ok &= same(text, st ? "RUNG" : "FLOOR") && pixels_of(VIEW_WHITE, 8, 174, 120, 14) > 60 && as_if_drawn_again(&op1);
                squares &= squares_are(panel_play_layers(panel_play_kind(kinds[st])), 0);       /* each kind's own keys and its loop's two */
                save(directory, st ? "9b1_play_op1_rung" : "9b0_play_op1_floor");
            }
            check("OP1 as a FLOOR (no design in this model) and as a RUNG: ALGORITHM is the STYLE, its name on the value line; keys 1 and 2 and the loop on 3 and 4, key 4 and the loop on 5 and 6 for the RUNG, and the fixed three", ok && squares
                  && panel_play_layers(panel_play_kind(STYLE_FLOOR)) == (0x0Fu | PANEL_PLAY_FIXED) && panel_play_layers(panel_play_kind(STYLE_RUNGLER)) == (0x3Bu | PANEL_PLAY_FIXED));
        }
        view_show(&m);
    }
    {   /* ALGORITHM is the STYLE in every layer: it has no dial, so the value line shows the style its knob is on */
        view_model_t styled = m;
        styled.knob[PLAY_STYLE] = STYLE_GROWL;
        styled.knob[PLAY_SPEED] = 127;
        styled.touched = PANEL_ENC_KIND;
        view_show(&styled);
        view_play_value_text(text, &styled, panel_play_knob(styled.touched, styled.layer, 0));
        check("ALGORITHM was turned last in the first layer: its style's name below, large, and no dial's name in white", same(text, "GROWL")
              && pixels_of(VIEW_WHITE, 8, 174, 120, 14) > 100 && pixels_of(VIEW_WHITE, 0, 150, 240, 14) == 0 && as_if_drawn_again(&styled));
        check("KNOB2 is the SPEED, all up: its line at the end, its name under its dial", near(knob_line(1), 192) && no_arc(1)
              && pixels_of(VIEW_LILAC, 66, 150, 52, 14) > 20);
        styled.knob[PLAY_STYLE] = STYLE_TIDE;
        watch();
        view_show(&styled);
        check("ALGORITHM a click up: the value line is drawn again, no more", draws > 0 && top_drawn >= 174 && bottom_drawn <= 188
              && as_if_drawn_again(&styled));
        styled.layer = 1;
        view_show(&styled);
        check("the second layer after that: the STYLE's name stays on the value line", pixels_of(VIEW_WHITE, 8, 174, 120, 14) > 60 && as_if_drawn_again(&styled));
        styled.knob[PLAY_STYLE] = STYLE_GROWL;
        view_show(&styled);
        view_play_value_text(text, &styled, panel_play_knob(styled.touched, styled.layer, 0));
        check("ALGORITHM turned in the second layer: the new STYLE's name", same(text, "GROWL") && as_if_drawn_again(&styled));
        styled.layer = 2;
        view_show(&styled);
        check("and in the third, with its wide value line", pixels_of(VIEW_WHITE, 8, 174, 120, 14) > 60 && as_if_drawn_again(&styled));
        view_show(&m);
    }
    {   /* Kevin's GLASS (2026-12-21, tools/designs/glass.json), as the FM-1 draws it: white key 1 FREQ (his "FRQ" is the design's FREQ knob, the voice's FREQ, named FREQ on every voice), LP, RES,
         * SHP; white key 2 FRQ and three knobs with no name, their dials drawn; white key 3 TIME, LP, RES, POL; the squares of keys 1 to 3 and 8 to 10, none of key 4 */
        static const char *const names[3][4] = { { "FREQ", "LP", "RES", "SHP" }, { "FRQ", "", "", "" }, { "TIME", "LP", "RES", "POL" } };
        view_model_t g = m;
        uint32_t key, n, ok = style_design(STYLE_GLASS) != 0;
        g.page = PANEL_PLAY;
        g.style = STYLE_GLASS;
        g.knob[PLAY_STYLE] = STYLE_GLASS;
        g.design = style_design(STYLE_GLASS);
        g.touched = PANEL_ENC_KIND;             /* ALGORITHM: no dial is the one turned last */
        for (key = 0; key < 3u && ok; key++) {
            g.layer = key;
            view_reset();
            view_show(&g);
            for (n = 0; n < 4u; n++)
                ok &= pixels_of(VIEW_LILAC, 10 + 56 * (int)n, 150, 52, 14) == (int)tall_pixels(names[key][n]) && knob_line(n) >= 0;
            ok &= squares_are(1u << 0 | 1u << 1 | 1u << 2 | PANEL_PLAY_FIXED, key) && as_if_drawn_again(&g);
            if (key == 2u)
                save(directory, "9c1_play_glass_designed_key3");
        }
        check("Kevin's GLASS on the screen: key 1 FREQ, LP, RES, SHP; key 2 FRQ and three dials with no name; key 3 TIME, LP, RES, POL; squares of keys 1 to 3 and 8 to 10", ok);
    }
    {   /* a designed voice (Kevin, 2026-12-07): its design's keys and knobs alone, each knob by its design's name, its place in percent; the VCA on white key 7 (his D5) */
        static const uint8_t place[3] = { 0, 64, 127 };
        static const char *const mov_at[3] = { "MOV 0%", "MOV 50%", "MOV 100%" };
        view_model_t d = m, reed;
        uint32_t at, n, ok = 1;
        char want[32];
        d.page = PANEL_PLAY;
        d.style = STYLE_FLOOR;
        d.knob[PLAY_STYLE] = STYLE_FLOOR;
        d.design = &view_test_floor;
        d.freq = 42u * 128u + 3u;
        d.layer = 0;
        d.design_place[1] = 64;
        d.design_place[2] = 0;
        d.knob[PLAY_TONE] = 99;                 /* the voice's own TONE: on no key of a designed voice */
        cable(d.banked_mod[PLAY_BANKED_SPEED], KNOB_FROM_LFO + 2, 38);      /* and amounts of another style: no marks */
        cable(d.banked_mod[PLAY_BANKED_FREQ], KNOB_FROM_LFO + 2, 12);
        d.touched = PANEL_ENC_VALUES + 1;
        view_reset();
        view_show(&d);
        check("its white key 1: FREQ, MOV (turned last, white) and GRIT under the dials, KNOB4 empty", pixels_of(VIEW_LILAC, 10, 150, 52, 14) == (int)tall_pixels("FREQ")
              && pixels_of(VIEW_WHITE, 66, 150, 52, 14) == (int)tall_pixels("MOV") && pixels_of(VIEW_LILAC, 122, 150, 52, 14) == (int)tall_pixels("GRIT")
              && pixels_of(VIEW_LILAC, 178, 150, 52, 14) == 0 && pixels_of(VIEW_WHITE, 178, 150, 52, 14) == 0
              && near(knob_line(1), 64 * 192 / 127) && near(knob_line(2), 0) && knob_line(0) >= 0 && as_if_drawn_again(&d));
        check("its KNOB4, which the design does not have, draws nothing: no ring, no name, no marks (Kevin: \"if not done in craft, it's not showing\")",
              pixels_of(VIEW_NIGHT, VIEW_DIAL_X(3) - VIEW_DIAL_HALF, VIEW_DIAL_Y - VIEW_DIAL_HALF, VIEW_DIAL_SIZE, VIEW_DIAL_ROWS + FONT_TALL_H + 7)
              == (int)VIEW_DIAL_SIZE * (VIEW_DIAL_ROWS + FONT_TALL_H + 7));
        check("marks under its dials: the FREQ knob's, its FREQ's amounts (LFO 3: 12), and none of another style's amounts (SPEED's) under MOV or GRIT",
              pixels_of(VIEW_LILAC, VIEW_DIAL_X(0) - 23 + 8, 166, 3, 5) == 15 && pixels_of(VIEW_LILAC, VIEW_DIAL_X(1) - 23, 166, 2 * 56, 5) == 0
              && pixels_of(VIEW_TURQUOISE, 13, 166, 4 * 56, 5) == 0);
        check("its squares: white keys 1 and 2 (its design's) and 8 to 10 (the fixed three), the first in hand", squares_are(1u << 0 | 1u << 1 | PANEL_PLAY_FIXED, 0));
        save(directory, "9c0_play_designed_key1");
        for (at = 0; at < 3u; at++) {
            d.design_place[1] = place[at];
            view_show(&d);
            view_play_value_text(text, &d, PANEL_PLAY_DESIGN + 1);
            ok &= same(text, mov_at[at]) && near(knob_line(1), place[at] * 192 / 127) && as_if_drawn_again(&d);
        }
        d.design_place[1] = 200;                /* past 127 (a record not ours): 127 */
        view_play_value_text(text, &d, PANEL_PLAY_DESIGN + 1);
        check("a designed knob's value line: its name and its place in percent, MOV 0%, 50%, 100%; a place past 127 is 127", ok && same(text, "MOV 100%"));
        d.design_place[1] = 64;
        reed = d;
        reed.style = STYLE_REED;
        reed.design = 0;
        view_play_value_text(want, &reed, PANEL_PLAY_FREQ);
        view_play_value_text(text, &d, PANEL_PLAY_FREQ);
        check("its FREQ knob's line is the FREQ's, as on any voice", same(text, want) && !strncmp(text, "FREQ ", 5));
        {   /* its FREQ knob's dial is its place within the design's range (Kevin's D19): 0 % at freq_left, 100 % at freq_right, held there outside it */
            static design_t ranged;
            static const uint16_t at[5] = { 435, 4633, 8832, 100, 9000 };
            static const int want_line[5] = { 0, 96, 192, 0, 192 };
            view_model_t r = d;
            uint32_t k, ok_dial = 1;
            ranged = view_test_floor;
            ranged.freq_left = 435, ranged.freq_right = 8832;
            r.design = &ranged;
            for (k = 0; k < 5u; k++) {
                r.freq = at[k];
                view_show(&r);
                ok_dial &= near(knob_line(0), want_line[k]) && as_if_drawn_again(&r);
            }
            check("a design's FREQ knob: its dial at its place in the design's range, 435 .. 8832 (0, 50 and 100 %), and held at the ends outside it", ok_dial);
            view_show(&d);
        }
        watch();
        d.design_place[1] = 65;
        view_show(&d);
        check("a click of a designed knob draws its line again", draws > 0 && as_if_drawn_again(&d));
        {   /* its cables (knob.h; Kevin, 2026-12-17: "A knob is a global function to any parameters ... the lfo and the envelope"): with the LFO key held, the LFO's amount on a designed knob,
             * "MOV +40", its mark and its range in turquoise; with the ENV key, the envelope's; a fourth source on a knob that has three: "MOV 3 MAX" (his D3) */
            view_model_t c = d;
            view_dial_t dial;
            c.lfo_held = 1;
            c.amount_touched = PANEL_ENC_VALUES + 1;
            c.bank_lfo = 2;
            c.bank_low[2] = -32767, c.bank_high[2] = 32767, c.bank_out[2] = 0;
            view_show(&c);
            view_amount_line_text(text, &c);
            check("the LFO key held on a designed knob with no cable: its amount, 0", same(text, "MOV +0") && as_if_drawn_again(&c));
            c.amount_touched = PANEL_ENC_VALUES;        /* the design's FREQ knob: the FREQ's amount, as PRESETS sets it (Kevin: "every knob the same") */
            cable(c.banked_mod[PLAY_BANKED_FREQ], KNOB_FROM_LFO + 2, 40);
            view_show(&c);
            view_amount_line_text(text, &c);
            dial = view_play_dial(&c, 0, 0);
            check("the LFO key held on the FREQ knob: \"FREQ +40\", the LFO's range in turquoise, its mark turquoise, FREQ bright", same(text, "FREQ +40")
                  && dial.ink == VIEW_TURQUOISE && dial.from < dial.knob && dial.to > dial.knob && pixels_of(VIEW_TURQUOISE, VIEW_DIAL_X(0) - 23 + 8, 166, 3, 5) == 15
                  && pixels_of(VIEW_WHITE, 10, 150, 52, 14) == (int)tall_pixels("FREQ") && as_if_drawn_again(&c));
            cable(c.banked_mod[PLAY_BANKED_FREQ], KNOB_FROM_LFO + 2, 0);
            c.amount_touched = PANEL_ENC_VALUES + 1;
            c.design_mod[1][1] = (knob_mod_t){ KNOB_FROM_LFO + 2u, 40 };
            view_show(&c);
            view_amount_line_text(text, &c);
            dial = view_play_dial(&c, 1, 0);
            check("a cable of the LFO on MOV: \"MOV +40\", its mark turquoise under MOV's dial, MOV bright", same(text, "MOV +40") && pixels_of(VIEW_TURQUOISE, VIEW_DIAL_X(1) - 23 + 8, 166, 3, 5) == 15
                  && pixels_of(VIEW_WHITE, 66, 150, 52, 14) == (int)tall_pixels("MOV") && as_if_drawn_again(&c));
            c.design_mod[1][1].amount = 100;
            dial = view_play_dial(&c, 1, 0);
            check("amount 100 from the middle: the knob's whole travel each way, in turquoise", dial.from == 0 && dial.to == VIEW_DIAL_STEPS && dial.ink == VIEW_TURQUOISE
                  && near(dial.dot, 64 * 192 / 127));
            c.bank_lfo = 5;
            c.design_mod[1][0] = (knob_mod_t){ KNOB_FROM_LFO + 3u, -20 }, c.design_mod[1][2] = (knob_mod_t){ KNOB_FROM_ENV + 1u, 30 };
            view_show(&c);
            view_amount_line_text(text, &c);
            check("three cables on MOV and another LFO chosen: the line says the knob is full, \"MOV 3 MAX\"", same(text, "MOV " KNOB_FULL_TEXT) && as_if_drawn_again(&c));
            c.bank_lfo = 3;
            view_amount_line_text(text, &c);
            check("one of its three: its amount", same(text, "MOV -20"));
            c.lfo_held = 0, c.env_held = 1, c.env_shown = 1, c.env_level[1] = 16384;
            c.design_mod[1][0] = c.design_mod[1][1] = (knob_mod_t){ 0, 0 };
            c.design_place[1] = 0;
            view_show(&c);
            view_amount_line_text(text, &c);
            dial = view_play_dial(&c, 1, 0);
            check("the ENV key held on MOV: the envelope's amount, \"MOV +30\"; the dial from 0 to 30 % in turquoise, its dot where the envelope has it now", same(text, "MOV +30")
                  && dial.from == 0 && near(dial.to, 192 * 30 / 100) && near(dial.dot, 192 * 15 / 100) && dial.ink == VIEW_TURQUOISE
                  && pixels_of(VIEW_WHITE, 66, 150, 52, 14) == (int)tall_pixels("MOV") && as_if_drawn_again(&c));
            c.env_shown = 4;
            view_amount_line_text(text, &c);
            check("another envelope: its amount, none", same(text, "MOV +0"));
            c.amount_touched = PANEL_ENC_VALUES + 3;    /* KNOB4, which FLOOR's white key 1 does not have */
            view_amount_line_text(text, &c);
            check("the ENV key on a knob that holds nothing: no line, as with the LFO key (step 2: the ENV key is on every knob, no more on the VCA's alone)", same(text, ""));
            c.env_held = 0;
            c.design_mod[1][2] = (knob_mod_t){ KNOB_FROM_LFO + 2u, 100 };
            c.design_place[1] = 64;
            dial = view_play_dial(&c, 1, 0);
            check("no key held: the range all its cables move it over, in yellow", dial.from == 0 && dial.to == VIEW_DIAL_STEPS && dial.ink == VIEW_YELLOW);
            view_show(&d);
        }
        view_show(&reed);
        check("its style changes to one with no design: TONE, SPD, GRIT again", pixels_of(VIEW_LILAC, 10, 150, 52, 14) == (int)tall_pixels("TONE")
              && pixels_of(VIEW_WHITE, 66, 150, 52, 14) == (int)tall_pixels("SPD") && as_if_drawn_again(&reed));
        view_show(&d);
        check("and back: its design's", pixels_of(VIEW_LILAC, 10, 150, 52, 14) == (int)tall_pixels("FREQ") && pixels_of(VIEW_WHITE, 66, 150, 52, 14) == (int)tall_pixels("MOV")
              && pixels_of(VIEW_LILAC, VIEW_DIAL_X(0) - 23 + 8, 166, 3, 5) == 15 && as_if_drawn_again(&d));     /* its FREQ knob's mark: the FREQ's amount of LFO 3 */
        d.layer = 1;
        d.touched = PANEL_ENC_VALUES + 3;
        d.design_place[7] = 127;
        view_show(&d);
        view_play_value_text(text, &d, panel_voice_knob(d.touched, d.layer, 0, d.design));
        check("its white key 2: FBK, TONE, GRIT, POL (turned last, POL 100%)", pixels_of(VIEW_LILAC, 10, 150, 52, 14) == (int)tall_pixels("FBK")
              && pixels_of(VIEW_LILAC, 66, 150, 52, 14) == (int)tall_pixels("TONE") && pixels_of(VIEW_LILAC, 122, 150, 52, 14) == (int)tall_pixels("GRIT")
              && pixels_of(VIEW_WHITE, 178, 150, 52, 14) == (int)tall_pixels("POL") && same(text, "POL 100%") && near(knob_line(3), VIEW_DIAL_STEPS) && as_if_drawn_again(&d));
        save(directory, "9c1_play_designed_key2");
        {   /* a switch (Kevin, 2026-12-11: "rotate left value 1, rotate right value 2, no percent"): white key 2's KNOB2 an unnamed two-valued value, KNOB3 the loop's polarity, KNOB4 its order; KNOB1 a plain knob.
             * Its dial is at an end, its line the value's name alone (no knob name, no percent), the first at 0 to 63 and the second at 64 to 127 (a place saved before the switch) */
            static const design_target_t target[] = { { (uint16_t)offsetof(drone_voice_controls_t, howl_invert), DESIGN_U8, DESIGN_ADD, 0, 1, 0, 0 },
                                                      { (uint16_t)offsetof(drone_voice_controls_t, howl_low_last), DESIGN_U8, DESIGN_ADD, 0, 1, 0, 0 },
                                                      { (uint16_t)offsetof(drone_voice_controls_t, fold), DESIGN_U8, DESIGN_ADD, 0, 1, 0, 0 },
                                                      { (uint16_t)offsetof(drone_voice_controls_t, noise), DESIGN_U8, DESIGN_ADD, 0, 127, 0, 0 } };
            static const design_link_t link[] = { { 4, 3, DESIGN_EVEN, 0, 100 }, { 5, 2, DESIGN_EVEN, 0, 1 }, { 6, 0, DESIGN_EVEN, 0, 1 }, { 7, 1, DESIGN_EVEN, 0, 1 } };
            static const design_t switches = { .key_name = { [0] = "SOUND", [1] = "FEEDBACK" }, .knob_name = VIEW_TEST_NAMES, .designed = 0xF0ull, .switched = 0xE0ull, .freq_slot = DESIGN_NO_SLOT,
                                               .target = target, .targets = 4, .link = link, .links = 4 };
            static const struct { uint32_t slot, place; const char *want; } says[] = {
                { 6, 0, "+" }, { 6, 63, "+" }, { 6, 64, "- INVERTED" }, { 6, 127, "- INVERTED" }, { 7, 0, "LP > FOLD" }, { 7, 63, "LP > FOLD" }, { 7, 64, "FOLD > LP" }, { 7, 127, "FOLD > LP" },
                { 5, 0, "1" }, { 5, 127, "2" }, { 4, 64, "FBK 50%" } };
            view_model_t s = d;
            uint32_t i, ok_says = 1, ok_dials = 1, drawn_ok = 1;
            s.design = &switches;
            memset(s.design_place, 0, sizeof s.design_place);
            for (i = 0; i < sizeof says / sizeof says[0]; i++) {
                s.design_place[says[i].slot] = (uint8_t)says[i].place;
                s.touched = PANEL_ENC_VALUES + says[i].slot - 4u;
                view_show(&s);
                view_play_value_text(text, &s, panel_voice_knob(s.touched, s.layer, 0, s.design));
                ok_says &= same(text, says[i].want);
                ok_dials &= near(knob_line(says[i].slot - 4u), (says[i].slot == 4u ? 64 : says[i].place >= 64u ? 127 : 0) * 192 / 127);
                drawn_ok &= as_if_drawn_again(&s) && (says[i].slot == 4u || (!strchr(text, '%') && pixels_of(VIEW_WHITE, 8, VIEW_DIAL_VALUE_Y, VIEW_DIAL_VALUE_W, 14) > 0));
                s.design_place[says[i].slot] = 0;
            }
            check("a switch's line is its value's name, a plain knob's still its name and percent", ok_says);
            check("a switch's dial is at its left end or its right end, whatever place it was saved at", ok_dials);
            check("a switch's line is drawn, with no percent, within the line's width; as if drawn again", drawn_ok);
            check("the value texts fit the line and use the font's characters", font_text_width("- INVERTED", 2) <= VIEW_DIAL_VALUE_W && font_text_width("FOLD > LP", 2) <= VIEW_DIAL_VALUE_W
                  && font_rows('+') && font_rows('-') && font_rows('>') && font_rows('1') && font_rows('2'));
        }
        {   /* a REED's switch (Kevin, 2026-12-16: "create a switch to revert the resonance waive form, like it is backward"): its KNOB2 says the way the wave is read */
            static const design_target_t target[] = { { (uint16_t)offsetof(drone_voice_controls_t, mod_sync), DESIGN_U8, DESIGN_ADD, 0, 2, 0, 0 },
                                                      { (uint16_t)offsetof(drone_voice_controls_t, block[0].kind), DESIGN_U8, DESIGN_ADD, 0, 2, 0, 1 },
                                                      { (uint16_t)offsetof(drone_voice_controls_t, pd_back), DESIGN_U8, DESIGN_ADD, 0, 1, 0, 0 },
                                                      { (uint16_t)offsetof(drone_voice_controls_t, noise), DESIGN_U8, DESIGN_ADD, 0, 127, 0, 0 } };
            static const design_link_t link[] = { { 4, 3, DESIGN_EVEN, 0, 100 }, { 5, 2, DESIGN_EVEN, 0, 1 }, { 6, 0, DESIGN_EVEN, 0, 2 }, { 7, 1, DESIGN_EVEN, -1, 1 } };
            static const design_t backward = { .key_name = { [0] = "SOUND", [1] = "FEEDBACK" }, .knob_name = VIEW_TEST_NAMES, .designed = 0xF0ull, .switched = 0xE0ull, .freq_slot = DESIGN_NO_SLOT,
                                               .target = target, .targets = 4, .link = link, .links = 4 };
            view_model_t s = d;
            int ok;
            s.design = &backward;
            memset(s.design_place, 0, sizeof s.design_place);
            s.touched = PANEL_ENC_VALUES + 1;
            view_show(&s);
            view_play_value_text(text, &s, panel_voice_knob(s.touched, s.layer, 0, s.design));
            ok = same(text, "FORWARD");
            s.design_place[5] = 127;
            view_show(&s);
            view_play_value_text(text, &s, panel_voice_knob(s.touched, s.layer, 0, s.design));
            check("a PD RESO's switch says FORWARD and BACKWARD, within the line", ok && same(text, "BACKWARD") && font_text_width("BACKWARD", 2) <= VIEW_DIAL_VALUE_W
                  && font_text_width("FORWARD", 2) <= VIEW_DIAL_VALUE_W);
            {   /* a knob on a value of three places says the value's name too, never a percent (Kevin, 2026-12-16: "don'T use percentage when it's discreet values for the knobs"):
                 * KNOB3 the sync of a REED's second oscillator, KNOB4 a VCO's wave (the style's own is its second, SQUARE); the dial is on the value's stop */
                static const struct { uint32_t slot, place; const char *want; uint32_t stop; } says[] = {
                    { 6, 0, "SYNC OFF", 0 }, { 6, 31, "SYNC OFF", 0 }, { 6, 64, "SYNC RATIO", 64 }, { 6, 70, "SYNC RATIO", 64 }, { 6, 127, "SYNC HARD", 127 },
                    { 7, 0, "SAW", 0 }, { 7, 64, "SQUARE", 64 }, { 7, 127, "TRIANGLE", 127 } };
                uint32_t i, ok_says = 1, ok_dials = 1;
                for (i = 0; i < sizeof says / sizeof says[0]; i++) {
                    memset(s.design_place, 0, sizeof s.design_place);
                    s.design_place[says[i].slot] = (uint8_t)says[i].place;
                    s.touched = PANEL_ENC_VALUES + says[i].slot - 4u;
                    view_show(&s);
                    view_play_value_text(text, &s, panel_voice_knob(s.touched, s.layer, 0, s.design));
                    ok_says &= same(text, says[i].want) && font_text_width(says[i].want, 2) <= VIEW_DIAL_VALUE_W;
                    ok_dials &= near(knob_line(says[i].slot - 4u), says[i].stop * 192 / 127);
                }
                check("a knob on three values says each value's name, within the line: SYNC OFF, SYNC RATIO, SYNC HARD; SAW, SQUARE, TRIANGLE", ok_says);
                check("and its dial is on the value's stop: left, middle, right", ok_dials);
            }
            {   /* a designed GLASS's Feedback Polarity (Macro Craft, 2026-12-21): its switch says + and - INVERTED, as white key 3's POLARITY */
                static const design_target_t fb_target[] = { { (uint16_t)offsetof(drone_voice_controls_t, fb_invert), DESIGN_U8, DESIGN_ADD, 0, 1, 0, 0 } };
                static const design_link_t fb_link[] = { { 4, 0, DESIGN_EVEN, 0, 1 } };
                static const design_t polarity = { .key_name = { [0] = "SOUND", [1] = "FEEDBACK" }, .knob_name = VIEW_TEST_NAMES, .designed = 0x10ull, .switched = 0x10ull, .freq_slot = DESIGN_NO_SLOT,
                                                   .target = fb_target, .targets = 1, .link = fb_link, .links = 1 };
                s.design = &polarity;
                memset(s.design_place, 0, sizeof s.design_place);
                s.touched = PANEL_ENC_VALUES;
                view_show(&s);
                view_play_value_text(text, &s, panel_voice_knob(s.touched, s.layer, 0, s.design));
                ok = same(text, "+");
                s.design_place[4] = 127;
                view_show(&s);
                view_play_value_text(text, &s, panel_voice_knob(s.touched, s.layer, 0, s.design));
                check("a designed GLASS's Feedback Polarity says + and - INVERTED", ok && same(text, "- INVERTED"));
            }
            {   /* and its Feedback Filter, a switch of five values: each its name */
                static const design_target_t filter_target[] = { { (uint16_t)offsetof(drone_voice_controls_t, fb_filter), DESIGN_U8, DESIGN_ADD, 0, 4, 0, 0 } };
                static const design_link_t filter_link[] = { { 4, 0, DESIGN_EVEN, 0, 4 } };
                static const design_t filters = { .key_name = { [0] = "SOUND", [1] = "FEEDBACK" }, .knob_name = VIEW_TEST_NAMES, .designed = 0x10ull, .switched = 0x10ull, .freq_slot = DESIGN_NO_SLOT,
                                                  .target = filter_target, .targets = 1, .link = filter_link, .links = 1 };
                static const char *const want[5] = { "FILTER OFF", "LADDER", "MS-20", "POLIVOKS", "WASP" };
                uint32_t i;
                s.design = &filters;
                for (i = 0, ok = 1; i < 5u; i++) {
                    memset(s.design_place, 0, sizeof s.design_place);
                    s.design_place[4] = (uint8_t)design_stepped(&filters, 4, 0, (int32_t)i);
                    view_show(&s);
                    view_play_value_text(text, &s, panel_voice_knob(s.touched, s.layer, 0, s.design));
                    ok &= same(text, want[i]) && font_text_width(want[i], 2) <= VIEW_DIAL_VALUE_W;
                }
                check("a designed GLASS's Feedback Filter says FILTER OFF, LADDER, MS-20, POLIVOKS, WASP", ok);
            }
        }
        d.layer = PANEL_PLAY_BAND_LAYER;        /* white key 3: the band, as on every voice (Kevin, 2026-12-08) */
        d.touched = PANEL_ENC_VALUES;
        d.knob[PLAY_HP] = 40;
        cable(d.banked_mod[PLAY_BANKED_HP], KNOB_FROM_LFO + 3, 50);
        view_show(&d);
        view_play_value_text(text, &d, panel_voice_knob(d.touched, d.layer, 0, d.design));
        check("its white key 3: the band, HP, POS (dim: HP alone is no band-pass) and LP under the dials, HP's line in hertz, and the LFO's marks under HP", same(text, "HP 180 HZ")
              && pixels_of(VIEW_WHITE, 10, 150, 52, 14) == (int)tall_pixels("HP") && pixels_of(VIEW_DIM, 66, 150, 52, 14) == (int)tall_pixels("POS")
              && pixels_of(VIEW_LILAC, 178, 150, 52, 14) == (int)tall_pixels("LP") && pixels_of(VIEW_LILAC, 13, 166, 48, 5) > 0 && as_if_drawn_again(&d));
        save(directory, "9c4_play_designed_band");
        d.knob[PLAY_HP] = 0;
        cable(d.banked_mod[PLAY_BANKED_HP], KNOB_FROM_LFO + 3, 0);
        d.layer = PANEL_PLAY_VCA_LAYER;
        d.touched = PANEL_ENC_VALUES + 3;
        view_show(&d);
        for (n = 0, ok = 1; n < 3u; n++)
            ok &= pixels_of(VIEW_NIGHT, VIEW_DIAL_X(n) - VIEW_DIAL_HALF, VIEW_DIAL_Y - VIEW_DIAL_HALF, VIEW_DIAL_SIZE, VIEW_DIAL_ROWS + FONT_TALL_H + 7)
                  == (int)VIEW_DIAL_SIZE * (VIEW_DIAL_ROWS + FONT_TALL_H + 7);
        view_play_value_text(text, &d, panel_voice_knob(d.touched, d.layer, 0, d.design));
        check("its white key 7: the VCA on KNOB4 alone (Kevin's D5), nothing drawn for the three others (the howl's CUTOFF, RESO and FOLD)", ok && pixels_of(VIEW_WHITE, 178, 150, 52, 14) == (int)tall_pixels("VCA")
              && same(text, "VCA 100%") && as_if_drawn_again(&d));
        save(directory, "9c2_play_designed_key7");
        d.design = &view_test_design;      /* a knob on key 11 too */
        d.layer = 10;
        d.touched = PANEL_ENC_VALUES;
        d.design_place[40] = 30;
        view_show(&d);
        check("a key past the fixed three (white key 11): its own place in yellow, keys 1, 2 and 8 to 10 in lilac", squares_are(1u << 0 | 1u << 1 | 1u << 10 | PANEL_PLAY_FIXED, 10)
              && as_if_drawn_again(&d));
        check("a name wider than its place, SHIMMER: cut to its first letters that fit, drawn in its place", pixels_of(VIEW_WHITE, 10, 150, 52, 14) > 0
              && pixels_of(VIEW_WHITE, 10, 150, 52, 14) < (int)tall_pixels("SHIMMER") && pixels_of(VIEW_WHITE, 10, 150, 6, 14) == 0 && pixels_of(VIEW_WHITE, 56, 150, 6, 14) == 0);
        view_play_value_text(text, &d, PANEL_PLAY_DESIGN + 40);
        check("and its value line has its whole name: SHIMMER 24%", same(text, "SHIMMER 24%"));
        save(directory, "9c3_play_designed_key11");
        d.design = &view_test_floor;
        d.layer = 1;
        view_show(&d);
        check("back to a design with no key 11: its place cleared", squares_are(1u << 0 | 1u << 1 | PANEL_PLAY_FIXED, 1) && as_if_drawn_again(&d));
        view_show(&m);
    }
    {   /* a BOW voice: its dials are PRESS, SPEED, POINT; RING and BOUNCE in the second layer, BRIGHT in the third; each shows what it sets, not its place */
#define BOW_TEXTS 12u                   /* the string's seven knobs that have a place on the page, and the loop's five */
        static const struct { uint8_t layer, encoder, knob; const char *name; const char *at[3]; } five[BOW_TEXTS] = {
            { 0, PANEL_ENC_VALUES + 0, PLAY_TONE, "PRESS", { "AIR 100%", "PRESS 50%", "PRESS 100%" } },
            { 0, PANEL_ENC_VALUES + 1, PLAY_SPEED, "SPEED", { "SPEED 0%", "SPEED 50%", "SPEED 100%" } },
            { 0, PANEL_ENC_VALUES + 2, PLAY_GRIT, "POINT", { "POINT 40%", "POINT 12%", "POINT 3%" } },
            { 1, PANEL_ENC_VALUES + 1, PLAY_RING, "RING", { "RING 0.3 S", "RING 2.5 S", "RING 20 S" } },
            { 2, PANEL_ENC_VALUES + 2, PLAY_BRIGHT, "BRIGHT", { "BRIGHT 500", "BRIGHT 2.5K", "BRIGHT 12K" } },
            { 1, PANEL_ENC_VALUES + 3, PLAY_BOUNCE, "BOUNCE", { "BOUNCE 0%", "BOUNCE 50%", "BOUNCE 100%" } },
            { 3, PANEL_ENC_VALUES + 0, PLAY_STRUCTURE, "STRUCT", { "2ND X1.81", "2ND X2.00", "2ND X2.52" } },     /* the second partial: a gong, in tune, a bell */
            { 3, PANEL_ENC_VALUES + 1, PLAY_FEEDBACK, "FEEDBACK", { "FEEDBACK 0%", "FEEDBACK 100%", "FEEDBACK 198%" } },    /* 64 is as loud as it came */
            { 4, PANEL_ENC_VALUES + 0, PLAY_COMB, "COMB", { "COMB 0%", "COMB 50%", "COMB 100%" } },
            { 4, PANEL_ENC_VALUES + 1, PLAY_COMB_FREQ, "COMB FREQ", { "COMB FREQ 20 HZ", "COMB FREQ 323 HZ", "COMB FREQ 5.0 KHZ" } },  /* 20 Hz * 250^(step / 127) */
            { 4, PANEL_ENC_VALUES + 2, PLAY_CUTOFF, "CUTOFF", { "CUTOFF 20 HZ", "CUTOFF 650 HZ", "CUTOFF OFF" } },                /* 20 Hz * 1000^(step / 127); 127 no cut */
            { 4, PANEL_ENC_VALUES + 3, PLAY_RESONANCE, "RESONANCE", { "RESONANCE -3 DB", "RESONANCE 9 DB", "RESONANCE 22 DB" } },  /* the FILT page's dB */
        };
        static const uint8_t place[3] = { 0, 64, 127 };
        view_model_t bow = m, other_style = m;
        uint32_t who, at, width_ok = 1;
        int32_t lfo_amount;
        bow.style = STYLE_BOW;
        other_style.style = STYLE_REED;
        for (who = 0; who < BOW_TEXTS; who++)
            for (at = 0; at < 3u; at++) {
                bow.layer = five[who].layer;
                bow.touched = five[who].encoder;
                bow.knob[five[who].knob] = place[at];
                view_play_value_text(text, &bow, panel_play_knob(bow.touched, bow.layer, PANEL_PLAY_BOW));
                if (!same(text, five[who].at[at]))
                    printf("  the value line of %s at %u is \"%s\", wanted \"%s\"\n", five[who].name, place[at], text, five[who].at[at]);
                check("a BOW's value lines, at 0, 64 and 127: the real quantity (%, seconds, hertz), not the knob's place", same(text, five[who].at[at]));
                width_ok &= font_text_width(text, 2) <= (bow.layer >= 2 ? 224u : VIEW_DIAL_VALUE_W);
            }
        bow.knob[PLAY_RING] = 78;               /* the power-on values: about 4 s, about 3.6 kHz */
        bow.knob[PLAY_BRIGHT] = 79;
        view_play_value_text(text, &bow, PLAY_RING);
        check("RING at its power-on value, 78: RING 4.0 S", same(text, "RING 4.0 S"));
        view_play_value_text(text, &bow, PLAY_BRIGHT);
        check("BRIGHT at its power-on value, 79: BRIGHT 3.6K", same(text, "BRIGHT 3.6K"));
        check("each one fits the value line of its layer, the wide one of the third, fourth and fifth too", width_ok);
        {   /* PRESS: under 32 the bow is in the air and the line says how high ("AIR 63%"); from 32 on, the force ("PRESS 0%" at 32) */
            static const struct { uint8_t value; const char *text; } press_at[] = { { 0, "AIR 100%" }, { 12, "AIR 63%" }, { 31, "AIR 3%" }, { 32, "PRESS 0%" }, { 33, "PRESS 2%" },
                                                                                  { 48, "PRESS 25%" }, { 64, "PRESS 50%" }, { 96, "PRESS 75%" }, { 127, "PRESS 100%" } };
            uint32_t j;
            bow.layer = 0;
            for (j = 0; j < sizeof press_at / sizeof press_at[0]; j++) {
                bow.knob[PLAY_TONE] = press_at[j].value;
                view_play_value_text(text, &bow, PLAY_TONE);
                if (!same(text, press_at[j].text))
                    printf("  the value line of PRESS at %u is \"%s\", wanted \"%s\"\n", press_at[j].value, text, press_at[j].text);
                check("PRESS in the air: AIR and the height (0 is the top, 100 %); from 32, the force: PRESS 0% at 32, 50% at 64, 100% at 127", same(text, press_at[j].text));
            }
            other_style.knob[PLAY_TONE] = 12;
            view_play_value_text(text, &other_style, PLAY_TONE);
            check("another style's TONE is a part of the whole knob, never the air: TONE 9%", same(text, "TONE 9%"));
        }
        for (who = 0; who < BOW_TEXTS; who++)       /* every place of every knob fits the line, and the LFO key's line too */
            for (at = 0; at < 128u; at++) {
                bow.layer = five[who].layer;
                bow.touched = five[who].encoder;
                bow.knob[five[who].knob] = (uint8_t)at;
                view_play_value_text(text, &bow, five[who].knob);
                width_ok &= font_text_width(text, 2) <= (bow.layer >= 2 ? 224u : VIEW_DIAL_VALUE_W) && text[0] != 0;     /* the band's layer and a BOW's fourth and fifth: the wide line */
            }
        check("all 128 places of each: a line that fits, and a line", width_ok);
        for (who = 0; who < BOW_TEXTS; who++) {    /* the LFO key held: the value line is the name and the amount, "PRESS +38" */
            static const char *const amount_line[BOW_TEXTS] = { "PRESS +38", "SPEED +38", "POINT +38", "RING +38", "BRIGHT +38", "BOUNCE +38", "STRUCT +38",
                                                                "FEEDBACK +38", "COMB +38", "COMB FREQ +38", "CUTOFF +38", "RESONANCE +38" };
            static const uint8_t banked[BOW_TEXTS] = { PLAY_BANKED_TONE, PLAY_BANKED_SPEED, PLAY_BANKED_GRIT, PLAY_BANKED_RING, PLAY_BANKED_BRIGHT, PLAY_BANKED_BOUNCE,
                                                       PLAY_BANKED_STRUCTURE, PLAY_BANKED_FEEDBACK, PLAY_BANKED_COMB, PLAY_BANKED_COMB_FREQ, PLAY_BANKED_CUTOFF,
                                                       PLAY_BANKED_RESONANCE };
            bow.layer = five[who].layer;
            bow.amount_touched = five[who].encoder;
            bow.bank_lfo = 4;
            cable(bow.banked_mod[banked[who]], KNOB_FROM_LFO + 4, 38);
            view_amount_line_text(text, &bow);
            check("a BOW, the LFO key held: the name and the amount, PRESS +38, SPEED +38, POINT +38, RING +38, BRIGHT +38, BOUNCE +38, STRUCT +38, FEEDBACK +38, COMB +38, COMB FREQ +38, CUTOFF +38, RESONANCE +38",
                  same(text, amount_line[who]));
            other_style.layer = five[who].layer;
            other_style.amount_touched = five[who].encoder;
            other_style.bank_lfo = 4;
            cable(other_style.banked_mod[banked[who]], KNOB_FROM_LFO + 4, 38);
            view_amount_line_text(text, &other_style);
            check("another style: its TONE, SPEED and GRIT keep their names, and RING, BRIGHT, BOUNCE, STRUCTURE and the loop's five hold nothing", who < 3u ? same(text, who == 0 ? "TONE +38" : who == 1 ? "SPEED +38" : "GRIT +38")
                  : same(text, ""));
        }
        for (at = 0; at < 201u; at++) {       /* the LFO key's line at every amount of the widest name: BOUNCE -100 .. +100 fits the line (130 px) */
            bow.layer = 1;
            bow.amount_touched = PANEL_ENC_VALUES + 3;
            bow.bank_lfo = 4;
            cable(bow.banked_mod[PLAY_BANKED_BOUNCE], KNOB_FROM_LFO + 4, (int8_t)((int)at - 100));
            view_amount_line_text(text, &bow);
            width_ok &= font_text_width(text, 2) <= VIEW_DIAL_VALUE_W && !strncmp(text, "BOUNCE ", 7);
        }
        check("the LFO key's line for BOUNCE, at every amount from -100 to +100: it fits the value line", width_ok);
        cable(bow.banked_mod[PLAY_BANKED_BOUNCE], KNOB_FROM_LFO + 4, 38);
        lfo_amount = (int8_t)knob_mod_amount(bow.banked_mod[PLAY_BANKED_RING], KNOB_FROM_LFO + 4u);
        cable(bow.banked_mod[PLAY_BANKED_RING], KNOB_FROM_LFO + 4, 0);
        cable(bow.banked_mod[PLAY_BANKED_BRIGHT], KNOB_FROM_LFO + 4, 0);
        bow.layer = 0;
        bow.touched = PANEL_ENC_VALUES;
        bow.knob[PLAY_TONE] = 64;
        bow.knob[PLAY_GRIT] = 64;
        view_show(&bow);
        check("BOW, the first layer: PRESS's name under its dial in white, POINT's and SPEED's in lilac, KNOB4 empty; the value line, PRESS 50%",
              pixels_of(VIEW_WHITE, 8, 150, 52, 14) > 20 && pixels_of(VIEW_LILAC, 66, 150, 52, 14) > 20 && pixels_of(VIEW_LILAC, 122, 150, 52, 14) > 20
              && pixels_of(VIEW_LILAC, 178, 150, 52, 14) == 0 && knob_line(3) == -1 && pixels_of(VIEW_WHITE, 8, 174, 120, 14) > 60 && as_if_drawn_again(&bow));
        save(directory, "9b_play_bow_press");
        bow.touched = PANEL_ENC_VALUES + 2;
        view_show(&bow);
        save(directory, "9c_play_bow_point");
        bow.layer = 1;
        bow.touched = PANEL_ENC_VALUES + 1;
        view_show(&bow);
        check("BOW, the second layer: KNOB2 is RING, a dial with its line, its name in white and its time in the value line; KNOB4 is BOUNCE, a dial too; the others as on any voice",
              knob_line(1) >= 0 && near(knob_line(1), (int)(bow.knob[PLAY_RING] * VIEW_DIAL_STEPS / 127)) && pixels_of(VIEW_WHITE, 66, 150, 52, 14) > 20
              && pixels_of(VIEW_LILAC, 8, 150, 52, 14) > 20 && knob_line(3) >= 0 && near(knob_line(3), (int)(bow.knob[PLAY_BOUNCE] * VIEW_DIAL_STEPS / 127))
              && pixels_of(VIEW_LILAC, 178, 150, 52, 14) > 20 && as_if_drawn_again(&bow));
        save(directory, "9d_play_bow_ring");
        bow.touched = PANEL_ENC_VALUES + 3;
        bow.knob[PLAY_BOUNCE] = 127;            /* the widest line there is: BOUNCE 100%, 130 px, and nothing at its right */
        view_show(&bow);
        check("BOW, the second layer, KNOB4 turned last: BOUNCE's name in white, and BOUNCE 100% in the value line, nothing at its right",
              pixels_of(VIEW_WHITE, 178, 150, 52, 14) > 20 && pixels_of(VIEW_WHITE, 8, 174, 130, 14) > 100 && pixels_of(VIEW_LILAC, 138, 174, 94, 14) == 0
              && pixels_of(VIEW_WHITE, 138, 174, 94, 14) == 0 && as_if_drawn_again(&bow));
        save(directory, "9f_play_bow_bounce");
        bow.knob[PLAY_BOUNCE] = DRONE_STRING_BOUNCE_START;
        bow.touched = PANEL_ENC_VALUES + 1;
        bow.layer = 2;
        bow.touched = PANEL_ENC_VALUES + 2;
        view_show(&bow);
        check("BOW, the third layer: KNOB3 is BRIGHT alone (the band is on key 9), a dial with its line, its name in white, and the wide value line, BRIGHT 3.6K",
              knob_line(2) >= 0 && near(knob_line(2), (int)(bow.knob[PLAY_BRIGHT] * VIEW_DIAL_STEPS / 127)) && pixels_of(VIEW_WHITE, 122, 150, 52, 14) > 20
              && pixels_of(VIEW_LILAC, 8, 150, 52, 14) == 0 && pixels_of(VIEW_LILAC, 66, 150, 52, 14) == 0 && as_if_drawn_again(&bow));
        save(directory, "9e_play_bow_bright");
        cable(bow.banked_mod[PLAY_BANKED_BRIGHT], KNOB_FROM_LFO + 2, 100);       /* an LFO on it: the dial has its range arc, as the others' */
        bow.bank_lfo = 2;
        bow.bank_low[2] = -32767;               /* the LFO goes over its whole range */
        bow.bank_high[2] = 32767;
        view_show(&bow);
        check("an LFO on BRIGHT: its marks under the dial, and its range on the dial", pixels_of(VIEW_LILAC, 125 + 2 * 4, 166, 3, 5) > 5 && !no_arc(2) && as_if_drawn_again(&bow));
        (void)lfo_amount;
        bow.style = STYLE_GROWL;
        view_show(&bow);
        check("the voice's style changes to another one: its third key is its loop (Kevin's D15), KNOB3 the loop's FEEDBACK, with no LFO marks",
              panel_play_knob(PANEL_ENC_VALUES + 2u, 2, 0) == PANEL_PLAY_HOWL + DRONE_HOWL_FEEDBACK && knob_line(2) >= 0 && pixels_of(VIEW_LILAC, 125 + 2 * 4, 166, 3, 5) == 0
              && as_if_drawn_again(&bow));
        {   /* a BOW's fourth layer: STRUCTURE on KNOB1, FEEDBACK on KNOB2; five squares, the fourth in hand; KNOB3, KNOB4 and ALGORITHM hold nothing; the wide value line */
            bow.style = STYLE_BOW;
            bow.layer = 3;
            bow.touched = PANEL_ENC_VALUES;
            bow.knob[PLAY_STRUCTURE] = 127;
            cable(bow.banked_mod[PLAY_BANKED_STRUCTURE], KNOB_FROM_LFO + 2, 100);
            bow.bank_lfo = 2;
            view_show(&bow);
            check("BOW, the fourth layer: its squares, the fourth yellow and the others lilac frames", squares_are(panel_play_layers(PANEL_PLAY_BOW), 3));
            bow.knob[PLAY_FEEDBACK] = 64;
            bow.knob[PLAY_SYMPA] = 127;         /* saved by a voice of before: no dial shows it */
            view_show(&bow);
            check("and KNOB1 is STRUCTURE: its line at the top of the dial, its name in white under it, its LFO's mark and range; KNOB2 is FEEDBACK, a dial in its middle, its name in lilac; KNOB3 and KNOB4 hold nothing",
                  near(knob_line(0), 192) && pixels_of(VIEW_WHITE, 8, 150, 52, 14) > 20 && !no_arc(0) && pixels_of(VIEW_LILAC, 13 + 2 * 4, 166, 3, 5) > 5
                  && near(knob_line(1), 97) && pixels_of(VIEW_LILAC, 66, 150, 52, 14) > 20
                  && knob_line(2) == -1 && pixels_of(VIEW_LILAC, 122, 150, 52, 14) == 0 && knob_line(3) == -1 && pixels_of(VIEW_LILAC, 178, 150, 52, 14) == 0
                  && as_if_drawn_again(&bow));
            save(directory, "9g_play_bow_structure");
            bow.touched = PANEL_ENC_VALUES + 1;
            view_show(&bow);
            view_play_value_text(text, &bow, PLAY_FEEDBACK);
            check("FEEDBACK turned last, SOURCE SELF: its name in white, FEEDBACK 100% on the wide value line, and SELF in lilac at its right, its last column on the line's end, clear of the text",
                  same(text, "FEEDBACK 100%") && pixels_of(VIEW_WHITE, 66, 150, 52, 14) > 20 && pixels_of(VIEW_LILAC, 8, 150, 52, 14) > 20
                  && pixels_of(VIEW_WHITE, 8, 174, 224, 14) > 100 && last_column_of(VIEW_WHITE, 8, 174, 224, 14) > 138 && last_column_of(VIEW_WHITE, 8, 174, 224, 14) < 232 - 46 - 8
                  && pixels_of(VIEW_LILAC, 232 - 46, 174, 46, 14) > 40 && last_column_of(VIEW_LILAC, 8, 174, 224, 14) >= 230 && pixels_of(VIEW_LILAC, 8, 174, 232 - 46 - 8, 14) == 0
                  && as_if_drawn_again(&bow));
            save(directory, "9h_play_bow_feedback");
            bow.bow_source = 2;                 /* OP2, the voice selected is OP1: FEEDBACK is a part of that voice's sound, 0 to 100 % */
            bow.knob[PLAY_FEEDBACK] = 64;
            view_show(&bow);
            view_play_value_text(text, &bow, PLAY_FEEDBACK);
            check("SOURCE OP2: FEEDBACK 50% (64 of 127 of that voice, where SELF's 64 is 100%), and OP2 at the right, SELF's wider place cleared",
                  same(text, "FEEDBACK 50%") && pixels_of(VIEW_LILAC, 232 - 34, 174, 34, 14) > 30 && pixels_of(VIEW_LILAC, 232 - 46, 174, 12, 14) == 0 && as_if_drawn_again(&bow));
            bow.knob[PLAY_FEEDBACK] = 127;
            view_play_value_text(text, &bow, PLAY_FEEDBACK);
            check("and 127: FEEDBACK 100%, all of that voice's sound", same(text, "FEEDBACK 100%"));
            bow.knob[PLAY_FEEDBACK] = 64;
            bow.touched = PANEL_ENC_KIND;
            view_show(&bow);
            view_play_value_text(text, &bow, panel_play_knob(bow.touched, bow.layer, PANEL_PLAY_BOW));
            check("ALGORITHM turned last on the fourth layer: the value line says SOURCE OP2, in white, and no dial's name is white; OP2 stays at its right",
                  same(text, "SOURCE OP2") && pixels_of(VIEW_WHITE, 8, 174, 130, 14) > 100 && pixels_of(VIEW_WHITE, 0, 150, 240, 14) == 0
                  && pixels_of(VIEW_LILAC, 232 - 34, 174, 34, 14) > 30 && pixels_of(VIEW_LILAC, 8, 174, 232 - 46 - 8, 14) == 0 && as_if_drawn_again(&bow));
            save(directory, "9i_play_bow_source_op2");
            bow.bow_source = 0;
            view_show(&bow);
            view_play_value_text(text, &bow, PANEL_PLAY_BOW_SOURCE);
            check("turned back to SELF: SOURCE SELF, and SELF at the right", same(text, "SOURCE SELF") && pixels_of(VIEW_LILAC, 232 - 46, 174, 46, 14) > 40 && as_if_drawn_again(&bow));
            save(directory, "9j_play_bow_source_self");
            bow.bow_source = 1;                 /* the voice's own number, OP1: the engine takes it as SELF, and so does the screen */
            view_play_value_text(text, &bow, PANEL_PLAY_BOW_SOURCE);
            view_show(&bow);
            check("a source that is the voice's own number: SELF", same(text, "SOURCE SELF") && pixels_of(VIEW_LILAC, 232 - 46, 174, 46, 14) > 40 && as_if_drawn_again(&bow));
            bow.bow_source = DRONE_VOICES + 3u;
            view_play_value_text(text, &bow, PANEL_PLAY_BOW_SOURCE);
            check("a source past OP5 (a flash that is not ours): SELF", same(text, "SOURCE SELF"));
            bow.bow_source = 5;
            bow.selected = 3;                   /* another voice selected: OP5 for it, and the name follows */
            view_show(&bow);
            view_play_value_text(text, &bow, PANEL_PLAY_BOW_SOURCE);
            check("another voice selected (OP4) with SOURCE OP5: SOURCE OP5, OP5 at the right", same(text, "SOURCE OP5") && pixels_of(VIEW_LILAC, 232 - 34, 174, 34, 14) > 30
                  && pixels_of(VIEW_LILAC, 232 - 46, 174, 12, 14) == 0 && as_if_drawn_again(&bow));
            bow.selected = 0;
            bow.bow_source = 2;
            view_show(&bow);
            bow.lfo_held = 1;
            bow.amount_touched = PANEL_ENC_KIND;
            view_show(&bow);
            view_amount_line_text(text, &bow);
            check("the LFO key held on ALGORITHM of the fourth layer: SOURCE has no amount, the line is empty; OP2 stays at the right", same(text, "") && pixels_of(VIEW_WHITE, 8, 174, 130, 14) == 0
                  && pixels_of(VIEW_LILAC, 232 - 34, 174, 34, 14) > 30 && as_if_drawn_again(&bow));
            bow.lfo_held = 0;
            bow.touched = PANEL_ENC_VALUES + 1;
            bow.layer = 4;
            view_show(&bow);
            check("from the fourth layer to the fifth: no SOURCE at the right", pixels_of(VIEW_LILAC, 232 - 46, 174, 46, 14) == 0 && as_if_drawn_again(&bow));
            bow.layer = 3;
            view_show(&bow);
            bow.layer = 1;
            view_show(&bow);
            check("from the fourth layer to the second: nothing at the right of the value line, the same as on the first", pixels_of(VIEW_NIGHT, 138, 174, 94, 14) == 94 * 14
                  && as_if_drawn_again(&bow));
            bow.bow_source = 0;
            bow.layer = 3;
            bow.touched = PANEL_ENC_VALUES;
            view_show(&bow);
            bow.lfo_held = 1;
            bow.amount_touched = PANEL_ENC_VALUES;
            cable(bow.banked_mod[PLAY_BANKED_STRUCTURE], KNOB_FROM_LFO + 2, 38);
            view_show(&bow);
            view_amount_line_text(text, &bow);
            check("the LFO key held: the value line is STRUCT +38", same(text, "STRUCT +38") && as_if_drawn_again(&bow));
            bow.lfo_held = 0;
            bow.layer = 0;
            view_show(&bow);
            check("a BOW in the first layer: its squares, the third, fourth and fifth lilac frames", squares_are(panel_play_layers(PANEL_PLAY_BOW), 0) && as_if_drawn_again(&bow));
            bow.style = STYLE_GROWL;             /* it stops being a BOW: three squares, and the places of the fourth and fifth are cleared */
            view_show(&bow);
            check("the style changes to another one: its squares, the places of the third, fourth and fifth cleared (nothing there, as if drawn from the start)",
                  squares_are(panel_play_layers(0), 0) && as_if_drawn_again(&bow));
            bow.style = STYLE_BOW;
            bow.layer = 3;
            view_show(&bow);
            bow.style = STYLE_GROWL;             /* from the fourth layer: main.c has the first in hand when the style changes, the page shows it at once */
            bow.layer = 0;
            view_show(&bow);
            check("a voice on the fourth layer that stops being a BOW: the first layer, its squares, no STRUCT dial", squares_are(panel_play_layers(0), 0) && knob_line(0) >= 0 && pixels_of(VIEW_WHITE, 8, 150, 52, 14) > 20 && as_if_drawn_again(&bow));
            cable(bow.banked_mod[PLAY_BANKED_STRUCTURE], KNOB_FROM_LFO + 2, 0);
            bow.knob[PLAY_SYMPA] = 0;
        }
        {   /* a BOW's fifth layer, its loop: COMB, COMB FREQ, CUTOFF, RESONANCE; in the sound's place, what the loop lets through, 20 Hz to 20 kHz */
            static uint16_t picture[62][224];
            uint32_t k;
            bow.style = STYLE_BOW;
            bow.layer = 4;
            bow.freq = 48u * 128u;              /* C3, 130.8 Hz */
            bow.knob[PLAY_COMB] = 102;          /* 80 % */
            bow.knob[PLAY_COMB_FREQ] = 59;      /* 260 Hz */
            bow.knob[PLAY_CUTOFF] = 60;         /* 520 Hz */
            bow.knob[PLAY_RESONANCE] = 31;      /* 3 dB */
            bow.touched = PANEL_ENC_VALUES + 1;
            view_show(&bow);
            view_play_value_text(text, &bow, PLAY_COMB_FREQ);
            check("BOW, the fifth layer: five squares, the fifth yellow; four dials, C.FREQ's name in white; the value line COMB FREQ 260 HZ",
                  squares_are(panel_play_layers(PANEL_PLAY_BOW), 4) && same(text, "COMB FREQ 260 HZ")
                  && near(knob_line(0), 102 * 192 / 127) && near(knob_line(1), 59 * 192 / 127) && near(knob_line(2), 60 * 192 / 127) && near(knob_line(3), 31 * 192 / 127)
                  && pixels_of(VIEW_WHITE, 66, 150, 52, 14) > 20 && pixels_of(VIEW_LILAC, 8, 150, 52, 14) > 10 && pixels_of(VIEW_LILAC, 122, 150, 52, 14) > 10
                  && pixels_of(VIEW_LILAC, 178, 150, 52, 14) > 10 && pixels_of(VIEW_LILAC, 138, 174, 94, 14) == 0 && as_if_drawn_again(&bow));
            check("its dials' names: COMB, C.FREQ, CUTOFF, RESO; the fourth layer's FEEDBACK", same(view_play_name(PLAY_COMB, PANEL_PLAY_BOW, STYLE_BOW, 0), "COMB")
                  && same(view_play_name(PLAY_COMB_FREQ, PANEL_PLAY_BOW, STYLE_BOW, 0), "C.FREQ") && same(view_play_name(PLAY_CUTOFF, PANEL_PLAY_BOW, STYLE_BOW, 0), "CUTOFF")
                  && same(view_play_name(PLAY_RESONANCE, PANEL_PLAY_BOW, STYLE_BOW, 0), "RESO") && same(view_play_name(PLAY_FEEDBACK, PANEL_PLAY_BOW, STYLE_BOW, 0), "FEEDBACK"));
            check("the picture in the sound's place: the loop's curve in yellow, in the scene's place",
                  pixels_of(VIEW_YELLOW, 9, 31, 222, 60) > 222 && pixels_of(VIEW_DIM, 9, 31, 222, 60) > 20);
            check("the comb's teeth stand above the 0 dB line (at 26 in the picture) below the cut, and the low-pass takes the top down to the bottom",
                  first_column_of(VIEW_YELLOW, 9, 31, 222, 16) >= 0 && first_column_of(VIEW_YELLOW, 9, 31, 222, 16) < 120
                  && pixels_of(VIEW_YELLOW, 200, 30 + 56, 30, 3) > 20 && pixels_of(VIEW_YELLOW, 200, 31, 30, 50) == 0);
            check("dotted marks at the voice's FREQ and its multiples: lilac dots, a few in a column", pixels_of(VIEW_LILAC, 9, 31, 222, 60) > 30);
            save(directory, "9i_play_bow_loop");
            for (k = 0; k < 62u; k++)
                memcpy(picture[k], &screen[30 + k][8], sizeof picture[k]);
            watch();
            view_show(&bow);
            check("nothing changed: nothing drawn again", draws == 0);
            {   /* each of the four, and the FREQ, changes the picture, and only what changed is drawn */
                static const uint8_t knob[4] = { PLAY_COMB, PLAY_COMB_FREQ, PLAY_CUTOFF, PLAY_RESONANCE };
                static const uint8_t to[4] = { 127, 70, 90, 127 };
                uint32_t n, differs, ok = 1;
                int drawn;
                for (n = 0; n < 5u; n++) {
                    view_model_t moved = bow;
                    int y;
                    if (n < 4u)
                        moved.knob[knob[n]] = to[n];
                    else
                        moved.freq = 60u * 128u;
                    watch();
                    view_show(&moved);
                    for (y = 0, differs = 0; y < 62; y++)
                        differs |= (uint32_t)(memcmp(picture[y], &screen[30 + y][8], sizeof picture[y]) != 0);
                    drawn = draws > 0 && top_drawn >= (n < 4u ? 30 : 4);      /* the FREQ's note is in the top line too */
                    ok &= differs && drawn && as_if_drawn_again(&moved);
                    if (!drawn)
                        printf("  with %u: %d draws from row %d\n", n, draws, top_drawn);
                    if (!differs)
                        printf("  the picture did not change with %s\n", n < 4u ? view_play_name(knob[n], PANEL_PLAY_BOW, STYLE_BOW, 0) : "FREQ");
                    view_show(&bow);
                }
                check("COMB, COMB FREQ, CUTOFF, RESONANCE and the voice's FREQ each change the picture", ok);
            }
            bow.knob[PLAY_CUTOFF] = 127;        /* no cut: the comb's teeth go on to 20 kHz */
            bow.knob[PLAY_COMB] = 127;
            bow.knob[PLAY_COMB_FREQ] = 80;      /* 392 Hz */
            bow.touched = PANEL_ENC_VALUES + 2;
            view_show(&bow);
            view_play_value_text(text, &bow, PLAY_CUTOFF);
            check("CUTOFF at its top: CUTOFF OFF, and the curve stays up to 20 kHz", same(text, "CUTOFF OFF") && pixels_of(VIEW_YELLOW, 200, 31, 30, 40) > 20
                  && as_if_drawn_again(&bow));
            save(directory, "9l_play_bow_loop_off");
            cable(bow.banked_mod[PLAY_BANKED_CUTOFF], KNOB_FROM_LFO + 2, -100);      /* an LFO on CUTOFF, now at its top: the loop as it moves it, in lilac under the knob's */
            bow.bank_low[2] = -32767;
            bow.bank_high[2] = 32767;
            bow.bank_out[2] = 32767;
            k = (uint32_t)pixels_of(VIEW_LILAC, 9, 31, 222, 60);
            view_show(&bow);
            check("an LFO moves CUTOFF down: the curve it makes now in lilac, the knob's in yellow over it; its dial has the range arc",
                  pixels_of(VIEW_LILAC, 9, 31, 222, 60) > (int)k + 40 && !no_arc(2) && as_if_drawn_again(&bow));
            bow.bank_out[2] = 0;
            view_show(&bow);
            check("the LFO at 0: the lilac curve is under the yellow one again", pixels_of(VIEW_LILAC, 9, 31, 222, 60) < (int)k + 40 && as_if_drawn_again(&bow));
            cable(bow.banked_mod[PLAY_BANKED_CUTOFF], KNOB_FROM_LFO + 2, 0);
            bow.layer = 3;
            view_show(&bow);
            check("from the fifth layer to the fourth: the BOW's scene again, as if drawn from the start", scene_shown(STYLE_BOW) && as_if_drawn_again(&bow));
            bow.layer = 4;
            bow.style = STYLE_REED;             /* main.c has the first layer in hand then; the page must not keep the picture */
            bow.layer = 0;
            view_show(&bow);
            check("a voice on the fifth layer that stops being a BOW: the first layer, the sound's picture", as_if_drawn_again(&bow));
        }
        view_show(&m);
    }
    {   /* RUNGLER, METAL and FORMULA: a fourth layer, the source's four values; each dial's name is the source's own, and the value line says what each sets */
#define SOURCE_TEXTS 12u
        static const struct { uint8_t style, n; const char *name; const char *at[3]; } source[SOURCE_TEXTS] = {
            { STYLE_RUNGLER, 0, "RATE", { "RATE 0.2 HZ", "RATE 20.7 HZ", "RATE 2.0 KHZ" } },     /* B's clock: 0.2 Hz * 10000^(v / 127) */
            { STYLE_RUNGLER, 1, "RUNG", { "RUNG OFF", "RUNG 18.1 ST", "RUNG 36.0 ST" } },         /* how far a full rung bends: three octaves at the top */
            { STYLE_RUNGLER, 2, "LOOP", { "LOOP 0%", "LOOP 50%", "LOOP 100%" } },
            { STYLE_RUNGLER, 3, "XOR", { "XOR 0%", "XOR 50%", "XOR 100%" } },                   /* the page's TONE: A's triangle to the squares' exclusive-or */
            { STYLE_METAL, 0, "SHAPE", { "SHAPE STRING", "SHAPE BAR", "SHAPE BELL" } },
            { STYLE_METAL, 1, "RING", { "RING 50 MS", "RING 1.0 S", "RING 20 S" } },              /* to -60 dB: 50 ms * 400^(v / 127) */
            { STYLE_METAL, 2, "DUST", { "DUST 0.5 HZ", "DUST 32.7 HZ", "DUST 2.0 KHZ" } },        /* hits a second: 0.5 * 4000^(v / 127) */
            { STYLE_METAL, 3, "HIT", { "HIT 0%", "HIT 50%", "HIT 100%" } },
            { STYLE_FORMULA, 0, "FORM", { "t*(A+1)", "t*(t>>A)&t*(t>>B)", "t*(t^t>>(A+1))>>B" } },     /* the formula's own text, alone as the STYLE's name */
            { STYLE_FORMULA, 1, "A", { "A 0", "A 8", "A 15" } },
            { STYLE_FORMULA, 2, "B", { "B 0", "B 8", "B 15" } },
            { STYLE_FORMULA, 3, "LOOP", { "LOOP 256", "LOOP 65536", "LOOP ENDLESS" } },          /* steps of t, then it starts again */
        };
        static const uint8_t place[3] = { 0, 64, 127 };
        view_model_t src = m, other_style = m;
        uint32_t who, at, width_ok = 1, f;
        for (who = 0; who < SOURCE_TEXTS; who++) {
            src.style = source[who].style;
            src.layer = 3;
            src.touched = PANEL_ENC_VALUES + source[who].n;
            check("the fourth layer's KNOB n holds SOURCE n, and its name under the dial is the source's own",
                  panel_play_knob(src.touched, 3, PANEL_PLAY_SOURCE) == PLAY_SOURCE1 + source[who].n
                  && same(view_play_name(PLAY_SOURCE1 + source[who].n, PANEL_PLAY_SOURCE, source[who].style, 0), source[who].name));
            for (at = 0; at < 3u; at++) {
                src.knob[PLAY_SOURCE1 + source[who].n] = place[at];
                view_play_value_text(text, &src, PLAY_SOURCE1 + source[who].n);
                if (!same(text, source[who].at[at]))
                    printf("  the value line of %s at %u is \"%s\", wanted \"%s\"\n", source[who].name, place[at], text, source[who].at[at]);
                check("RUNGLER's, METAL's and FORMULA's value lines at 0, 64 and 127: what the knob sets (Hz, semitones, %, s, the formula), not its place",
                      same(text, source[who].at[at]));
            }
            for (at = 0; at < 128u; at++) {
                src.knob[PLAY_SOURCE1 + source[who].n] = (uint8_t)at;
                view_play_value_text(text, &src, PLAY_SOURCE1 + source[who].n);
                width_ok &= text[0] != 0 && font_text_width(text, source[who].style == STYLE_FORMULA && source[who].n == 0 ? 1 : 2) <= 224u;
            }
            src.lfo_held = 0;
            src.amount_touched = src.touched;
            src.bank_lfo = 4;
            cable(src.banked_mod[PLAY_BANKED_SOURCE1 + source[who].n], KNOB_FROM_LFO + 4, 38);
            view_amount_line_text(text, &src);
            {
                char want[16];
                view_put(view_put(want, source[who].name), " +38");
                check("the LFO key held: the source's own name and the amount, RATE +38, SHAPE +38, FORM +38", same(text, want));
            }
            other_style.layer = 3;
            other_style.style = STYLE_REED;
            other_style.amount_touched = src.touched;
            cable(other_style.banked_mod[PLAY_BANKED_SOURCE1 + source[who].n], KNOB_FROM_LFO + 4, 38);
            view_amount_line_text(text, &other_style);
            check("another style has no fourth layer: no amount line there", same(text, ""));
            cable(src.banked_mod[PLAY_BANKED_SOURCE1 + source[who].n], KNOB_FROM_LFO + 4, 0);
        }
        check("all 128 places of each: a line, and it fits the wide line (the formula's own text at the small size)", width_ok);
        {   /* METAL's SHAPE between its three places: a part of the way, string 0 % .. bell 100 % */
            src.style = STYLE_METAL;
            src.knob[PLAY_SOURCE1] = 32;
            view_play_value_text(text, &src, PLAY_SOURCE1);
            check("SHAPE at 32: SHAPE 25%", same(text, "SHAPE 25%"));
            src.knob[PLAY_SOURCE1] = 63;
            view_play_value_text(text, &src, PLAY_SOURCE1);
            check("SHAPE at 63, one before the bar: SHAPE 50%, not BAR", same(text, "SHAPE 50%"));
        }
        for (f = 0; f < FORMULA_COUNT; f++) {     /* each formula's text has its glyphs, and is drawn on the value line */
            const char *c;
            int glyphs = 1;
            for (c = formula_text(f); *c; c++)
                glyphs &= font_rows(*c) != 0;
            src = m;
            src.style = STYLE_FORMULA;
            src.layer = 3;
            src.touched = PANEL_ENC_VALUES;
            src.knob[PLAY_SOURCE1] = (uint8_t)(f * 8u + 4u);
            view_show(&src);
            if (!glyphs || pixels_of(VIEW_WHITE, 8, 174, 224, 14) < 30)
                printf("  formula %u, \"%s\": glyphs %d, %d white pixels\n", f, formula_text(f), glyphs, pixels_of(VIEW_WHITE, 8, 174, 224, 14));
            check("each of the 16 formulas: the font has its characters, and its text is drawn on the value line, inside the screen",
                  glyphs && pixels_of(VIEW_WHITE, 8, 174, 224, 14) > 30 && pixels_of(VIEW_WHITE, 0, 174, 8, 14) == 0 && pixels_of(VIEW_WHITE, 232, 174, 8, 14) == 0
                  && !outside && as_if_drawn_again(&src));
            if (f == 3u)
                save(directory, "30e_play_formula_form");
            if (f == 12u)
                save(directory, "30f_play_formula_form_long");
        }
        {   /* the screens of the three: four squares, the fourth in hand; four dials with the source's names; the scene in the sound's place */
            static const uint8_t styles[3] = { STYLE_RUNGLER, STYLE_METAL, STYLE_FORMULA };
            static const char *const layer4[3] = { "30a_play_rungler_layer4", "30b_play_metal_layer4", "30c_play_formula_layer4" };
            static const char *const layer1[3] = { "30g_play_rungler_layer1", "30h_play_metal_layer1", "30i_play_formula_layer1" };
            static const uint8_t in_hand[3] = { 1, 2, 3 };
            uint32_t st, k;
            for (st = 0; st < 3u; st++) {
                src = m;
                src.style = styles[st];
                for (k = 0; k < DRONE_SOURCE_NCTL; k++)
                    src.knob[PLAY_SOURCE1 + k] = (uint8_t)play_knob_spec[PLAY_SOURCE1 + k].start;
                src.layer = 0;
                src.touched = PANEL_ENC_VALUES;
                view_show(&src);
                check("RUNGLER, METAL, FORMULA in the first layer: its squares, the first yellow, the fourth a lilac frame, the third and fifth places clear",
                      squares_are(panel_play_layers(PANEL_PLAY_SOURCE), 0)
                      && as_if_drawn_again(&src));
                save(directory, layer1[st]);
                src.layer = 3;
                src.touched = PANEL_ENC_VALUES + in_hand[st];
                src.knob[PLAY_SOURCE1 + in_hand[st]] = 100;
                cable(src.banked_mod[PLAY_BANKED_SOURCE1 + in_hand[st]], KNOB_FROM_LFO + 2, 60);      /* an LFO on the knob in hand: its marks and its range */
                src.bank_lfo = 2;
                src.bank_low[2] = -32767;
                src.bank_high[2] = 32767;
                view_show(&src);
                check("the fourth layer: the fourth square yellow; four dials with their lines; the one in hand's name white, the others' lilac; its LFO's marks and range; no SOURCE at the right of the value line",
                      squares_are(panel_play_layers(PANEL_PLAY_SOURCE), 3) && knob_line(0) >= 0 && knob_line(1) >= 0
                      && knob_line(2) >= 0 && knob_line(3) >= 0 && near(knob_line(in_hand[st]), 100 * 192 / 127)
                      && pixels_of(VIEW_WHITE, 8 + 56 * (int)in_hand[st], 150, 52, 14) > 3 && pixels_of(VIEW_LILAC, 8 + 56 * (int)((in_hand[st] + 1u) % 4u), 150, 52, 14) > 3
                      && !no_arc(in_hand[st]) && pixels_of(VIEW_WHITE, 8, 174, 224, 14) > 30 && scene_shown(styles[st]) && pixels_of(VIEW_LILAC, 232 - 46, 174, 46, 14) == 0
                      && as_if_drawn_again(&src));
                save(directory, layer4[st]);
                src.lfo_held = 1;
                src.amount_touched = src.touched;
                view_show(&src);
                check("the LFO key held in the fourth layer: the amount line, in turquoise the range", pixels_of(VIEW_WHITE, 8, 174, 224, 14) > 30 && as_if_drawn_again(&src));
                src.lfo_held = 0;
                src.style = STYLE_GROWL;
                src.layer = 0;
                view_show(&src);
                check("from the fourth layer to a style of three: its squares, the fourth place cleared", squares_are(panel_play_layers(0), 0) && as_if_drawn_again(&src));
            }
            src.layer = 3;                      /* from one of the three to another in the fourth layer: the same kind, other names and another value line */
            src.touched = PANEL_ENC_VALUES + 1;
            for (st = 0; st < 3u; st++) {
                src.style = styles[st];
                view_show(&src);
                check("RUNGLER to METAL to FORMULA in the fourth layer: the names under the dials and the value line are the new style's, as if drawn from the start",
                      as_if_drawn_again(&src));
            }
        }
        {   /* the top line: the three's names (METAL, the longest, five letters) and the widest frequency texts, 8 characters ("159.1 HZ", "12539 HZ"), a space apart */
            static const uint8_t styles[3] = { STYLE_RUNGLER, STYLE_METAL, STYLE_FORMULA };
            static const uint16_t freqs[3] = { 6577, 127u * 128u - 1u, 42u * 128u };     /* OP2's at power-on (159.1 HZ), the highest that is not a note, a note (F#2) */
            uint32_t st, f;
            int apart = 1;
            for (st = 0; st < 3u; st++)
                for (f = 0; f < 3u; f++) {
                    src = m;
                    src.style = styles[st];
                    src.freq = freqs[f];
                    view_show(&src);
                    apart &= last_column_of(VIEW_WHITE, 56, 4, 120, 18) + 12 < first_column_of(VIEW_LILAC, 100, 4, 140, 18)    /* F#2 is not in C major: lilac too */
                          && last_column_of(VIEW_WHITE, 56, 4, 120, 18) >= 56 + 40 && as_if_drawn_again(&src);
                    if (st == 1u && f == 0u)
                        save(directory, "30d_play_metal_top");
                }
            view_freq_text(text, 6577);
            check("the top line: RUNG, METAL and FORM, and the frequency at its widest (\"159.1 HZ\"), a space apart", apart && same(text, "159.1 HZ"));
            src.layer = 0;
            src.touched = PANEL_ENC_KIND;
            src.knob[PLAY_STYLE] = STYLE_FORMULA;
            view_play_value_text(text, &src, PLAY_STYLE);
            check("ALGORITHM on FORMULA: its name on the value line, FORM", same(text, "FORM"));
        }
        check("the VCO's waves have names for the PATCH page: RUNGLER, METAL, FORMULA, PD SAW, PD SQUARE, PD RESO, MOD", same(view_wave_name[DRONE_RUNGLER], "RUNGLER")
              && same(view_wave_name[DRONE_METAL], "METAL") && same(view_wave_name[DRONE_FORMULA], "FORMULA")
              && same(view_wave_name[DRONE_PD_SAW], "PD SAW") && same(view_wave_name[DRONE_PD_SQUARE], "PD SQUARE") && same(view_wave_name[DRONE_PD_RESO], "PD RESO")
              && same(view_wave_name[DRONE_MOD], "MOD"));
        view_show(&m);
    }
    check("the layers' squares at the left of the dials: on the play page keys 1 and 2 and the defaults, 6 to 10, in sixteen small places; the first layer in hand: yellow, the others lilac frames",
          squares_are(panel_play_layers(0), 0) && pixels_of(VIEW_NIGHT, 0, 107, 4, 51) == 4 * 51);
    m.layer = 1;
    m.knob[PLAY_SPEED] = 127;
    watch();
    view_show(&m);
    check("the second layer in hand: the second square is the yellow one, the first a lilac frame", squares_are(panel_play_layers(0), 1) && as_if_drawn_again(&m));
    check("the second layer: KNOB1 is the FREQ, its line where the frequency is of its ten octaves; KNOB2, KNOB3 (the GAIN is on key 8) and KNOB4 have no knob: no line, no name",
          near(knob_line(0), (int)(m.freq * VIEW_DIAL_STEPS / PLAY_FREQ_TOP)) && no_arc(0) && ring_dot(0) == -1
          && knob_line(1) == -1 && pixels_of(VIEW_LILAC, 66, 150, 52, 14) == 0 && knob_line(2) == -1 && pixels_of(VIEW_LILAC, 122, 150, 52, 14) == 0
          && knob_line(3) == -1 && pixels_of(VIEW_LILAC, 178, 150, 52, 14) == 0);
    m.layer = PANEL_PLAY_GAIN_LAYER;            /* white key 8: the GAIN on KNOB3, the three others empty (Kevin, 2026-12-08) */
    m.mixer[0][MIXER_LEVEL] = 96;
    m.mixer[1][MIXER_LEVEL] = 20;
    view_show(&m);
    check("KNOB3 is the GAIN: the selected voice's level in the mixer, 96 of 188 (the dial goes to +24 dB), its name under the dial; no LFO on it: no arc, twelve low marks",
          near(knob_line(2), 98) && pixels_of(VIEW_LILAC, 122, 150, 52, 14) > 15 && no_arc(2) && ring_dot(2) == -1
          && pixels_of(VIEW_LILAC, 125, 166, 48, 5) == 0 && pixels_of(VIEW_FAINT, 125, 169, 48, 2) == 12 * 6 && as_if_drawn_again(&m));
    check("KNOB2 and KNOB4 hold nothing there: no marks under them", pixels_of(VIEW_FAINT, 69, 166, 48, 5) == 0 && pixels_of(VIEW_FAINT, 181, 166, 48, 5) == 0);
    {   /* an LFO's amount onto the GAIN */
        view_model_t gained = m;
        cable(gained.banked_mod[PLAY_BANKED_GAIN], KNOB_FROM_LFO + 3, 20);
        gained.bank_lfo = 3;
        gained.amount_touched = PANEL_ENC_VALUES + 2;
        view_show(&gained);
        view_amount_line_text(text, &gained);
        check("LFO 4 on the GAIN, 20: its mark taller and lilac under the GAIN's dial; the amount line, GAIN +20",
              pixels_of(VIEW_LILAC, 125 + 3 * 4, 166, 3, 5) == 15 && same(text, "GAIN +20") && as_if_drawn_again(&gained));
        gained.amount_touched = PANEL_ENC_VALUES + 3;
        view_amount_line_text(text, &gained);
        check("KNOB4 on a voice that is not a BOW holds nothing: no amount line", same(text, ""));
        view_show(&m);
    }
    m.touched = PANEL_ENC_VALUES + 2;
    view_show(&m);
    view_play_value_text(text, &m, PANEL_PLAY_GAIN);
    /* changed on purpose (T-032 part 1, Kevin 2026-12-22, his D6 "SQUARE", D7 "Sends and LEVEL"): place 96 was -12 dB on the fader's curve; on the SQUARE curve it is 40 log10(127 / 96), -5 dB */
    check("turned last: GAIN in white, and the value line has the level as the mixer shows it, in dB (place 96: -5 on the SQUARE curve)", same(text, "GAIN -5")
          && pixels_of(VIEW_WHITE, 122, 150, 52, 14) > 15 && pixels_of(VIEW_WHITE, 8, 174, 120, 14) > 100 && as_if_drawn_again(&m));
    m.mixer[0][MIXER_LEVEL] = 127;
    watch();
    view_show(&m);
    view_play_value_text(text, &m, PANEL_PLAY_GAIN);
    check("the level at 0 dB (127): its line at 127 of 188 places, GAIN 0, and only the dials and the value are drawn again", near(knob_line(2), 130)
          && same(text, "GAIN 0") && draws > 0 && top_drawn >= DIALS_TOP && bottom_drawn <= 188 && as_if_drawn_again(&m));
    m.mixer[0][MIXER_LEVEL] = 158;
    view_show(&m);
    view_play_value_text(text, &m, PANEL_PLAY_GAIN);
    check("12 dB over 0 dB (158): GAIN +12 on the line, the line past 0 dB", same(text, "GAIN +12") && near(knob_line(2), 161) && as_if_drawn_again(&m));
    m.mixer[0][MIXER_LEVEL] = 188;
    view_show(&m);
    view_play_value_text(text, &m, PANEL_PLAY_GAIN);
    check("all up (188): GAIN +24, the line at the end of the dial", same(text, "GAIN +24") && near(knob_line(2), 192) && as_if_drawn_again(&m));
    m.mixer[0][MIXER_LEVEL] = 255;                /* a byte over the fader's top is held to it */
    view_show(&m);
    view_play_value_text(text, &m, PANEL_PLAY_GAIN);
    check("a byte over 188 is drawn as 188", same(text, "GAIN +24") && near(knob_line(2), 192) && as_if_drawn_again(&m));
    {   /* what an LFO does to the GAIN: 127 places each way for an amount of 100, up to 0 dB (drone_fader_room), over it no further than the knob */
        view_model_t gained = m;
        uint32_t l;
        for (l = 0; l < DRONE_BANK_LFOS; l++) {
            gained.bank_low[l] = -32767;
            gained.bank_high[l] = 32767;
        }
        cable(gained.banked_mod[PLAY_BANKED_GAIN], KNOB_FROM_LFO + 3, 100);
        gained.mixer[0][MIXER_LEVEL] = 100;
        view_show(&gained);
        check("the GAIN at 100 with an LFO of 100: the arc from the bottom up to 0 dB (127: 130 on the dial), not to the end", arc_is(2, VIEW_YELLOW, 0, 130) && as_if_drawn_again(&gained));
        /* changed on purpose (T-032 part 1): the engine moves the fader's places as ever, and the arc's ends are the knob's places of where it takes them (gain_dial): under 0 dB the
         * knob's places are the SQUARE curve's, not the fader's. Down 127 fader places from 150 was 23 (the fader's place 23); it is that place's gain on the curve, 12 */
        gained.mixer[0][MIXER_LEVEL] = 150;
        view_show(&gained);
        check("the GAIN at 150: down 127 fader places (place 23, -40 dB: 12 on the curve), up no further than the knob (150: 153 on the dial)",
              arc_is(2, VIEW_YELLOW, gain_dial(23 * 256), 153) && gain_dial(23 * 256) == 12 && as_if_drawn_again(&gained));
        gained.mixer[0][MIXER_LEVEL] = 188;
        view_show(&gained);
        check("the GAIN at 188: up nowhere (the arc ends at the knob, at the end of the dial), down 127 fader places to place 61 (29 on the curve)",
              arc_is(2, VIEW_YELLOW, gain_dial(61 * 256), 192) && gain_dial(61 * 256) == 29 && as_if_drawn_again(&gained));
        gained.mixer[0][MIXER_LEVEL] = 20;
        cable(gained.banked_mod[PLAY_BANKED_GAIN], KNOB_FROM_LFO + 3, 20);
        view_show(&gained);
        check("the GAIN at 20 with an amount of 20: 25 fader places each way (-6502 and +6501 in 1/256) from where the curve puts 20 (place 45, -32 dB), 11 to 36 on the dial",
              arc_is(2, VIEW_YELLOW, gain_dial((int32_t)mixer_level_q8[20] - 6502), gain_dial((int32_t)mixer_level_q8[20] + 6501)) && gain_dial((int32_t)mixer_level_q8[20] - 6502) == 11
              && gain_dial((int32_t)mixer_level_q8[20] + 6501) == 36 && as_if_drawn_again(&gained));
    }
    m.mixer[0][MIXER_LEVEL] = 127;
    view_show(&m);
    m.mixer[0][MIXER_LEVEL] = 0;
    view_show(&m);
    view_play_value_text(text, &m, PANEL_PLAY_GAIN);
    check("at the bottom: OFF", near(knob_line(2), 0) && same(text, "GAIN OFF"));
    m.selected = 1;
    view_show(&m);
    check("another voice selected: its own level", near(knob_line(2), 20) && as_if_drawn_again(&m));
    m.selected = 0;
    m.layer = 1;                                /* back to white key 2: the FREQ */
    m.mixer[0][MIXER_LEVEL] = 96;
    m.touched = PANEL_ENC_VALUES;
    view_show(&m);
    check("KNOB1 was turned last: FREQ in white under its dial, and FREQ and the hertz below, large", pixels_of(VIEW_WHITE, 10, 150, 52, 14) > 15
          && pixels_of(VIEW_WHITE, 8, 174, 120, 14) > 100 && pixels_of(VIEW_WHITE, 128, 174, 104, 14) == 0);
    view_play_value_text(text, &m, PANEL_PLAY_FREQ);
    check("the value line: FREQ and the hertz, without the unit", !strncmp(text, "FREQ ", 5) && !strchr(text + 5, ' ') && strlen(text) <= 10);
    m.freq += 128u;
    watch();
    view_show(&m);
    check("the frequency a semitone up: the top line, the FREQ dial and the value line are drawn again, no more", draws > 0 && bottom_drawn <= 188
          && as_if_drawn_again(&m));
    m.freq -= 128u;
    view_show(&m);
    save(directory, "9_play_shift");
    m.layer = 1;
    m.touched = PANEL_ENC_VALUES + 3;
    view_show(&m);
    check("the second layer on a voice that is not a BOW: KNOB4 has no knob (no OWN, no LINK): no name, no dial, no value", pixels_of(VIEW_LILAC, 178, 150, 52, 14) == 0
          && pixels_of(VIEW_WHITE, 178, 150, 52, 14) == 0 && knob_line(3) == -1 && pixels_of(VIEW_WHITE, 8, 174, 120, 14) == 0 && as_if_drawn_again(&m));
    {   /* the third layer: the band at the end of the voice (V0.40) */
        view_model_t band = m;
        band.layer = PANEL_PLAY_BAND_LAYER;     /* white key 9 (Kevin, 2026-12-08: "filter 8", one key after the loop's second) */
        band.knob[PLAY_HP] = 0;
        band.knob[PLAY_POS] = PLAY_KNOB_MIDDLE;
        band.knob[PLAY_LP] = 127;
        band.touched = PANEL_ENC_VALUES + 1;
        view_show(&band);
        check("the band's layer in hand: its square (key 9) is the yellow one", squares_are(panel_play_layers(0), PANEL_PLAY_BAND_LAYER));
        check("the band open: HP at the start, LP at the end; POSITION has no line (it does nothing: Kevin, 2026-12-10); KNOB3 has no knob", near(knob_line(0), 0)
              && knob_line(1) == -1 && knob_line(2) == -1 && near(knob_line(3), 192) && as_if_drawn_again(&band));
        check("their names under the dials, POSITION dim, turned or not, in its own dial's room; twelve marks under each, none under KNOB3",
              pixels_of(VIEW_LILAC, 10, 150, 52, 14) > 5 && pixels_of(VIEW_WHITE, 66, 150, 52, 14) == 0 && pixels_of(VIEW_DIM, 66, 150, 52, 14) > 20
              && pixels_of(VIEW_LILAC, 122, 150, 52, 14) == 0 && pixels_of(VIEW_LILAC, 178, 150, 52, 14) > 5 && pixels_of(VIEW_DIM, 61, 150, 4, 14) == 0
              && pixels_of(VIEW_DIM, 120, 150, 4, 14) == 0 && pixels_of(VIEW_FAINT, 0, 169, 240, 2) == 3 * 12 * 6);
        save(directory, "9b_play_band_position_off");
        view_play_value_text(text, &band, PLAY_POS);
        check("the value line: what the knob sets, not its place. The band open: POSITION OFF, large; the link's kind is not at its right: the line has its whole width",
              same(text, "POSITION OFF") && pixels_of(VIEW_WHITE, 8, 174, 140, 14) > 100 && pixels_of(VIEW_LILAC, 136, 174, 96, 14) == 0);
        band.knob[PLAY_LP] = 95;
        view_play_value_text(text, &band, PLAY_POS);
        view_show(&band);
        check("LP alone: POSITION OFF and dim still", same(text, "POSITION OFF") && knob_line(1) == -1 && pixels_of(VIEW_DIM, 66, 150, 52, 14) > 20 && as_if_drawn_again(&band));
        band.knob[PLAY_HP] = 40;
        view_show(&band);
        check("a band-pass: POSITION in white with its line again", near(knob_line(1), 96) && pixels_of(VIEW_WHITE, 66, 150, 52, 14) > 20 && as_if_drawn_again(&band));
        save(directory, "9b_play_band_position_on");
        band.knob[PLAY_HP] = 0;
        band.knob[PLAY_LP] = 127;
        view_play_value_text(text, &band, PLAY_HP);
        check("HP with no cut: OFF", same(text, "HP OFF"));
        view_play_value_text(text, &band, PLAY_LP);
        check("LP with no cut: OFF", same(text, "LP OFF"));
        band.knob[PLAY_HP] = 40;                   /* 20 Hz * 1000^(40 / 127): 176 Hz */
        band.knob[PLAY_LP] = 95;                  /* 3.5 kHz */
        view_play_value_text(text, &band, PLAY_HP);
        check("HP: the low cut's frequency", same(text, "HP 180 HZ"));
        view_play_value_text(text, &band, PLAY_LP);
        check("LP: the high cut's", same(text, "LP 3.5 KHZ"));
        view_play_value_text(text, &band, PLAY_POS);
        check("POSITION: the band it puts them at", same(text, "POSITION 180-3.5K"));
        {   /* the value line says what the knob sets, on every style: a FLOOR's FREQ adds nothing to its HP and its GAIN since its design is the design table's (layout 26) */
            view_model_t floor = band;
            floor.style = STYLE_FLOOR;
            floor.knob[PLAY_HP] = 0;
            floor.knob[PLAY_LP] = 127;
            floor.freq = PLAY_FREQ_TOP;
            floor.mixer[floor.selected % DRONE_VOICES][MIXER_LEVEL] = 127;
            view_play_value_text(text, &floor, PLAY_HP);
            check("a FLOOR's HP at 0, FREQ at its top: HP OFF, its knob alone", same(text, "HP OFF"));
            view_play_value_text(text, &floor, PANEL_PLAY_GAIN);
            check("and its GAIN at 0 dB: GAIN 0, its knob alone", same(text, "GAIN 0"));
        }
        band.knob[PLAY_POS] = PLAY_KNOB_MIDDLE + 20;
        band.knob[PLAY_LP] = 110;
        view_play_value_text(text, &band, PLAY_POS);
        view_show(&band);
        check("POSITION up as far as LP at 126 (Kevin, 2026-12-10: it never turns a cut off); its longest line fits", same(text, "POSITION 420-19K") && font_text_width("POSITION 1.2K-12K", 2) <= 224u
              && pixels_of(VIEW_WHITE, 140, 174, 12, 14) > 5 && as_if_drawn_again(&band));
        band.knob[PLAY_HP] = 0;
        band.knob[PLAY_LP] = 127;
        band.knob[PLAY_POS] = PLAY_KNOB_MIDDLE;
        view_show(&band);
        save(directory, "9_play_band");
        {   /* a band knob turned: the band's graph in the sound's place, for a second (main.c's clock) */
            view_model_t graph = band;
            int cut;
            view_show(&graph);
            check("the scene before", scene_shown(graph.style));
            graph.band_graph = 1;
            graph.knob[PLAY_LP] = 64;         /* the high cut near 650 Hz */
            graph.touched = PANEL_ENC_VALUES + 3;
            view_show(&graph);
            cut = first_column_of(VIEW_YELLOW, 9, 60, 222, 2);  /* where the curve is 24 dB down: four poles, an octave past the cut */
            check("LP turned: the band's graph where the scene was: flat at the top at the left, down past the cut at the right",
                  !scene_shown(graph.style) && pixels_of(VIEW_YELLOW, 9, 36, 32, 2) == 64
                  && pixels_of(VIEW_YELLOW, 220, 36, 10, 30) == 0 && cut > 138 && cut < 150 && as_if_drawn_again(&graph));
            graph.knob[PLAY_LP] = 96;         /* 32 steps up: 2.5 octaves, 56 pixels */
            view_show(&graph);
            check("LP up: the cut goes right with it", first_column_of(VIEW_YELLOW, 9, 60, 222, 2) - cut > 50
                  && first_column_of(VIEW_YELLOW, 9, 60, 222, 2) - cut < 62 && as_if_drawn_again(&graph));
            graph.knob[PLAY_LP] = 127;
            graph.knob[PLAY_POS] = 96;          /* HP at 0 and LP off: no band-pass, POSITION turns no cut on (Kevin, 2026-12-10) */
            view_show(&graph);
            check("POSITION up with the band open: no cut, flat at the top across", pixels_of(VIEW_YELLOW, 9, 36, 20, 2) == 40
                  && pixels_of(VIEW_YELLOW, 9, 60, 20, 30) == 0 && pixels_of(VIEW_YELLOW, 200, 36, 30, 2) == 60 && as_if_drawn_again(&graph));
            graph.knob[PLAY_HP] = 40;
            graph.knob[PLAY_POS] = PLAY_KNOB_MIDDLE;
            graph.knob[PLAY_LP] = 90;         /* a band: about 170 Hz to 3 kHz */
            view_show(&graph);
            check("a band: down at both sides, at the top in the middle", pixels_of(VIEW_YELLOW, 9, 60, 20, 30) > 0
                  && pixels_of(VIEW_YELLOW, 210, 60, 20, 30) > 0 && pixels_of(VIEW_YELLOW, 110, 36, 20, 2) == 40 && as_if_drawn_again(&graph));
            save(directory, "9_play_band_graph");
            graph.knob[PLAY_HP] = 0;
            graph.knob[PLAY_LP] = 96;
            view_show(&graph);
            cut = first_column_of(VIEW_YELLOW, 9, 60, 222, 2);
            cable(graph.banked_mod[PLAY_BANKED_LP], KNOB_FROM_LFO + 2, -50);
            graph.bank_out[2] = 16384;          /* half its way up: LP 32 steps down, where 64 has it */
            view_show(&graph);
            check("an LFO on LP: the curve in yellow where the knob has the cut, in lilac where the LFO has it now",
                  first_column_of(VIEW_LILAC, 9, 60, 222, 2) < cut - 50 && first_column_of(VIEW_YELLOW, 9, 60, 222, 2) == cut
                  && as_if_drawn_again(&graph));
            save(directory, "9_play_band_graph_lfo");
            graph.bank_out[2] = 0;
            view_show(&graph);
            check("the LFO at its middle: the lilac curve is under the knob's, not seen", first_column_of(VIEW_YELLOW, 9, 60, 222, 2) == cut
                  && pixels_of(VIEW_LILAC, 9, 36, 222, 60) == 0 && as_if_drawn_again(&graph));
            cable(graph.banked_mod[PLAY_BANKED_LP], KNOB_FROM_LFO + 2, 0);
            graph.band_graph = 0;
            view_show(&graph);
            check("the second after the last turn gone: the scene is back", scene_shown(graph.style) && as_if_drawn_again(&graph));
            graph.band_graph = 1;
            graph.layer = 1;
            view_show(&graph);
            check("on another layer: no band's graph", scene_shown(graph.style) && as_if_drawn_again(&graph));
            view_show(&band);
        }
        cable(band.banked_mod[PLAY_BANKED_LP], KNOB_FROM_LFO + 2, -30);
        band.bank_lfo = 2;
        band.amount_touched = PANEL_ENC_VALUES + 3;
        view_show(&band);
        view_amount_line_text(text, &band);
        check("an LFO onto LP: LP -30, its mark under LP's dial", same(text, "LP -30") && pixels_of(VIEW_LILAC, 181 + 2 * 4, 166, 3, 5) == 15
              && as_if_drawn_again(&band));
        view_show(&m);
        check("back to the second layer: nothing at the right of the value line", pixels_of(VIEW_NIGHT, 138, 174, 94, 14) == 94 * 14 && as_if_drawn_again(&m));
    }
    m.layer = 0;
    m.touched = PANEL_ENC_VALUES;
    m.selected = 0;
    view_show(&m);
    m.page = PANEL_DELAY;
    view_show(&m);
    check("the GLO key: the end of the chain in the play page's place, no dial left", pixels_of(VIEW_YELLOW, 20, 112, 32, 32) == 0
          && !contour_of(0) && !contour_of(1) && !contour_of(2) && !contour_of(3));
    m.page = PANEL_PLAY;
    view_show(&m);
    check("and back: the play page again", contour_of(3) > 0 && near(knob_line(3), 0) && pixels_of(VIEW_WHITE, 56, 4, 60, 18) > 60);
    /* ---- the duck: its cell second of the seven, its picture, its four lines ---- */
    m = plain();
    m.page = PANEL_DUCK;
    m.touched = PANEL_ENC_VALUES;
    view_reset();
    view_show(&m);
    check("the duck's page: the cursor on its cell, between MIX's and the delay's; seven cells in the row, all on the screen; its name in the title line and at the right",
          ring_is(eoc_x(VIEW_EOC_DUCK), 35, 28, 26, VIEW_OPEN) && ring_is(eoc_x(VIEW_EOC_MIX), 35, 28, 26, VIEW_FAINT)
          && ring_is(eoc_x(VIEW_EOC_DELAY), 35, 28, 26, VIEW_FAINT) && VIEW_EOC_DUCK == VIEW_EOC_MIX + 1 && VIEW_EOC_DELAY == VIEW_EOC_DUCK + 1
          && eoc_x(VIEW_EOC_OUT) + 28 <= 240 && pixels_of(VIEW_YELLOW, 8, 80, 60, 16) > 40 && pixels_of(VIEW_LILAC, 150, 4, 82, 18) > 40
          && pixels_of(VIEW_WHITE, 8, 4, 40, 18) > 300);
    {
        char lines[4][16];
        uint32_t n, v;
        int wide = 0;
        view_eoc_texts(lines, &m, VIEW_EOC_DUCK);
        check("at the start values: ATK 5MS, HLD 40MS, REL 204MS, DEP 100% (the engine's times and the compressor's release table)",
              same(lines[DRONE_DUCK_ATTACK], "ATK 5MS") && same(lines[DRONE_DUCK_HOLD], "HLD 40MS") && same(lines[DRONE_DUCK_RELEASE], "REL 204MS")
              && same(lines[DRONE_DUCK_DEPTH], "DEP 100%"));
        for (n = 0; n < DRONE_DUCK_NPARAM; n++)
            m.duck[n] = 0;
        view_eoc_texts(lines, &m, VIEW_EOC_DUCK);
        check("at the bottoms: ATK 1MS, HLD 0MS, REL 20MS, DEP 0%", same(lines[0], "ATK 1MS") && same(lines[1], "HLD 0MS") && same(lines[2], "REL 20MS") && same(lines[3], "DEP 0%"));
        for (n = 0; n < DRONE_DUCK_NPARAM; n++)
            m.duck[n] = 127;
        view_eoc_texts(lines, &m, VIEW_EOC_DUCK);
        check("at the tops: ATK 100MS, HLD 508MS, REL 2.0S, DEP 100%", same(lines[0], "ATK 100MS") && same(lines[1], "HLD 508MS") && same(lines[2], "REL 2.0S") && same(lines[3], "DEP 100%"));
        for (n = 0; n < DRONE_DUCK_NPARAM; n++)
            for (v = 0; v < 128u; v++) {
                m.duck[n] = (uint8_t)v;
                view_eoc_texts(lines, &m, VIEW_EOC_DUCK);
                wide |= font_text_width(lines[n], 2) > 110u;
            }
        check("every line of every value fits the 110 pixels it has (a line too wide is not drawn)", !wide);
        m = plain();
        m.page = PANEL_DUCK;
        m.touched = PANEL_ENC_VALUES;
    }
    view_reset();
    view_show(&m);
    check("the four lines: the one turned last (ATK) in white, the others lilac", pixels_of(VIEW_WHITE, 122, 104, 110, 14) > 20 && pixels_of(VIEW_WHITE, 122, 122, 110, 50) == 0
          && pixels_of(VIEW_LILAC, 122, 122, 110, 14) > 20 && pixels_of(VIEW_LILAC, 122, 140, 110, 14) > 20 && pixels_of(VIEW_LILAC, 122, 158, 110, 14) > 20);
    check("its picture: a mark at the hit in yellow, the line of the level in white", pixels_of(VIEW_YELLOW, 10, 104, 108, 58) > 10 && picture_ink() > 60);
    save(directory, "31_eoc_duck");
    m.duck[DRONE_DUCK_DEPTH] = 0;
    view_show(&m);
    check("DEPTH 0: no dip, the line goes straight across (nothing in the lower half of the picture)", pixels_of(VIEW_WHITE, 10, 134, 108, 28) == 0 && as_if_drawn_again(&m));
    m.duck[DRONE_DUCK_DEPTH] = 127;
    m.duck[DRONE_DUCK_HOLD] = 0;
    view_show(&m);
    i = (uint32_t)pixels_of(VIEW_WHITE, 10, 140, 108, 22);
    m.duck[DRONE_DUCK_HOLD] = 127;
    view_show(&m);
    check("DEPTH at the top: the line goes down into the lower half; a longer HOLD, a longer low stretch", pixels_of(VIEW_WHITE, 10, 134, 108, 28) > 10
          && (uint32_t)pixels_of(VIEW_WHITE, 10, 140, 108, 22) > i + 10 && as_if_drawn_again(&m));
    m.duck[DRONE_DUCK_RELEASE] = 127;
    m.duck[DRONE_DUCK_ATTACK] = 127;
    view_show(&m);
    check("the longest times: the picture still ends inside its frame", as_if_drawn_again(&m) && last_column_of(VIEW_WHITE, 10, 104, 108, 58) <= 118);
    m.duck[DRONE_DUCK_ATTACK] = 0;
    watch();
    view_show(&m);
    check("a value changed: only the picture and the four lines are drawn again", top_drawn >= 100 && bottom_drawn <= 176 && as_if_drawn_again(&m));
    watch();
    view_show(&m);
    check("the duck's page shown again with nothing new: nothing is drawn", draws == 0);
    m.touched = PANEL_ENC_VALUES + 2;
    watch();
    view_show(&m);
    check("another encoder turned last: REL in white, ATK lilac", pixels_of(VIEW_WHITE, 122, 140, 110, 14) > 20 && pixels_of(VIEW_WHITE, 122, 104, 110, 14) == 0 && as_if_drawn_again(&m));
    m.page = PANEL_DELAY;
    view_show(&m);
    check("on to the delay: the cursor on its cell, the third, in the open fill; the duck's cell calm again", ring_is(eoc_x(VIEW_EOC_DELAY), 35, 28, 26, VIEW_OPEN)
          && ring_is(eoc_x(VIEW_EOC_DUCK), 35, 28, 26, VIEW_FAINT) && as_if_drawn_again(&m));
    {                                           /* any values on the duck's page: nothing outside the screen */
        uint32_t p;
        outside = 0;
        m = plain();
        m.page = PANEL_DUCK;
        r = 31;
        for (i = 0; i < 2000; i++) {
            r = r * 1664525u + 1013904223u;
            for (p = 0; p < DRONE_DUCK_NPARAM; p++)
                m.duck[p] = (uint8_t)(r >> (p * 8u));
            m.touched = (uint8_t)(r >> 5 & 7u);
            view_show(&m);
        }
        check("the duck's page with any values: nothing drawn outside the screen", !outside);
    }
    /* ---- the mixer ---- */
    view_pan_text(text, MIXER_PAN_CENTRE);
    check("the pan in the centre is 0", same(text, "0"));
    view_pan_text(text, 0);
    check("all to the left: L 64", same(text, "L 64"));
    view_pan_text(text, 128);
    check("all to the right: R 64, as far", same(text, "R 64"));
    view_level_text(text, 127);
    check("the fader at the top: 0 dB", same(text, "0"));
    /* changed on purpose (T-032 part 1): the level's start was 96, 12 dB down on the fader's curve; it is 64 on the SQUARE curve, 40 log10(127 / 64) */
    view_level_text(text, 64);
    check("at its start: 12 dB down", same(text, "-12"));
    view_level_text(text, 96);
    check("96 on the SQUARE curve: 5 dB down; one place: 84 dB down", same(text, "-5") && (view_level_text(text, 1), same(text, "-84")));
    view_level_text(text, 128);
    check("a place over 0 dB is still 0 (rounded, as the places under it)", same(text, "0"));
    view_level_text(text, 130);
    check("+1 dB from the third place over", same(text, "+1"));
    view_level_text(text, 158);
    check("+12 dB", same(text, "+12"));
    view_level_text(text, 188);
    check("the fader at its top: +24 dB", same(text, "+24"));
    view_level_text(text, 0);
    check("at the bottom: off", same(text, "OFF"));
    m = plain();
    m.page = PANEL_MIXER;
    m.selected = DRONE_VOICES;                  /* no channel selected */
    m.mixer_pick = MIXER_PICK_START;            /* the four knobs hold OP1, OP2, OP3 and the kick (T-032 part 4) */
    for (i = 0; i < PANEL_CHANNELS; i++) {
        uint32_t p;
        for (p = 0; p < MIXER_NVALUE; p++)
            m.mixer[i][p] = mixer_spec[p].start;
    }
    m.voices_heard |= 1u << MIXER_KICK;
    view_reset();
    view_show(&m);
    check("the mixer: the end of the chain, EOC in the voice's place and MIX at the right; its cell, the first of the chain, in the open fill",
          pixels_of(VIEW_WHITE, 8, 4, 40, 18) > 300 && pixels_of(VIEW_LILAC, 190, 4, 42, 18) > 30 && ring_is(eoc_x(VIEW_EOC_MIX), 35, 28, 26, VIEW_OPEN)
          && pixels_of(VIEW_YELLOW, eoc_x(VIEW_EOC_DELAY), 35, 28, 2) == 0 && eoc_x(VIEW_EOC_OUT) + 28 <= 234);
    /* changed on purpose (T-032 part 3): the strips had a dim frame and pink marks when muted; they are filled panels, a muted one dim (OP2, OP4 and OP5 here) */
    check("below the chain six strips with no frame: OP1, OP3 and the kick (heard) in KNOB1, KNOB3 and KNOB4's colours; OP2 (muted, KNOB2's) a dim turquoise; OP4 and OP5 (muted, no knob) a dim calm fill; "
          "nothing yellow, nothing in a dim frame",
          strip_ring_is(0, knob_scaled(0, 255)) && strip_ring_is(2, knob_scaled(2, 255)) && strip_ring_is(MIXER_KICK, knob_scaled(3, 255))
          && strip_ring_is(1, strip_fill(1)) && lum(strip_fill(1)) < lum(knob_scaled(1, 255)) && strip_ring_is(3, strip_fill(3)) && strip_ring_is(4, strip_fill(4))
          && lum(strip_fill(3)) < lum(VIEW_FAINT) && strip_fill(3) == strip_fill(4) && pixels_of(VIEW_WHITE, 122, 76, 72, 86) == 0 && pixels_of(VIEW_DIM, 0, 74, 240, 90) == 0
          && pixels_of(VIEW_YELLOW, 0, 74, 240, 166) == 0);
    check("at the bottom, as the keys: the OP boxes 1, 3 and 6 white, OP2's, OP4's and OP5's pink (muted); no mute boxes under them",
          pixels_of(VIEW_WHITE, 8, 195, 34, 16) > 300 && pixels_of(VIEW_WHITE, 84, 195, 34, 16) > 300 && pixels_of(VIEW_WHITE, 122, 195, 72, 16) == 0
          && pixels_of(VIEW_PINK, 122, 195, 34, 16) > 300 && pixels_of(VIEW_PINK, 160, 195, 34, 16) > 300 && pixels_of(VIEW_WHITE, 198, 195, 34, 16) > 300
          && pixels_of(VIEW_PINK, 46, 195, 34, 16) > 300 && pixels_of(VIEW_WHITE, 46, 195, 34, 16) == 0 && pixels_of(VIEW_PINK, 8, 195, 34, 16) == 0
          && pixels_of(VIEW_NIGHT, 0, 212, 240, 18) == 240 * 18);
    check("a muted voice's strip is dim, with no pink mark (pink is the key's); a strip that no knob holds keeps white controls (OP1's, a strip that KNOB1 holds, has night ones)",
          pixels_of(VIEW_PINK, 0, 74, 240, 90) == 0 && pixels_of(VIEW_NIGHT, 8, 76, 34, 86) > 60 && pixels_of(VIEW_WHITE, 8, 76, 34, 86) == 0 && lum(strip_fill(1)) < lum(strip_fill(0)));
    check("no voices' boxes of the other pages under them", pixels_of(VIEW_NIGHT, 0, 230, 240, 8) == 240 * 8);
    /* changed on purpose (T-032 part 4): with no channel the four names were OP1 to OP4, the last "OP4"; it is now the selection's, at a start OP1, OP2, OP3 and KICK */
    check("no channel selected: the levels of the selection (at a start OP1, OP2, OP3, the kick) in the row below the strips, the kick's name KICK over the last",
          pixels_of(VIEW_WHITE, 8, 177, 56, 14) > 30 && pixels_of(VIEW_WHITE, 124, 177, 56, 14) > 30 && pixels_of(VIEW_WHITE, 182, 177, 56, 14) > 30
          && pixels_of(knob_scaled(0, 255), 8, 166, 56, 7) == (int)glyph_pixels("OP1") && pixels_of(knob_scaled(1, 255), 66, 166, 56, 7) == (int)glyph_pixels("OP2")
          && pixels_of(knob_scaled(2, 255), 124, 166, 56, 7) == (int)glyph_pixels("OP3") && pixels_of(knob_scaled(3, 255), 182, 166, 56, 7) == (int)glyph_pixels("KICK"));
    {   /* the selection changes alone: the row is drawn again (the early return of an unchanged mixer must compare it), a knob with no strip is empty */
        view_model_t picked = m;
        picked.mixer_pick = 1u << 1 | 1u << 4;  /* OP2 and OP5 only */
        view_show(&picked);
        check("a selection of OP2 and OP5: their names and levels on KNOB1 and KNOB2, the two other knobs hold nothing (no name, no value)",
              pixels_of(knob_scaled(0, 255), 8, 166, 56, 7) == (int)glyph_pixels("OP2") && pixels_of(knob_scaled(1, 255), 66, 166, 56, 7) == (int)glyph_pixels("OP5")
              && pixels_of(VIEW_WHITE, 8, 177, 56, 14) > 30 && pixels_of(VIEW_WHITE, 66, 177, 56, 14) > 30
              && pixels_of(VIEW_NIGHT, 124, 166, 114, 7) == 114 * 7 && pixels_of(VIEW_NIGHT, 124, 177, 114, 14) == 114 * 14 && as_if_drawn_again(&picked));
        picked.mixer_pick = 1u << 5;
        view_show(&picked);
        check("the kick alone: KICK on KNOB1 (in its colour) with its level; the others empty", pixels_of(knob_scaled(0, 255), 8, 166, 56, 7) == (int)glyph_pixels("KICK")
              && pixels_of(VIEW_WHITE, 8, 177, 56, 14) > 30 && pixels_of(VIEW_NIGHT, 66, 166, 172, 7) == 172 * 7 && pixels_of(VIEW_NIGHT, 66, 177, 172, 14) == 172 * 14 && as_if_drawn_again(&picked));
        view_show(&m);
    }
    {   /* the faders above 0 dB: one scale of 188 places for all six strips, a mark at 0 dB (place 127), a voice's handle goes up to +24 dB, the kick's stops at the mark */
        view_model_t up = m;
        int mark_ok = 1, c;
        up.mixer[0][MIXER_LEVEL] = 127;
        up.mixer[1][MIXER_LEVEL] = 0;
        up.mixer[MIXER_KICK][MIXER_LEVEL] = 127;
        up.mixer[4][MIXER_LEVEL] = 188;         /* OP5, heard here (changed on purpose, T-032 part 3: a muted strip is dim, not pink, and no knob holds OP5: its controls are white) */
        up.voices_heard |= 1u << 4;
        view_show(&up);
        for (c = 0; c < (int)PANEL_CHANNELS; c++)
            mark_ok &= pixels_of(screen[111][VIEW_STRIP_X((uint32_t)c) + 1], (int)VIEW_STRIP_X((uint32_t)c) + 1, 111, 4, 1) == 4 && screen[111][VIEW_STRIP_X((uint32_t)c) + 1] != strip_fill((uint32_t)c);
        check("a small mark at 0 dB on each of the six strips, at the same height", mark_ok);
        check("OP1 at 0 dB and the kick at its top (0 dB) have their handle on the mark; OP5 at +24 dB at the top of the line; OP2 at the bottom",
              pixels_of(VIEW_NIGHT, (int)VIEW_STRIP_X(0) + 5, 109, 13, 5) == 65 && pixels_of(VIEW_NIGHT, (int)VIEW_STRIP_X(MIXER_KICK) + 5, 109, 13, 5) == 65
              && pixels_of(VIEW_WHITE, (int)VIEW_STRIP_X(4) + 5, 92, 13, 5) == 65 && pixels_of(VIEW_WHITE, (int)VIEW_STRIP_X(4) + 5, 109, 13, 5) == 0
              && handle_at(1, 144) && as_if_drawn_again(&up));
        view_mixer_text(text, &up, 4, MIXER_LEVEL);
        check("OP5's LEVEL in the row: +24", same(text, "+24") && pixels_of(VIEW_WHITE, 8, 177, 56, 14) > 30);
        view_mixer_text(text, &up, 0, MIXER_LEVEL);
        check("OP1's: 0", same(text, "0"));
        view_mixer_text(text, &up, MIXER_KICK, MIXER_LEVEL);
        check("the kick's: 0 at its top (127)", same(text, "0"));
        up.mixer[MIXER_KICK][MIXER_LEVEL] = 64;     /* changed on purpose (T-032 part 1): -12 was at 96 on the fader's curve */
        view_mixer_text(text, &up, MIXER_KICK, MIXER_LEVEL);
        check("and -12 at 64, the SQUARE curve's start", same(text, "-12"));
        up.mixer[MIXER_KICK][MIXER_SEND_DELAY] = 64, up.mixer[MIXER_KICK][MIXER_SEND_REVERB] = 32;
        view_mixer_text(text, &up, MIXER_KICK, MIXER_SEND_DELAY);
        check("a send on the SQUARE curve too: -12 at 64 (its start)", same(text, "-12"));
        view_mixer_text(text, &up, MIXER_KICK, MIXER_SEND_REVERB);
        check("-24 at 32 (40 log10(127 / 32)), where it was -12 on the straight gain", same(text, "-24"));
        up.mixer[MIXER_KICK][MIXER_SEND_REVERB] = 127;
        view_mixer_text(text, &up, MIXER_KICK, MIXER_SEND_REVERB);
        check("0 at the top", same(text, "0"));
        up.mixer[MIXER_KICK][MIXER_SEND_REVERB] = 0;
        view_mixer_text(text, &up, MIXER_KICK, MIXER_SEND_REVERB);
        check("OFF at 0", same(text, "OFF"));
        up.mixer[4][MIXER_LEVEL] = 255;         /* held to the fader's top, not wrapped by a mask */
        view_show(&up);
        view_mixer_text(text, &up, 4, MIXER_LEVEL);
        check("a byte over 188 is drawn at the top of the line, +24", same(text, "+24") && pixels_of(VIEW_WHITE, (int)VIEW_STRIP_X(4) + 5, 92, 13, 5) == 65 && as_if_drawn_again(&up));
        up.mixer[4][MIXER_LEVEL] = 188;
        up.duck_amount[4] = 31;
        view_show(&up);
        check("a DUCK on OP5 at +24 dB hangs from its handle on the same scale: from y 97, 9 pixels (as at 96: the scale is the fader's, not the voice's)",
              pixels_of(VIEW_TURQUOISE, (int)VIEW_STRIP_X(4), 76, 34, 21) == 0 && pixels_of(VIEW_TURQUOISE, (int)VIEW_STRIP_X(4), 97, 34, 9) == 3 * 9 + 2 * 6
              && pixels_of(VIEW_TURQUOISE, (int)VIEW_STRIP_X(4), 106, 34, 56) == 0 && as_if_drawn_again(&up));
        up.mixer[4][MIXER_LEVEL] = 64;          /* T-032 part 1: under 0 dB the bar ends at the knob's place of the ducked level, on the SQUARE curve */
        view_show(&up);
        check("a DUCK of 31 (12 dB) on OP5 at 64: from under its handle down to the curve's place of 12 dB less (31.7), 9 pixels",
              pixels_of(VIEW_TURQUOISE, (int)VIEW_STRIP_X(4), 76, 34, 56) == 0 && duck_rows(4) == duck_tall(64, 31) && duck_tall(64, 31) == 9 && as_if_drawn_again(&up));
        up.duck_amount[4] = 127;
        view_show(&up);
        check("a DUCK of 127 (50 dB) at 64: down to the line's foot (the ducked level is silent), cut there as ever", duck_rows(4) == duck_tall(64, 127) && duck_tall(64, 127) == 16
              && as_if_drawn_again(&up));
        up.mixer[4][MIXER_LEVEL] = 188;
        up.duck_amount[4] = 0;
        view_show(&up);
        save(directory, "11_mixer_up");
        view_show(&m);
    }
    save(directory, "10_mixer");
    watch();
    view_show(&m);
    check("the mixer, nothing changed: nothing is drawn", draws == 0);
    low_edge = last_column_of(VIEW_NIGHT, 12, 80, 26, 7);
    m.mixer[0][MIXER_PAN] = 128;
    watch();
    view_show(&m);
    check("a voice's pan to the right: its mark goes right; only its strip and the row of values are drawn again",
          last_column_of(VIEW_NIGHT, 12, 80, 26, 7) > low_edge + 8 && top_drawn >= 76 && bottom_drawn <= 191
          && strip_ring_is(1, strip_fill(1)) && as_if_drawn_again(&m));
    m.mixer[0][MIXER_LEVEL] = 0;
    view_show(&m);
    i = (uint32_t)pixels_of(VIEW_NIGHT, 13, 88, 13, 32);
    m.mixer[0][MIXER_LEVEL] = 127;
    view_show(&m);
    check("its level up: the fader's knob is in the top half of its line", (uint32_t)pixels_of(VIEW_NIGHT, 13, 88, 13, 32) > i + 60);
    m.selected = 1;
    m.channel = 2;
    m.post[1] = 1;
    m.mixer[1][MIXER_SEND_DELAY] = 127;
    view_show(&m);
    check("a channel selected: its strip and its OP box have the open fill, no frame, the others not; it is muted: its strip dim (still lighter than OP4's, muted and not open), its number pink in the box",
          strip_ring_is(1, strip_fill(1)) && lum(strip_fill(1)) > lum(strip_fill(3)) && pixels_of(VIEW_YELLOW, 0, 74, 240, 90) == 0 && ring_is(46, 195, 34, 16, VIEW_OPEN)
          && pixels_of(VIEW_PINK, 50, 196, 26, 14) > 20 && ring_is(8, 195, 34, 16, VIEW_WHITE) && as_if_drawn_again(&m));
    check("its four values in the row below: LEVEL, PAN, SEND 1, SEND 2", pixels_of(VIEW_WHITE, 8, 177, 56, 14) > 30
          && pixels_of(VIEW_WHITE, 66, 177, 56, 14) > 20 && pixels_of(VIEW_WHITE, 124, 177, 56, 14) > 30 && pixels_of(VIEW_WHITE, 182, 177, 56, 14) > 30);
    check("the names above them, in the knobs' order: LEVEL, SEND 1, SEND 2, PAN",
          pixels_of(knob_scaled(0, 255), 8, 166, 56, 7) == (int)glyph_pixels("LEVEL") && pixels_of(knob_scaled(1, 255), 66, 166, 56, 7) == (int)glyph_pixels("SEND 1")
          && pixels_of(knob_scaled(2, 255), 124, 166, 56, 7) == (int)glyph_pixels("SEND 2") && pixels_of(knob_scaled(3, 255), 182, 166, 56, 7) == (int)glyph_pixels("PAN"));
    check("and the values under them: SEND 1 (the delay's, at the top: 0) in the second place, the pan (in the centre: 0) in the last",
          pixels_of(VIEW_WHITE, 66, 177, 56, 14) > 0 && pixels_of(VIEW_WHITE, 182, 177, 56, 14) > 0
          && last_column_of(VIEW_WHITE, 182, 177, 56, 14) - 182 + 1 == (int)font_text_width("0", 2));
    check("the top line says MIX, which channel, and that its sends are taken after the level", pixels_of(VIEW_LILAC, 88, 4, 144, 18) > 120);
    save(directory, "11_mixer_channel");
    m.voices_heard |= 1u << 1;
    watch();
    view_show(&m);
    check("OP2 heard again: its box and its strip lose their pink; the strips and the keys' boxes only are drawn",
          pixels_of(VIEW_PINK, 46, 76, 34, 154) == 0 && top_drawn >= 76 && as_if_drawn_again(&m));
    m.voices_heard &= (uint8_t)~(1u << 1);
    view_show(&m);
    m.page = PANEL_DELAY;
    view_show(&m);
    check("SELECT on to the delay: no strip and no mixer's keys left, the voices' boxes again, the open fill on its cell",
          pixels_of(VIEW_YELLOW, 46, 100, 34, 56) == 0 && pixels_of(VIEW_WHITE, BOX_X(0), 212, BOX_W, 18) > BOX_FILLED
          && pixels_of(VIEW_NIGHT, 8, 4, 40, 18) > 60 && ring_is(eoc_x(VIEW_EOC_DELAY), 35, 28, 26, VIEW_OPEN)
          && pixels_of(VIEW_YELLOW, eoc_x(VIEW_EOC_MIX), 35, 28, 2) == 0 && as_if_drawn_again(&m));
    m.page = PANEL_MIXER;
    view_show(&m);
    check("and the mixer again", strip_ring_is(1, strip_fill(1)) && lum(strip_fill(1)) > lum(strip_fill(3)) && as_if_drawn_again(&m));
    {                                           /* out of the mixer to each page a key opens from it: no OP box or mute box left */
        static const uint32_t to[] = { PANEL_PLAY, PANEL_BANK, PANEL_NOISE, PANEL_COMP };
        uint32_t t;
        for (t = 0; t < sizeof to / sizeof to[0]; t++) {
            m.page = PANEL_MIXER;
            view_show(&m);
            m.page = (uint8_t)to[t];
            view_show(&m);
            check("from the mixer to another page: drawn as if all at once, the voices' boxes back", as_if_drawn_again(&m)
                  && pixels_of(VIEW_WHITE, BOX_X(0), 212, BOX_W, 18) > BOX_FILLED && pixels_of(VIEW_PINK, 0, 195, 240, 35) == 0);
        }
        m.page = PANEL_MIXER;
    }
    r = 7;
    for (i = 0; i < 3000; i++) {                /* any values on the mixer: nothing outside the screen */
        uint32_t p;
        r = r * 1664525u + 1013904223u;
        m.selected = (uint8_t)(r >> 3 & 3u);
        m.channel = (uint8_t)(r >> 6 & 7u);
        for (p = 0; p < PANEL_CHANNELS * MIXER_NVALUE; p++)
            m.mixer[p / MIXER_NVALUE][p % MIXER_NVALUE] = (uint8_t)(r >> (p % 24u + 8u));
        for (p = 0; p < PANEL_CHANNELS; p++)
            m.post[p] = (uint8_t)(r >> (p + 1));
        view_show(&m);
    }
    check("the mixer with any values: nothing drawn outside the screen", !outside);
    /* ---- the mixer's DUCK: a bar on each strip, and the row with OCT- held ---- */
    m = plain();
    m.page = PANEL_MIXER;
    m.selected = DRONE_VOICES;
    m.mixer_pick = MIXER_PICK_START;
    for (i = 0; i < PANEL_CHANNELS; i++) {
        uint32_t p;
        for (p = 0; p < MIXER_NVALUE; p++)
            m.mixer[i][p] = mixer_spec[p].start;
    }
    m.voices_heard = 0x3Fu;
    view_reset();
    view_show(&m);
    /* changed on purpose (T-032 part 3): OP2's strip is KNOB2's turquoise, the palette's own: no bar of it anywhere else, and nothing white on OP2's strip (its controls are night) */
    check("every amount 0 (OFF): no turquoise on the five other strips, nothing white on OP2's turquoise one, the row of values as it was",
          pixels_of(VIEW_TURQUOISE, 8, 76, 34, 86) == 0 && pixels_of(VIEW_TURQUOISE, 84, 76, 148, 86) == 0 && strip_ring_is(1, VIEW_TURQUOISE) && pixels_of(VIEW_WHITE, 46, 76, 34, 86) == 0);
    m.duck_amount[1] = 31;
    m.duck_amount[2] = 127;
    watch();
    view_show(&m);
    i = (uint32_t)(top_drawn >= 76 && bottom_drawn <= 191);
    {
        int a = pixels_of(VIEW_WHITE, VIEW_STRIP_X(1), 76, 34, 86), b = pixels_of(VIEW_TURQUOISE, VIEW_STRIP_X(2), 76, 34, 86);       /* OP2's bar is white: its strip is turquoise */
        /* the line's pixels are of the 188 places of the knob (a voice's 24 dB above 0 dB too): the handle at level 64 has its foot at 132; the line's end is at 148 (VIEW_STRIP_Y + 16 + 56).
         * Changed on purpose (T-032 part 1): the start was 96 (foot at 123), and the bar was 31 places of the fader long (9 pixels) and 127 cut at the bottom (25); it now ends at the knob's place
         * of the ducked level on the SQUARE curve (duck_tall): 31 (12 dB) from 64 is 9 pixels, 127 cut at the bottom (16) */
        check("a bar on a strip from the fader's handle down, to the knob's place of the ducked level: 31 reaches 9 pixels (a bar of 3 with a cap of 9 over two rows), 127 is cut at the fader's bottom"
              " (16 pixels); none above the handle, none below the line",
              a == 3 * duck_tall(64, 31) + 2 * 6 && duck_tall(64, 31) == 9 && b == 3 * duck_tall(64, 127) + 2 * 6 && duck_tall(64, 127) == 16
              && pixels_of(VIEW_WHITE, VIEW_STRIP_X(1), 76, 34, 56) == 0
              && pixels_of(VIEW_TURQUOISE, VIEW_STRIP_X(2), 76, 34, 56) == 0 && pixels_of(VIEW_TURQUOISE, VIEW_STRIP_X(2), 148, 34, 14) == 0
              && pixels_of(VIEW_WHITE, VIEW_STRIP_X(1), 132, 34, 9) > 20 && pixels_of(VIEW_TURQUOISE, VIEW_STRIP_X(0), 76, 34, 86) == 0
              && pixels_of(VIEW_TURQUOISE, VIEW_STRIP_X(3), 76, 34, 86) == 0 && as_if_drawn_again(&m));
    }
    check("only the strips and the row of values are drawn again", i);
    m.mixer[2][MIXER_LEVEL] = 0;
    view_show(&m);
    check("the fader at its bottom: the handle is at the line's end, no room below it: no bar", pixels_of(VIEW_TURQUOISE, VIEW_STRIP_X(2), 76, 34, 86) == 0 && as_if_drawn_again(&m));
    m.mixer[2][MIXER_LEVEL] = 96;
    m.duck_amount[2] = 1;
    view_show(&m);
    check("an amount of 1 is a bar a pixel long, still", pixels_of(VIEW_TURQUOISE, VIEW_STRIP_X(2), 76, 34, 86) > 2 && pixels_of(VIEW_TURQUOISE, VIEW_STRIP_X(2), 76, 34, 86) < 12);
    m.duck_amount[MIXER_KICK] = 127;
    view_show(&m);
    check("the kick's strip (OP6) never has one", pixels_of(VIEW_TURQUOISE, VIEW_STRIP_X(MIXER_KICK), 76, 34, 86) == 0 && as_if_drawn_again(&m));
    m.duck_amount[MIXER_KICK] = 0;
    m.duck_amount[2] = 0;
    m.duck_amount[0] = 0;
    view_show(&m);
    m.duck_held = 1;
    watch();
    view_show(&m);
    i = (uint32_t)(top_drawn >= 166 && bottom_drawn <= 191);
    /* changed on purpose (T-032 part 4): the four were the DUCKs of OP1 to OP4; now the selection's voices' DUCKs (OP1, OP2, OP3 at a start), and the kick's knob is its level; changed on purpose (T-032 part 3): the names are in their knobs' colours (a DUCK's turquoise), a small DB in lilac after each level in dB, the kick's too */
    check("OCT- held, no channel: the selected voices' levels are their DUCKs: their names in turquoise, OP2's -12 with DB, OP1's OFF with none; the kick's knob is its level, KICK in its knob's colour (KNOB4's), with a DB after its level too",
          pixels_of(VIEW_TURQUOISE, 8, 166, 56, 7) == (int)glyph_pixels("OP1") && pixels_of(VIEW_TURQUOISE, 66, 166, 56, 7) == (int)glyph_pixels("OP2")
          && pixels_of(VIEW_TURQUOISE, 124, 166, 56, 7) == (int)glyph_pixels("OP3") && pixels_of(knob_scaled(3, 255), 182, 166, 56, 7) == (int)glyph_pixels("KICK")
          && pixels_of(VIEW_TURQUOISE, 182, 166, 56, 7) == 0 && pixels_of(VIEW_WHITE, 182, 177, 56, 14) > 30
          && pixels_of(VIEW_LILAC, 66 + 38, 184, 12, 7) == (int)glyph_pixels("DB") && pixels_of(VIEW_WHITE, 66, 177, 34, 14) > 30
          && pixels_of(VIEW_LILAC, 8, 184, 56, 7) == 0 && pixels_of(VIEW_WHITE, 8, 177, 34, 14) > 30 && as_if_drawn_again(&m));
    check("only the row of values is drawn", i);
    save(directory, "11_mixer_duck_held");
    view_show(&m);
    m.duck_amount[1] = 127;
    view_show(&m);
    check("its amount at the top: -50", pixels_of(VIEW_WHITE, 66, 177, 34, 14) > 30 && pixels_of(VIEW_LILAC, 66 + 38, 184, 12, 7) == (int)glyph_pixels("DB") && as_if_drawn_again(&m));
    m.duck_amount[1] = 31;
    m.selected = 1;
    m.channel = 2;
    view_show(&m);
    check("OCT- held, OP2 selected: KNOB1 is DUCK in turquoise, -12 DB; KNOB2 to KNOB4 are SEND 1, SEND 2, PAN as ever",
          pixels_of(VIEW_TURQUOISE, 8, 166, 56, 7) == (int)glyph_pixels("DUCK") && pixels_of(VIEW_LILAC, 8 + 38, 184, 12, 7) == (int)glyph_pixels("DB")
          && pixels_of(knob_scaled(1, 255), 66, 166, 56, 7) == (int)glyph_pixels("SEND 1") && pixels_of(knob_scaled(2, 255), 124, 166, 56, 7) == (int)glyph_pixels("SEND 2")
          && pixels_of(knob_scaled(3, 255), 182, 166, 56, 7) == (int)glyph_pixels("PAN") && pixels_of(VIEW_TURQUOISE, 124, 166, 114, 7) == 0 && as_if_drawn_again(&m));
    m.duck_held = 0;
    view_show(&m);
    check("OCT- let go: LEVEL again in KNOB1's colour; the only turquoise left in the row is SEND 1's name (KNOB2's)", pixels_of(knob_scaled(0, 255), 8, 166, 56, 7) == (int)glyph_pixels("LEVEL")
          && pixels_of(VIEW_TURQUOISE, 0, 166, 240, 25) == (int)glyph_pixels("SEND 1") && as_if_drawn_again(&m));
    m.channel = MIXER_KICK + 1u;
    m.selected = 0;
    m.duck_held = 1;
    view_show(&m);
    check("OCT- held, the kick's channel: it has no DUCK, KNOB1 is its LEVEL in KNOB1's colour, the only turquoise in the row is SEND 1's name", pixels_of(knob_scaled(0, 255), 8, 166, 56, 7) == (int)glyph_pixels("LEVEL")
          && pixels_of(VIEW_TURQUOISE, 0, 166, 240, 25) == (int)glyph_pixels("SEND 1") && as_if_drawn_again(&m));
    outside = 0;
    r = 41;
    for (i = 0; i < 3000; i++) {                /* any values, any channel, OCT- held or not: nothing outside the screen */
        uint32_t p;
        r = r * 1664525u + 1013904223u;
        m.selected = (uint8_t)(r >> 3 & 3u);
        m.channel = (uint8_t)(r >> 6 & 7u);
        m.duck_held = (uint8_t)(r >> 9 & 1u);
        for (p = 0; p < PANEL_CHANNELS; p++) {
            m.duck_amount[p] = (uint8_t)(r >> (p + 10u));
            m.mixer[p][MIXER_LEVEL] = (uint8_t)(r >> (p + 13u));
        }
        view_show(&m);
    }
    check("the mixer with any DUCK amounts: nothing drawn outside the screen", !outside);
    mixer_screen_tests(directory);
    m = plain();
    m.page = PANEL_PLAY;
    m.touched = PANEL_ENC_VALUES;
    view_show(&m);

    r = 99;
    for (i = 0; i < 3000; i++) {                /* any values on the play page: nothing outside the screen, no knob out of its list */
        uint32_t p;
        r = r * 1664525u + 1013904223u;
        m.style = (uint8_t)(r >> 8);
        m.freq = (uint16_t)(r >> 12);
        m.layer = (uint8_t)((r >> 5) % 16u);
        m.touched = (uint8_t)(r >> 20 & 15u);
        m.selected = (uint8_t)(r >> 3 & 3u);
        for (p = 0; p < PLAY_NKNOB; p++)
            m.knob[p] = (uint8_t)(r >> ((p + 9u) % 32u));     /* 24 knobs: the shift goes round below 32 */
        for (p = 0; p < DRONE_HOWL_NPARAM; p++)
            m.howl[p] = (uint8_t)(r >> (p + 3u));
        m.howl_full = (uint8_t)(r >> 30 & 1u);
        for (p = 0; p < DESIGN_SLOTS; p++)
            m.design_place[p] = (uint8_t)(r >> (p % 25u));      /* past 127 too: held */
        m.design = r >> 31 ? &view_test_design : 0;
        m.bow_source = (uint8_t)(r >> 2);
        view_show(&m);
    }
    check("the play page with any values: nothing drawn outside the screen", !outside);
    {   /* GLASS's feedback cable (Kevin, 2026-12-21, and after Macro Craft's Draft 49: "let me set the feedback filter form wasp, to latter"): white key 3, its dials TIME, FILT, CUT, RES; white key
         * 4, POL and three blank places; the value line of each (the real time in ms, the filter's name, the cutoff in hertz, the resonance in percent, the polarity's name); with FILTER OFF
         * CUTOFF and RESONANCE dim, "CUTOFF OFF", "RESONANCE OFF"; the cable's marks; the amount line with the LFO key held; the picture GLASS's scene */
        static const struct { uint32_t knob; uint32_t value; const char *text; } line[] = {
            { DRONE_FB_KNOB_TIME, 256, "TIME 0.73 MS" }, { DRONE_FB_KNOB_TIME, 0, "TIME 0.36 MS" }, { DRONE_FB_KNOB_TIME, 4095, "TIME 6.164 MS" },
            { DRONE_FB_KNOB_TIME, 257, "TIME 0.727 MS" }, { DRONE_FB_KNOB_TIME, 272, "TIME 0.75 MS" }, { DRONE_FB_KNOB_TIME, 4080, "TIME 6.14 MS" },
            { DRONE_FB_KNOB_FILTER, 0, "FILTER OFF" }, { DRONE_FB_KNOB_FILTER, 1, "FILTER LADDER" }, { DRONE_FB_KNOB_FILTER, 2, "FILTER MS-20" },
            { DRONE_FB_KNOB_FILTER, 3, "FILTER POLIVOKS" }, { DRONE_FB_KNOB_FILTER, 4, "FILTER WASP" },
            { DRONE_FB_KNOB_CUTOFF, 127, "CUTOFF 7.1 KHZ" }, { DRONE_FB_KNOB_CUTOFF, 100, "CUTOFF 2.0 KHZ" }, { DRONE_FB_KNOB_CUTOFF, 0, "CUTOFF 20 HZ" },
            { DRONE_FB_KNOB_CUTOFF, 126, "CUTOFF 6.8 KHZ" }, { DRONE_FB_KNOB_RESONANCE, 0, "RESONANCE 0%" }, { DRONE_FB_KNOB_RESONANCE, 127, "RESONANCE 100%" },
            { DRONE_FB_KNOB_POLARITY, 0, "+" }, { DRONE_FB_KNOB_POLARITY, 1, "- INVERTED" },
        };
        static const char *const word[4] = { "TIME", "FILT", "CUT", "RES" };
        view_model_t g = plain();
        const int glass = panel_play_kind(STYLE_GLASS);
        uint32_t n, k, words = 1, lines = 1, fit = 1;
        g.page = PANEL_PLAY;
        g.selected = 2;
        g.style = STYLE_GLASS;
        g.knob[PLAY_STYLE] = STYLE_GLASS;
        g.mixer[2][MIXER_LEVEL] = DRONE_FADER_UNITY;
        g.fb_time = 256, g.fb_cutoff = 100, g.fb_filter = DRONE_FB_FILTER_OF(DRONE_WASP);
        g.layer = PANEL_PLAY_CABLE_LAYER;
        g.touched = PANEL_ENC_VALUES;
        view_reset();
        view_show(&g);
        for (n = 0; n < 4u; n++)
            words &= pixels_of(n ? VIEW_LILAC : VIEW_WHITE, VIEW_DIAL_X(n) - 26, 150, 52, 14) == (int)tall_pixels(word[n])
                     && same(label_of(view_play_name(panel_play_knob(PANEL_ENC_VALUES + n, g.layer, glass), glass, STYLE_GLASS, 0)), word[n]) && knob_line(n) >= 0;
        check("GLASS's white key 3: TIME, FILT, CUT and RES under the four dials", words && as_if_drawn_again(&g));
        check("its squares: white keys 1 to 4 and 8 to 10, the third in hand", squares_are(0x0Fu | PANEL_PLAY_FIXED, PANEL_PLAY_CABLE_LAYER));
        check("TIME at 256 (16 frames of 255.94): its dial a sixteenth of the way; FILTER WASP, the list's end: its dial at its top; CUTOFF at 100", near(knob_line(0), 16 * VIEW_DIAL_STEPS / 256)
              && knob_line(1) == (int)VIEW_DIAL_STEPS && near(knob_line(2), 100 * VIEW_DIAL_STEPS / 127) && knob_line(3) == 0);
        save(directory, "9q0_play_glass_cable");
        for (k = 0; k < sizeof line / sizeof line[0]; k++) {
            uint8_t *value = line[k].knob == DRONE_FB_KNOB_CUTOFF ? &g.fb_cutoff : line[k].knob == DRONE_FB_KNOB_RESONANCE ? &g.fb_resonance
                           : line[k].knob == DRONE_FB_KNOB_FILTER ? &g.fb_filter : &g.fb_polarity;
            if (line[k].knob == DRONE_FB_KNOB_TIME)
                g.fb_time = (uint16_t)line[k].value;
            else
                *value = (uint8_t)line[k].value;
            view_play_value_text(text, &g, PANEL_PLAY_FB + (int32_t)line[k].knob);
            if (!same(text, line[k].text))
                printf("  the cable's line: \"%s\", want \"%s\"\n", text, line[k].text);
            lines &= same(text, line[k].text);
            fit &= font_text_width(text, 2) <= 224u;
            g.fb_filter = DRONE_FB_FILTER_OF(DRONE_WASP);
        }
        check("each value's line: TIME in ms (two decimals on a whole frame, three between), FILTER its name, CUTOFF in hertz, RESONANCE in percent, + or - INVERTED", lines && fit);
        for (k = 0, fit = 1; k <= DRONE_FB_TIME_TOP; k++) {        /* every place of TIME: a line that fits, and two places a step apart never the same line */
            char before[24];
            g.fb_time = (uint16_t)k;
            view_play_value_text(text, &g, PANEL_PLAY_FB + DRONE_FB_KNOB_TIME);
            fit &= font_text_width(text, 2) <= 224u && !strncmp(text, "TIME ", 5) && (!k || !same(text, before));
            memcpy(before, text, sizeof before);
        }
        check("all 4096 places of TIME: a line that fits, each a line of its own", fit);
        g.fb_time = 256, g.fb_cutoff = 100, g.fb_resonance = 0, g.fb_polarity = 0;
        g.touched = PANEL_ENC_VALUES + 2;
        view_show(&g);
        view_play_value_text(text, &g, panel_play_knob(g.touched, g.layer, glass));
        check("with a FILTER, CUTOFF is its hertz, its dial and its name lit", same(text, "CUTOFF 2.0 KHZ") && pixels_of(VIEW_WHITE, VIEW_DIAL_X(2) - 26, 150, 52, 14) == (int)tall_pixels("CUT")
              && as_if_drawn_again(&g));
        g.fb_filter = DRONE_FB_FILTER_OFF;      /* FILTER OFF: CUTOFF and RESONANCE do nothing, as POSITION with no band-pass: dim, no line, "OFF"; their values are kept */
        watch();
        view_show(&g);
        view_play_value_text(text, &g, panel_play_knob(g.touched, g.layer, glass));
        check("FILTER OFF: CUTOFF OFF, its dial and RES's dim with no line, their names dim", same(text, "CUTOFF OFF") && draws > 0 && knob_line(2) == -1 && knob_line(3) == -1
              && pixels_of(VIEW_DIM, VIEW_DIAL_X(2) - 26, 150, 52, 14) == (int)tall_pixels("CUT") && pixels_of(VIEW_DIM, VIEW_DIAL_X(3) - 26, 150, 52, 14) == (int)tall_pixels("RES")
              && g.fb_cutoff == 100 && as_if_drawn_again(&g));
        view_play_value_text(text, &g, PANEL_PLAY_FB + DRONE_FB_KNOB_RESONANCE);
        check("and RESONANCE OFF", same(text, "RESONANCE OFF"));
        save(directory, "9q1_play_glass_cable_off");
        g.fb_filter = DRONE_FB_FILTER_OF(DRONE_LADDER);
        g.touched = PANEL_ENC_VALUES + 1;
        watch();
        view_show(&g);
        view_play_value_text(text, &g, panel_play_knob(g.touched, g.layer, glass));
        check("FILTER turned to LADDER: its line, its dial on its stop, CUTOFF and RES lit again", same(text, "FILTER LADDER") && draws > 0 && near(knob_line(1), VIEW_DIAL_STEPS / 4)
              && knob_line(2) >= 0 && as_if_drawn_again(&g));
        cable(g.fb_mod[DRONE_FB_KNOB_TIME], KNOB_FROM_LFO + 2, 65);
        cable(g.fb_mod[DRONE_FB_KNOB_RESONANCE], KNOB_FROM_LFO + 7, -30);
        g.bank_lfo = 2;
        g.bank_low[2] = -32767, g.bank_high[2] = 32767;
        g.bank_used = 1u << 2 | 1u << 7;
        view_show(&g);
        check("a cable onto TIME: its mark under TIME's dial, and its range on it; RES's mark under its own", pixels_of(VIEW_LILAC, VIEW_DIAL_X(0) - 23 + 2 * 4, VIEW_MARKS_Y - 5, 3, 5) > 5
              && !no_arc(0) && pixels_of(VIEW_LILAC, VIEW_DIAL_X(3) - 23 + 7 * 4, VIEW_MARKS_Y - 5, 3, 5) > 5 && no_arc(1) && as_if_drawn_again(&g));
        g.lfo_held = 1;
        g.amount_touched = PANEL_ENC_VALUES;
        view_show(&g);
        view_amount_line_text(text, &g);
        check("the LFO key held: TIME +65 on the value line, TIME's dial in turquoise", same(text, "TIME +65") && pixels_of(VIEW_TURQUOISE, VIEW_DIAL_X(0) - 25, VIEW_DIAL_Y - 25, 51, 51) > 20
              && as_if_drawn_again(&g));
        g.amount_touched = PANEL_ENC_VALUES + 3;
        g.bank_lfo = 7;
        view_show(&g);
        view_amount_line_text(text, &g);
        check("and RESONANCE -30 for LFO 8 on KNOB4", same(text, "RESONANCE -30") && as_if_drawn_again(&g));
        cable(g.fb_mod[DRONE_FB_KNOB_RESONANCE], KNOB_FROM_LFO + 4, 10);
        cable(g.fb_mod[DRONE_FB_KNOB_RESONANCE], KNOB_FROM_ENV + 1, 10);
        g.bank_lfo = 9;                         /* a fourth source on a knob that has its three cables */
        view_show(&g);
        view_amount_line_text(text, &g);
        check("a fourth source on RESONANCE: RESONANCE 3 MAX, as every knob", same(text, "RESONANCE " KNOB_FULL_TEXT) && as_if_drawn_again(&g));
        g.amount_touched = PANEL_ENC_VALUES + 1;
        view_show(&g);
        view_amount_line_text(text, &g);
        check("FILTER takes cables too: FILTER +0 for LFO 10", same(text, "FILTER +0") && as_if_drawn_again(&g));
        g.bank_lfo = 7;
        save(directory, "9q2_play_glass_cable_lfo");
        g.lfo_held = 0;
        g.layer = PANEL_PLAY_CABLE_LAYER + 1;   /* white key 4: POLARITY on KNOB1, three blank places */
        g.touched = PANEL_ENC_VALUES;
        g.fb_polarity = 1;
        watch();
        view_show(&g);
        view_play_value_text(text, &g, panel_play_knob(g.touched, g.layer, glass));
        check("white key 4: POL under KNOB1, its dial at its end, - INVERTED; the three other places blank (no ring, no name)", same(text, "- INVERTED") && knob_line(0) == (int)VIEW_DIAL_STEPS
              && pixels_of(VIEW_WHITE, VIEW_DIAL_X(0) - 26, 150, 52, 14) == (int)tall_pixels("POL") && screen[VIEW_DIAL_Y][VIEW_DIAL_X(1)] == VIEW_NIGHT
              && pixels_of(VIEW_LILAC, VIEW_DIAL_X(1) - 26, 108, 52, 70) == 0 && pixels_of(VIEW_LILAC, VIEW_DIAL_X(3) - 26, 108, 52, 70) == 0
              && pixels_of(VIEW_YELLOW, VIEW_DIAL_X(2) - 26, 108, 52, 56) == 0 && squares_are(0x0Fu | PANEL_PLAY_FIXED, 3) && as_if_drawn_again(&g));
        save(directory, "9q3_play_glass_cable_key4");
    }
    {   /* the howl's two layers, on a GROWL (a GLASS until 2026-12-21, when GLASS lost its howl), a METAL and a BOW (a designed voice, a REED and a GLASS have none): the dials' words, each value's text on the value line, and the MIX line when the two
         * howls are other voices'; the seven squares, the howl's two at their own places on every voice */
        static const uint8_t styles[3] = { STYLE_GROWL, STYLE_METAL, STYLE_BOW };
        static const char *const word[2][4] = { { "MIX", "PTCH", "FDBK", "DTUN" }, { "CUT", "RESO", "FOLD", "" } };
        static const struct { uint8_t n, value; const char *text; uint8_t fine; } line[] = {
            { DRONE_HOWL_MIX, 0, "MIX OFF", 0 }, { DRONE_HOWL_MIX, 127, "MIX 100%", 0 }, { DRONE_HOWL_MIX, 64, "MIX 50%", 0 },
            { DRONE_HOWL_PITCH, 24, "PITCH 0 ST", 0 }, { DRONE_HOWL_PITCH, 36, "PITCH +12 ST", 0 }, { DRONE_HOWL_PITCH, 0, "PITCH -24 ST", 0 }, { DRONE_HOWL_PITCH, 48, "PITCH +24 ST", 0 },
            { DRONE_HOWL_PITCH, 24, "PITCH +0.73 ST", 93 }, { DRONE_HOWL_PITCH, 23, "PITCH -0.50 ST", 64 }, { DRONE_HOWL_PITCH, 31, "PITCH +7.25 ST", 32 },
            { DRONE_HOWL_PITCH, 24, "PITCH +0.01 ST", 1 }, { DRONE_HOWL_PITCH, 24, "PITCH +0.99 ST", 127 }, { DRONE_HOWL_PITCH, 0, "PITCH -23.01 ST", 127 },
            { DRONE_HOWL_PITCH, 48, "PITCH +24 ST", 100 }, { DRONE_HOWL_FEEDBACK, 90, "FEEDBACK 90%", 100 },
            { DRONE_HOWL_FEEDBACK, 90, "FEEDBACK 90%", 0 }, { DRONE_HOWL_FEEDBACK, 127, "FEEDBACK 127%", 0 }, { DRONE_HOWL_FEEDBACK, 0, "FEEDBACK 0%", 0 },
            { DRONE_HOWL_DETUNE, 0, "DETUNE OFF", 0 }, { DRONE_HOWL_DETUNE, 127, "DETUNE +50 CENTS", 0 }, { DRONE_HOWL_DETUNE, 1, "DETUNE +0 CENTS", 0 }, { DRONE_HOWL_DETUNE, 51, "DETUNE +20 CENTS", 0 },
            { DRONE_HOWL_CUTOFF, 100, "CUTOFF 2.0 KHZ", 0 }, { DRONE_HOWL_CUTOFF, 0, "CUTOFF 20 HZ", 0 }, { DRONE_HOWL_CUTOFF, 127, "CUTOFF 7.1 KHZ", 0 },
            { DRONE_HOWL_RESONANCE, 0, "RESONANCE 0%", 0 }, { DRONE_HOWL_RESONANCE, 127, "RESONANCE 100%", 0 },
            { DRONE_HOWL_FOLD, 0, "FOLD OFF", 0 }, { DRONE_HOWL_FOLD, 64, "FOLD X5.0", 0 }, { DRONE_HOWL_FOLD, 127, "FOLD X8.9", 0 },
        };
        view_model_t h = plain();
        uint32_t st, layer, n, k, ok = 1, words = 1, squares = 1, lines = 1;
        h.page = PANEL_PLAY;
        h.mixer[0][MIXER_LEVEL] = DRONE_FADER_UNITY;
        for (k = 0; k < DRONE_HOWL_NPARAM; k++)
            h.howl[k] = drone_howl_spec[k].start;
        for (st = 0; st < 3u; st++)
            for (layer = 0; layer < 2u; layer++) {
                int kind = panel_play_kind(styles[st]);
                h.selected = st == 2u ? DRONE_STRING_VOICE : 0;
                h.style = styles[st];
                h.knob[PLAY_STYLE] = styles[st];
                h.layer = (uint8_t)(panel_play_loop_layer(kind) + (int)layer);     /* the loop on the first free keys after the style's own (Kevin's D15) */
                h.touched = PANEL_ENC_VALUES;
                view_reset();
                view_show(&h);
                for (n = 0; n < 4u; n++)
                    words &= pixels_of(n ? VIEW_LILAC : VIEW_WHITE, VIEW_DIAL_X(n) - 26, 150, 52, 14) == (int)tall_pixels(word[layer][n])
                             && same(label_of(view_play_name(panel_play_knob(PANEL_ENC_VALUES + n, h.layer, kind), kind, styles[st], 0)), word[layer][n]);
                squares &= squares_are(panel_play_layers(kind), h.layer);     /* every voice's own layers, then the defaults' five at their places */
                ok &= as_if_drawn_again(&h) && (!layer || knob_line(3) == -1);        /* KNOB4 of the loop's second: nothing (the VCA is on key 10) */
                save(directory, st == 0u ? (layer ? "9m1_play_growl_howl_layer7" : "9m0_play_growl_howl_layer6")
                                : st == 1u ? (layer ? "9n1_play_metal_howl_layer7" : "9n0_play_metal_howl_layer6")
                                : (layer ? "9o1_play_bow_howl_layer7" : "9o0_play_bow_howl_layer6"));
            }
        check("the howl's layers on a GROWL, a METAL and a BOW: MIX, PTCH, FDBK, DTUN, then CUT, RESO, FOLD and nothing under the dials", words && ok);
        check("the squares: each voice's own layers and the five defaults, at their own places, the one in hand yellow", squares);
        for (k = 0; k < sizeof line / sizeof line[0]; k++) {
            h.howl[line[k].n] = line[k].value;
            h.howl_fine = line[k].fine;
            view_howl_text(text, line[k].n, line[k].value, line[k].fine);
            lines &= same(text, line[k].text);
            view_play_value_text(text, &h, PANEL_PLAY_HOWL + line[k].n);
            lines &= same(text, line[k].text);
            h.howl[line[k].n] = drone_howl_spec[line[k].n].start;
            h.howl_fine = 0;
        }
        check("each howl value's text: what it sets, not its place (OFF, percent, semitones, hundredths of a semitone, cents, hertz, X times)", lines);
        for (k = 0, lines = 1; k <= DRONE_HOWL_PITCH_TOP; k++) {    /* every pitch of the 6145: a text, at hundredths from the nearest, that fits the wide line, and the whole semitones as they were */
            int32_t away = (int32_t)k - (int32_t)DRONE_HOWL_PITCH_MIDDLE * 128;
            uint32_t whole = (uint32_t)(away < 0 ? -away : away);
            view_howl_text(text, DRONE_HOWL_PITCH, k / 128u, k % 128u);
            lines &= font_text_width(text, 2) <= 224u && !strncmp(text, "PITCH ", 6) && (whole % 128u ? strchr(text, '.') != 0 : strchr(text, '.') == 0)
                     && (away || same(text, "PITCH 0 ST")) && (!away || text[6] == (away > 0 ? '+' : '-'));
        }
        check("all 6145 pitches: a line that fits, hundredths below a whole semitone and none on one, a sign off the middle", lines);
        h.selected = 1;                         /* a REED: no loop (Kevin, 2026-12-15) */
        h.style = STYLE_REED;
        h.knob[PLAY_STYLE] = STYLE_REED;
        h.layer = 1;
        h.touched = PANEL_ENC_VALUES;
        view_reset();
        view_show(&h);
        check("a REED: the squares of white keys 1, 2 and 8 to 10 alone, none for a loop", squares_are(0x03u | PANEL_PLAY_FIXED, 1) && as_if_drawn_again(&h));
        save(directory, "9m2_play_reed_no_howl");
        h.style = STYLE_GROWL;
        h.knob[PLAY_STYLE] = STYLE_GROWL;
        h.selected = 3;
        h.layer = (uint8_t)panel_play_loop_layer(0);
        h.howl[DRONE_HOWL_MIX] = 100;
        h.howl[DRONE_HOWL_PITCH] = 36;
        h.howl[DRONE_HOWL_FEEDBACK] = 110;
        h.touched = PANEL_ENC_VALUES;
        view_reset();
        view_show(&h);
        view_play_value_text(text, &h, panel_play_knob(h.touched, h.layer, 0));
        check("MIX up with a howl: its percent, on the whole width of the line", same(text, "MIX 79%") && pixels_of(VIEW_WHITE, 8, 174, 224, 14) > 60 && as_if_drawn_again(&h));
        save(directory, "9p0_play_howl_mix");
        h.howl_full = 1;
        watch();
        view_show(&h);
        view_play_value_text(text, &h, panel_play_knob(h.touched, h.layer, 0));
        check("the two howls other voices': the MIX line says so, and is drawn again", same(text, "MIX FULL: 2 LOOPS") && draws > 0 && font_text_width(text, 2) <= 224u
              && pixels_of(VIEW_WHITE, 8 + 130, 174, 224 - 130, 14) > 20 && as_if_drawn_again(&h));
        save(directory, "9p1_play_howl_full");
        h.howl[DRONE_HOWL_MIX] = 0;
        view_show(&h);
        view_play_value_text(text, &h, panel_play_knob(h.touched, h.layer, 0));
        check("MIX at 0: OFF, whatever the others have", same(text, "MIX OFF") && as_if_drawn_again(&h));
        h.howl[DRONE_HOWL_MIX] = 100;
        h.howl_full = 0;
        h.touched = PANEL_ENC_VALUES + 1;
        view_show(&h);
        view_play_value_text(text, &h, panel_play_knob(h.touched, h.layer, 0));
        check("PITCH turned last: its line, and its dial at its place of 48", same(text, "PITCH +12 ST") && near(knob_line(1), 36 * VIEW_DIAL_STEPS / 48) && as_if_drawn_again(&h));
        h.howl_fine = 64;                       /* a half semitone more: the line is drawn again with hundredths, and the dial's line is half a semitone further */
        watch();
        view_show(&h);
        view_play_value_text(text, &h, panel_play_knob(h.touched, h.layer, 0));
        check("PITCH's fine turned alone: the line says it in hundredths and is drawn again, the dial's line a 1/128 semitone at a time",
              same(text, "PITCH +12.50 ST") && draws > 0 && near(knob_line(1), (36 * 128 + 64) * VIEW_DIAL_STEPS / 6144) && knob_line(1) > (int)(36 * VIEW_DIAL_STEPS / 48) && as_if_drawn_again(&h));
        h.howl_fine = 0;
        view_show(&h);
        h.layer = (uint8_t)(panel_play_loop_layer(0) + 1);
        h.howl[DRONE_HOWL_FOLD] = 64;
        h.touched = PANEL_ENC_VALUES + 2;
        view_show(&h);
        view_play_value_text(text, &h, panel_play_knob(h.touched, h.layer, 0));
        check("the seventh layer, FOLD turned last; KNOB4 empty", same(text, "FOLD X5.0") && knob_line(3) == -1 && as_if_drawn_again(&h));
        save(directory, "9p2_play_howl_fold");
        view_reset();
    }
    {   /* the ENV page and the VCA, the mock-up's five frames (local/env_mockups.png): ENV 3, synced at 120 BPM, its layers 1, 2 and 4; OP2, a REED, white key 7 with the VCA; the same
         * with the ENV key held, ENV 3's amount +38 onto the VCA */
        static const char *const dial_word[PANEL_ENV_NSET][4] = { { "ATK", "DCY", "SUS", "REL" }, { "ACRV", "DCRV", "RCRV", "" }, { "TRGR", "THRS", "SLP", "GATE" } };
        static const struct { uint8_t param, value; const char *text; } env_line[] = {
            { DRONE_ENV_ATTACK, 34, "ATTACK 12 MS" }, { DRONE_ENV_ATTACK, 0, "ATTACK 1 MS" }, { DRONE_ENV_ATTACK, 127, "ATTACK 10 S" }, { DRONE_ENV_DECAY, 73, "DECAY 0.2 S" },
            { DRONE_ENV_SUSTAIN, 60, "SUSTAIN 60%" }, { DRONE_ENV_RELEASE, 79, "RELEASE 0.3 S" }, { DRONE_ENV_ATTACK_CURVE, 64, "ATK CURVE LIN" },
            { DRONE_ENV_ATTACK_CURVE, 127, "ATK CURVE EXP 100%" }, { DRONE_ENV_DECAY_CURVE, 96, "DCY CURVE EXP 51%" }, { DRONE_ENV_RELEASE_CURVE, 44, "REL CURVE LOG 31%" },
            { DRONE_ENV_TRIGGER, DRONE_TRIG_SEQ + 3, "TRIGGER SEQ 4" }, { DRONE_ENV_TRIGGER, DRONE_TRIG_LFO + 2, "TRIGGER LFO 3" }, { DRONE_ENV_TRIGGER, DRONE_TRIG_KICK, "TRIGGER KICK" },
            { DRONE_ENV_TRIGGER, DRONE_TRIG_OFF, "TRIGGER OFF" }, { DRONE_ENV_THRESH, 140, "THRESH +40%" }, { DRONE_ENV_THRESH, 0, "THRESH -100%" },
            { DRONE_ENV_SLOPE, DRONE_SLOPE_RISE, "SLOPE RISE" }, { DRONE_ENV_SLOPE, DRONE_SLOPE_FALL, "SLOPE FALL" }, { DRONE_ENV_GATE, DRONE_GATE_OPEN, "GATE OPEN" },
            { DRONE_ENV_GATE, DRONE_GATE_TRIG, "GATE TRIG" },
        };
        static drone_controls_t c;
        drone_env_view_t engine_view;
        view_model_t e = plain(), was;
        uint32_t k, n, p, set, ok = 1, words = 1, fits = 1, squares = 1;
        memset(&c, 0, sizeof c);
        memset(&engine_view, 0, sizeof engine_view);
        for (k = 0; k < DRONE_ENVS; k++)
            for (p = 0; p < DRONE_ENV_NPARAM; p++)
                c.env[k][p] = engine_view.value[k][p] = (uint8_t)drone_env_start(k, p);
        cable(c.env_mod[2][DRONE_ENV_TRIGGER], KNOB_FROM_LFO + 4, 30);
        c.tempo = 120;
        engine_view.level[2] = 20000;
        engine_view.since[2] = 900;
        engine_view.level[4] = 32767;
        e.page = PANEL_ENV;
        e.tempo = 120;
        e.env_used = 1u << 2 | 1u << 8;
        e.touched = DRONE_ENV_ATTACK;
        view_env_take(&e, &c, &engine_view, 2, PANEL_ENV_ADSR);
        view_reset();
        view_show(&e);
        check("the ENV page: ENV 3 in yellow at the top, SEQ 3 (its TRIGGER) and 120 BPM at the right, no voice's box", pixels_of(VIEW_YELLOW, 8, 4, 60, 18) > 40 && pixels_of(VIEW_WHITE, 8, 4, 40, 18) == 0
              && pixels_of(VIEW_WHITE, 190, 4, 42, 8) > 10 && pixels_of(VIEW_LILAC, 180, 13, 52, 8) > 10 && !outside);
        view_env_value_text(text, &e);
        check("its value line: ATTACK 12 MS", same(text, "ATTACK 12 MS") && pixels_of(VIEW_WHITE, 8, VIEW_BANK_VALUE_Y, 224, 14) > 100);
        check("its shape: white lines in the picture, the yellow mark where it is", pixels_of(VIEW_WHITE, 8, VIEW_BANK_Y, 224, 64) > 300 && pixels_of(VIEW_YELLOW, 8, VIEW_BANK_Y, 224, 64) > 64);
        check("the twelve envelopes' row at the bottom, ENV 3 in the yellow frame, its bar up", pixels_of(VIEW_YELLOW, 8 + 2 * VIEW_ROW_STEP - 1, VIEW_BANK_ROW_Y, VIEW_ROW_STEP, VIEW_ROW_H) > 40
              && pixels_of(VIEW_YELLOW, 8 + 3 * VIEW_ROW_STEP - 1, VIEW_BANK_ROW_Y, VIEW_ROW_STEP, VIEW_ROW_H) == 0);
        save(directory, "9r0_env_layer1");
        for (set = 0; set < PANEL_ENV_NSET; set++) {        /* each layer: its words under the dials, its square yellow */
            view_env_take(&e, &c, &engine_view, 2, set);
            e.touched = (uint8_t)panel_env_cable(set, 2);
            view_show(&e);
            for (n = 0; n < 4u; n++) {      /* with a SEQ as the TRIGGER, THRESH and SLOPE do nothing: their words are dim, turned or not */
                uint16_t ink = set == PANEL_ENV_TRIG && (n == 1u || n == 2u) ? VIEW_DIM : n == 2u ? VIEW_WHITE : VIEW_LILAC;
                words &= panel_env_cable(set, n) < DRONE_ENV_NPARAM ? same(label_of(view_env_param_name[panel_env_cable(set, n)]), dial_word[set][n])
                                                                      && pixels_of(ink, VIEW_DIAL_X(n) - 26, 150, 52, 14) == (int)tall_pixels(dial_word[set][n])
                                                                    : !dial_word[set][n][0] && pixels_of(VIEW_LILAC, VIEW_DIAL_X(n) - 26, 150, 52, 14) == 0;
            }
            for (k = 0; k < VIEW_LAYER_BIG; k++)
                squares &= pixels_of(k == set ? VIEW_YELLOW : VIEW_LILAC, 4, 117 + 8 * (int)k, 5, 5) == (k == set ? 25 : k < PANEL_ENV_NSET ? 16 : 0);
            ok &= as_if_drawn_again(&e);
            if (set == PANEL_ENV_TRIG) {
                view_env_value_text(text, &e);
                check("the third layer, SLOPE turned last: SLOPE RISE", same(text, "SLOPE RISE"));
                save(directory, "9r1_env_layer3_trig");
            }
        }
        check("the ENV page's three layers: ATK DCY SUS REL, ACRV DCRV RCRV, TRGR THRS SLP GATE, the layer's square yellow; drawn bit by bit as all at once", words && squares && ok);
        for (k = 0; k < sizeof env_line / sizeof env_line[0]; k++) {
            was = e;
            was.env_knob[env_line[k].param] = env_line[k].value;
            was.touched = env_line[k].param;
            view_env_value_text(text, &was);
            fits &= same(text, env_line[k].text) && font_text_width(text, 2) <= 224u;
        }
        check("the ENV page's lines: the times in MS and S, SUSTAIN in %, a CURVE LIN or EXP / LOG and its share, a switch its name; each fits its line", fits);
        e.env_set = PANEL_ENV_TRIG;
        e.lfo_held = 1;                         /* the LFO key held: LFO 5's amount onto TRIGGER, the path at the top, the LFOs' row */
        e.bank_source = 4;
        e.amount_touched = PANEL_ENC_VALUES;
        view_env_take(&e, &c, &engine_view, 2, PANEL_ENV_TRIG);
        view_show(&e);
        view_env_value_text(text, &e);
        check("the LFO key held on the ENV page: LFO 5 > ENV 3 at the top, TRIGGER +30, the row of the twelve LFOs with LFO 5 in turquoise", same(text, "TRIGGER +30")
              && pixels_of(VIEW_TURQUOISE, 8, 4, 60, 18) > 30 && pixels_of(VIEW_TURQUOISE, 8 + 4 * VIEW_ROW_STEP - 1, VIEW_BANK_ROW_Y, VIEW_ROW_STEP, VIEW_ROW_H) > 40 && as_if_drawn_again(&e));
        save(directory, "9r3_env_lfo_held");
        e.lfo_held = 0;
        engine_view.since[2] = 2000000;         /* long past its release: the mark at the end, at 0 */
        engine_view.level[2] = 0;
        view_env_take(&e, &c, &engine_view, 2, PANEL_ENV_ADSR);
        view_show(&e);
        check("an envelope at rest: drawn bit by bit as all at once", as_if_drawn_again(&e));
        view_reset();

        e = plain();                            /* the play page, OP2 a REED, white key 7: the VCA at 100 % */
        e.page = PANEL_PLAY;
        e.selected = 1;
        e.style = STYLE_REED;
        e.knob[PLAY_STYLE] = STYLE_REED;
        e.mixer[1][MIXER_LEVEL] = DRONE_FADER_UNITY;
        e.layer = PANEL_PLAY_VCA_LAYER;
        e.touched = PANEL_ENC_VALUES + 3;
        for (k = 0; k < DRONE_HOWL_NPARAM; k++)
            e.howl[k] = drone_howl_spec[k].start;
        view_env_take(&e, &c, &engine_view, 2, PANEL_ENV_ADSR);
        view_show(&e);
        view_play_value_text(text, &e, panel_play_knob(e.touched, e.layer, 0));
        check("the play page, white key 10: VCA under KNOB4, its dial at its top, VCA 100%", same(text, "VCA 100%") && near(knob_line(3), VIEW_DIAL_STEPS)
              && pixels_of(VIEW_WHITE, VIEW_DIAL_X(3) - 26, 150, 52, 14) == (int)tall_pixels("VCA") && font_text_width(text, 2) <= VIEW_DIAL_VALUE_W && as_if_drawn_again(&e));
        save(directory, "9t0_play_vca");
        e.vca_less = 62;
        view_show(&e);
        view_play_value_text(text, &e, panel_play_knob(e.touched, e.layer, 0));
        check("the VCA at 38 %: VCA 38%, its dial there", same(text, "VCA 38%") && near(knob_line(3), 38 * VIEW_DIAL_STEPS / 100) && as_if_drawn_again(&e));
        e.vca_less = 50;                        /* at 50 %: the envelope's range, up to 88 %, shows */
        cable(e.vca_mod, KNOB_FROM_ENV + 2, 38);
        cable(e.vca_mod, KNOB_FROM_ENV + 8, -25);
        e.env_used = 1u << 2 | 1u << 8;
        e.env_held = 1;                         /* the ENV key held: ENV 3's amount, +38 */
        e.amount_touched = PANEL_ENC_VALUES + 3;
        view_show(&e);
        view_amount_line_text(text, &e);
        check("the ENV key held: ENV 3 in turquoise at the top, VCA +38, the VCA's dial in turquoise, the twelve envelopes' row with ENV 3 in turquoise",
              same(text, "VCA +38") && font_text_width(text, 2) <= VIEW_DIAL_VALUE_W && pixels_of(VIEW_TURQUOISE, 56, 4, 60, 18) > 30
              && pixels_of(VIEW_TURQUOISE, VIEW_DIAL_X(3) - 25, VIEW_DIAL_Y - 25, 51, 51) > 20
              && pixels_of(VIEW_TURQUOISE, 8 + 2 * VIEW_ROW_STEP - 1, VIEW_LINKS_Y, VIEW_ROW_STEP, VIEW_ROW_H) > 40 && as_if_drawn_again(&e));
        check("and the VCA's marks: the envelopes with an amount (ENV 3 turquoise, ENV 9 lilac)", pixels_of(VIEW_TURQUOISE, VIEW_DIAL_X(3) - 23 + 8, VIEW_MARKS_Y - 5, 3, 5) == 15
              && pixels_of(VIEW_LILAC, VIEW_DIAL_X(3) - 23 + 32, VIEW_MARKS_Y - 5, 3, 5) == 15);
        save(directory, "9t1_play_vca_env_held");
        e.env_held = 0;
        e.lfo_held = 1;                         /* the LFO key held: LFO 1's amount onto the VCA */
        cable(e.vca_mod, KNOB_FROM_LFO + 0, -40);
        e.bank_lfo = 0;
        view_show(&e);
        view_amount_line_text(text, &e);
        check("the LFO key held on the VCA: VCA -40, the LFOs' row", same(text, "VCA -40") && as_if_drawn_again(&e));
        view_reset();
    }
    /* ---- the first disruptor: the noise ---- */
    view_noise_rate_text(text, 127);
    check("the noise's RATE at the top: every frame", same(text, "44K"));
    view_noise_rate_text(text, 127 - 64);
    check("eight octaves down: 172 Hz", same(text, "172 HZ"));
    view_noise_rate_text(text, 0);
    check("at the bottom: less than one a second, in tenths", same(text, "0.7 HZ"));
    m = plain();
    m.page = PANEL_NOISE;
    m.selected = 1;
    m.voices_heard = 1u << 0 | 1u << 2;
    m.touched = PANEL_ENC_VALUES + 3u;
    for (i = 0; i < DRONE_DISRUPTORS * DRONE_DIS_NPARAM; i++)
        m.dis[i / DRONE_DIS_NPARAM][i % DRONE_DIS_NPARAM] = drone_dis_spec[i / DRONE_DIS_NPARAM][i % DRONE_DIS_NPARAM].start;
    view_reset();
    view_show(&m);
    check("the noise's page: DS1 in the voice's place, NOISE, and OFF in lilac while no voice takes any",
          pixels_of(VIEW_WHITE, 8, 4, 40, 18) > 300 && pixels_of(VIEW_WHITE, 56, 4, 60, 18) > 60 && pixels_of(VIEW_LILAC, 190, 4, 42, 18) > 40
          && pixels_of(VIEW_VIOLET, 0, 0, 240, 24) == 0);
    check("the noise has a picture, lilac while it is off", pixels_of(VIEW_LILAC, 8, 30, 224, 62) > 300 && pixels_of(VIEW_YELLOW, 8, 30, 224, 62) == 0);
    check("RATE and BITS at the top: their lines at the end; DUST and the amount at 0: at the start; no LFO: no arc",
          near(knob_line(0), 192) && near(knob_line(1), 192) && near(knob_line(2), 0) && near(knob_line(3), 0)
          && no_arc(0) && no_arc(1) && no_arc(2) && no_arc(3));
    check("no amount: a faint line over each voice's box, no bar and no arrow", pixels_of(VIEW_FAINT, 8, 190, 224, 22) == (int)DRONE_VOICES * (BOX_W - 16) * 5
          && pixels_of(VIEW_YELLOW, 0, 190, 240, 22) == 0 && pixels_of(VIEW_LILAC, 0, 190, 240, 22) == 0);
    check("the amount's name and value below, large, and where the voice takes it at the right",
          pixels_of(VIEW_WHITE, 8, 174, 136, 14) > 100 && pixels_of(VIEW_LILAC, 148, 174, 84, 14) > 60);
    save(directory, "12_noise_off");
    watch();
    view_show(&m);
    check("the noise's page, nothing changed: nothing is drawn", draws == 0);
    m.dis_send[DRONE_DIS_NOISE][1] = 46;
    view_show(&m);
    check("an amount into a voice that is off: still OFF, but its bar and its arrow are there, in yellow: it is the selected one",
          pixels_of(VIEW_VIOLET, 0, 0, 240, 24) == 0 && pixels_of(VIEW_YELLOW, BOX_X(1), 190, BOX_W, 22) > 80 && near(knob_line(3), 70));
    m.voices_heard |= 1u << 1;
    view_show(&m);
    check("that voice on: ON in violet, and the picture in yellow", pixels_of(VIEW_VIOLET, 190, 4, 42, 18) > 30
          && pixels_of(VIEW_YELLOW, 8, 30, 224, 62) > 300 && pixels_of(VIEW_LILAC, 8, 31, 224, 60) == 0);
    save(directory, "12_noise_soft");
    low_edge = pixels_of(VIEW_YELLOW, 8, 30, 224, 62);
    m.dis[DRONE_DIS_NOISE][DRONE_NOISE_RATE] = 70;
    m.dis[DRONE_DIS_NOISE][DRONE_NOISE_BITS] = 1;
    m.dis[DRONE_DIS_NOISE][DRONE_NOISE_DUST] = 70;
    m.dis_send[DRONE_DIS_NOISE][0] = 30;
    m.dis_send[DRONE_DIS_NOISE][2] = 110;
    m.dis_to[DRONE_DIS_NOISE][1] = DRONE_TO_PITCH;
    m.touched = PANEL_ENC_VALUES + 1u;
    watch();
    view_show(&m);
    check("a slow RATE: the picture has long steps, so less ink", pixels_of(VIEW_YELLOW, 8, 30, 224, 62) < low_edge / 2);
    check("the other voices' amounts: bars and arrows in lilac, longer for more", pixels_of(VIEW_LILAC, BOX_X(2), 196, BOX_W - 16, 5) > 2 * pixels_of(VIEW_LILAC, BOX_X(0), 196, BOX_W - 16, 5)
          && pixels_of(VIEW_LILAC, BOX_X(0), 196, BOX_W - 16, 5) > 0);
    check("the voices' boxes and the top line are not drawn again", top_drawn >= 30 && bottom_drawn <= 212);
    save(directory, "12_noise_gritty");
    m.page = PANEL_PLAY;
    view_show(&m);
    check("the FX key again: the play page, no bar left over the voices", pixels_of(VIEW_FAINT, 8, 196, 56, 5) == 0 && pixels_of(VIEW_VIOLET, 0, 0, 240, 24) == 0);
    m.page = PANEL_NOISE;
    view_show(&m);
    check("and the noise again", pixels_of(VIEW_VIOLET, 190, 4, 42, 18) > 30 && pixels_of(VIEW_FAINT, 8, 196, 56, 5) > 0);
    /* ---- the second and the third disruptor: the pulse and the sine ---- */
    view_dis_text(text, DRONE_DIS_CHOP, DRONE_CHOP_RATE, 0);
    check("the pulse's RATE at the bottom: one in four seconds", same(text, "0.3 HZ"));
    view_dis_text(text, DRONE_DIS_CHOP, DRONE_CHOP_RATE, 60);
    check("at 60: 8 a second", same(text, "8.2 HZ"));
    view_dis_text(text, DRONE_DIS_CHOP, DRONE_CHOP_RATE, 127);
    check("at the top: a buzz", same(text, "392 HZ"));
    view_dis_text(text, DRONE_DIS_CHOP, DRONE_CHOP_WIDTH, 63);
    check("its WIDTH in percent of the cycle", same(text, "50%"));
    view_dis_text(text, DRONE_DIS_CHOP, DRONE_CHOP_WIDTH, 127);
    check("all open: 100%", same(text, "100%"));
    view_dis_text(text, DRONE_DIS_RING, DRONE_RING_FREQ, 57);
    check("the sine's FREQ at its start: 220 Hz", same(text, "220 HZ"));
    view_dis_text(text, DRONE_DIS_RING, DRONE_RING_FREQ, 0);
    check("at the bottom: tenths", same(text, "8.2 HZ"));
    view_dis_text(text, DRONE_DIS_NOISE, DRONE_NOISE_BITS, 11);
    check("the noise's BITS count from 1", same(text, "12"));
    {   /* what a knob sets, in its unit: not its place (V0.40) */
        static const struct { uint8_t dis, param, value; const char *text; } dis_line[] = {
            { DRONE_DIS_NOISE, DRONE_NOISE_DUST, 0, "0%" }, { DRONE_DIS_NOISE, DRONE_NOISE_DUST, 64, "50%" }, { DRONE_DIS_NOISE, DRONE_NOISE_DUST, 127, "99%" },
            { DRONE_DIS_CHOP, DRONE_CHOP_SKIP, 0, "0%" }, { DRONE_DIS_CHOP, DRONE_CHOP_SKIP, 32, "25%" }, { DRONE_DIS_CHOP, DRONE_CHOP_SKIP, 127, "99%" },
            { DRONE_DIS_RING, DRONE_RING_FOLD, 0, "X1.0" }, { DRONE_DIS_RING, DRONE_RING_FOLD, 43, "X2.0" }, { DRONE_DIS_RING, DRONE_RING_FOLD, 127, "X4.0" },
            { DRONE_DIS_RING, DRONE_RING_DRIFT, 0, "0 ST" }, { DRONE_DIS_RING, DRONE_RING_DRIFT, 64, "6 ST" }, { DRONE_DIS_RING, DRONE_RING_DRIFT, 127, "12 ST" },
        };
        uint32_t k, p, ok = 1;
        view_model_t tone = plain();
        tone.style = STYLE_REED;                /* a FLOOR has no TONE and no SPEED */
        for (k = 0; k < sizeof dis_line / sizeof dis_line[0]; k++) {
            view_dis_text(text, dis_line[k].dis, dis_line[k].param, dis_line[k].value);
            if (!same(text, dis_line[k].text))
                printf("  got \"%s\" for dis %u param %u value %u, want \"%s\"\n", text, dis_line[k].dis, dis_line[k].param, dis_line[k].value, dis_line[k].text);
            ok &= same(text, dis_line[k].text);
        }
        check("the disruptors' DUST and SKIP in percent, FOLD as a factor, DRIFT in semitones each way", ok);
        ok = 1;
        for (k = 0; k < 128; k++) {             /* the ring's FOLD makes the sine (128 + 3 FOLD) / 128 times higher */
            view_dis_text(text, DRONE_DIS_RING, DRONE_RING_FOLD, k);
            ok &= fabs(atof(text + 1) - (128.0 + 3.0 * k) / 128.0) <= 0.051;
            view_dis_text(text, DRONE_DIS_RING, DRONE_RING_DRIFT, k);
            ok &= abs(atoi(text) - (int)floor(k * 12.0 / 127.0 + 0.5)) == 0;
        }
        check("FOLD and DRIFT at every place: within a tenth of what the engine does", ok);
        /* the mixer's sends: the gain the engine gives them is the place / 128 (a linear glide), in dB below the top */
        ok = 1;
        for (k = 1; k < 128; k++) {
            view_gain_text(text, k);
            p = (uint32_t)abs((int)(strtol(text, 0, 10) + floor(20.0 * log10(127.0 / k) + 0.5)));
            if (p > 1u)
                printf("  gain %u: \"%s\"\n", k, text);
            ok &= p <= 1u && font_text_width(text, 2) <= 56u;
        }
        check("a linear gain in dB below its top, at every place, within 1 dB", ok);
        view_gain_text(text, 127);
        check("the gain at its top: 0", same(text, "0"));
        view_gain_text(text, 64);
        check("half of it: -6", same(text, "-6"));
        view_gain_text(text, 0);
        check("none: OFF", same(text, "OFF"));
        view_percent_text(text, 127, 127);
        check("all of it: 100%", same(text, "100%"));
        view_percent_text(text, 64, 127);
        check("the middle knob: 50%", same(text, "50%"));
        m = plain();
        m.page = PANEL_MIXER;
        m.selected = 0;
        m.channel = 1;
        m.mixer[0][MIXER_SEND_DELAY] = 127;
        m.mixer[0][MIXER_SEND_REVERB] = 64;     /* changed on purpose (T-032 part 1): the starts were 32 and 96, -12 dB on the straight gain and the fader; on the SQUARE curve both are 64 */
        m.mixer[0][MIXER_LEVEL] = 64;
        view_mixer_text(text, &m, 0, MIXER_SEND_DELAY);
        check("SEND 1 at the top: 0", same(text, "0"));
        view_mixer_text(text, &m, 0, MIXER_SEND_REVERB);
        check("SEND 2 at its start: 12 dB down", same(text, "-12"));
        m.mixer[0][MIXER_SEND_REVERB] = 0;
        view_mixer_text(text, &m, 0, MIXER_SEND_REVERB);
        check("a send at nothing: OFF", same(text, "OFF") && font_text_width(text, 2) <= 56u);
        view_mixer_text(text, &m, 0, MIXER_LEVEL);
        check("the mixer's LEVEL is as it was: -12", same(text, "-12"));
        /* the end of the chain: each line at its longest fits the 104 pixels */
        m = plain();
        for (k = 0; k < 2; k++) {               /* the lowest places, then the highest */
            uint32_t v = k ? 127u : 0u;
            char lines[4][16];
            for (p = 0; p < DRONE_DELAY_NPARAM; p++)
                m.delay[p] = (uint8_t)(p == DRONE_DELAY_TIME ? 255u : v);
            for (p = 0; p < DRONE_REVERB_NPARAM; p++)
                m.reverb[p] = (uint8_t)v;
            view_eoc_texts(lines, &m, VIEW_EOC_DELAY);
            ok = font_text_width(lines[0], 2) <= 104u && font_text_width(lines[1], 2) <= 104u && font_text_width(lines[2], 2) <= 104u
                 && font_text_width(lines[3], 2) <= 104u;
            check("the delay's four lines fit their cell", ok);
            if (k)
                check("the delay at the top: the repeats a little over all, the tone open, the level 0", same(lines[1], "RPT 102%") && same(lines[2], "LP OPEN")
                      && same(lines[3], "LVL 0"));
            else
                check("the delay at the bottom: no repeats, the tone's lowest cut, no level", same(lines[1], "RPT 0%") && same(lines[2], "LP 938") && same(lines[3], "LVL OFF"));
            view_eoc_texts(lines, &m, VIEW_EOC_REVERB);
            ok = font_text_width(lines[1], 2) <= 104u && font_text_width(lines[2], 2) <= 104u && font_text_width(lines[3], 2) <= 104u;
            check("the reverb's lines fit their cell", ok);
            if (k)
                check("the reverb at the top: the tone open, the return 0", same(lines[2], "LP OPEN") && same(lines[3], "RET 0"));
            else
                check("the reverb at the bottom: the lowest cut, no return", same(lines[2], "LP 938") && same(lines[3], "RET OFF"));
        }
        for (k = 0; k < 127; k++) {             /* the one-pole low-pass of drone_delay and drone_reverb: a of 256 a frame at 44118 Hz */
            double a = (32.0 + floor(k * 224.0 / 127.0)) / 256.0;
            if (fabs((double)view_tone_hz[k] - -log(1.0 - a) * 44118.0 / (2.0 * 3.14159265358979))> 0.51) {
                printf("FAIL: the tone table at %u\n", k);
                failed = 1;
            }
        }
        view_tone_text(text, 127);
        check("the tone filter all open: OPEN", same(text, "OPEN"));
        view_tone_text(text, 100);
        check("a tone's cut in hertz, as the band's: 11K", same(text, "11K") && font_text_width("LP 34K", 2) <= 104u);
        /* the play page: TONE and GRIT move more than one thing, so they are percents */
        tone.knob[PLAY_TONE] = 64;
        tone.knob[PLAY_GRIT] = 127;
        tone.knob[PLAY_SPEED] = 64;
        view_play_value_text(text, &tone, PLAY_TONE);
        check("TONE in the middle: 50%", same(text, "TONE 50%"));
        view_play_value_text(text, &tone, PLAY_GRIT);
        check("GRIT at the top: 100%", same(text, "GRIT 100%"));
        view_play_value_text(text, &tone, PLAY_SPEED);
        check("SPEED in the middle: the style's own speed, X1.0", same(text, "SPEED X1.0"));
        ok = 1;
        for (k = 0; k < 128; k++) {             /* each LFO's speed moves (SPEED - 64) * 24 / 64 steps, 12 steps an octave (style_patch) */
            double factor = pow(2.0, (double)(((int)k - 64) * 24 / 64) / 12.0);
            view_speed_text(text, k);
            if (fabs(atof(text + 1) - factor) > 0.051 || text[0] != 'X')
                ok = 0;
            ok &= font_text_width("SPEED ", 2) + font_text_width(text, 2) <= 120u;
        }
        check("SPEED at every place: the factor of the style's LFO speed, within a tenth", ok);
        view_speed_text(text, 0);
        check("SPEED all down: four times slower, X0.3", same(text, "X0.3"));
        view_speed_text(text, 127);
        check("SPEED all up: X3.8", same(text, "X3.8"));
        for (k = 0; k < 2; k++) {
            tone.knob[PLAY_SPEED] = (uint8_t)(k ? 127 : 0);
            tone.knob[PLAY_GRIT] = (uint8_t)(k ? 127 : 0);
            view_play_value_text(text, &tone, PLAY_SPEED);
            ok = font_text_width(text, 2) <= 120u;
            view_play_value_text(text, &tone, PLAY_GRIT);
            ok &= font_text_width(text, 2) <= 120u;
            check("the play page's longest lines fit its 120 pixels", ok);
        }
        m = plain();
        m.page = PANEL_NOISE;
        m.selected = 2;
        m.dis_send[DRONE_DIS_NOISE][2] = 127;
        view_dis_line_text(text, &m, DRONE_DIS_NOISE, DRONE_DIS_NPARAM, "TO OP3");
        check("a voice's amount of a disruptor: a percent, and its longest line fits", same(text, "TO OP3 100%") && font_text_width(text, 2) <= 136u);
        m.dis[DRONE_DIS_RING][DRONE_RING_DRIFT] = 127;
        view_dis_line_text(text, &m, DRONE_DIS_RING, DRONE_RING_DRIFT, "TO OP3");
        check("DRIFT's line fits too", same(text, "DRIFT 12 ST") && font_text_width(text, 2) <= 136u);
    }
    m = plain();
    m.page = PANEL_CHOP;
    m.selected = 1;
    m.voices_heard = 7;
    m.touched = PANEL_ENC_VALUES;
    for (i = 0; i < DRONE_DISRUPTORS * DRONE_DIS_NPARAM; i++)
        m.dis[i / DRONE_DIS_NPARAM][i % DRONE_DIS_NPARAM] = drone_dis_spec[i / DRONE_DIS_NPARAM][i % DRONE_DIS_NPARAM].start;
    m.dis_send[DRONE_DIS_NOISE][0] = 80;        /* another disruptor's amount: not this page's */
    m.dis_send[DRONE_DIS_CHOP][1] = 90;
    view_reset();
    view_show(&m);
    check("the pulse's page: DS2, CHOP, ON; only its own amounts over the voices' boxes", pixels_of(VIEW_WHITE, 8, 4, 40, 18) > 300
          && pixels_of(VIEW_VIOLET, 190, 4, 42, 18) > 30 && pixels_of(VIEW_YELLOW, BOX_X(1), 190, BOX_W, 22) > 80 && pixels_of(VIEW_LILAC, 0, 190, 240, 22) == 0);
    check("its picture: pulses, open half of the time: the top line and the bottom line have as much ink",
          pixels_of(VIEW_YELLOW, 16, 38, 208, 2) > 60 && abs(pixels_of(VIEW_YELLOW, 16, 38, 208, 2) - pixels_of(VIEW_YELLOW, 16, 82, 208, 2)) < 40
          && pixels_of(VIEW_DIM, 16, 45, 208, 10) == 0);
    save(directory, "13_chop");
    m.dis[DRONE_DIS_CHOP][DRONE_CHOP_RATE] = 112;
    m.dis[DRONE_DIS_CHOP][DRONE_CHOP_WIDTH] = 30;
    m.dis[DRONE_DIS_CHOP][DRONE_CHOP_SKIP] = 50;
    m.dis_to[DRONE_DIS_CHOP][1] = DRONE_TO_CUTOFF;
    m.touched = PANEL_ENC_VALUES + 2u;
    view_show(&m);
    check("SKIP: the pulses left out are dim outlines", pixels_of(VIEW_DIM, 16, 45, 208, 10) > 20 && pixels_of(VIEW_YELLOW, 16, 45, 208, 10) > 20);
    save(directory, "13_chop_skips");
    m.page = PANEL_RING;
    m.touched = PANEL_ENC_VALUES;
    watch();
    view_show(&m);
    check("the FX key: the sine's page, all of it drawn again but the voices' boxes; no voice takes any: OFF, the picture lilac",
          top_drawn <= 6 && bottom_drawn <= 212 && pixels_of(VIEW_VIOLET, 0, 0, 240, 24) == 0 && pixels_of(VIEW_LILAC, 8, 31, 224, 60) > 300
          && pixels_of(VIEW_YELLOW, 8, 30, 224, 62) == 0 && pixels_of(VIEW_YELLOW, 0, 190, 240, 22) == 0);
    m.dis_send[DRONE_DIS_RING][2] = 100;
    m.selected = 2;
    view_show(&m);
    low_edge = pixels_of(VIEW_YELLOW, 8, 31, 224, 60);
    check("an amount: ON, the sine in yellow", pixels_of(VIEW_VIOLET, 190, 4, 42, 18) > 30 && low_edge > 300);
    save(directory, "14_ring");
    m.dis[DRONE_DIS_RING][DRONE_RING_FREQ] = 70;
    m.dis[DRONE_DIS_RING][DRONE_RING_FOLD] = 96;
    m.dis[DRONE_DIS_RING][DRONE_RING_DRIFT] = 90;
    m.dis_to[DRONE_DIS_RING][2] = DRONE_TO_PITCH;
    m.touched = PANEL_ENC_VALUES + 1u;
    view_show(&m);
    check("FOLD: the sine goes up and down more, so more ink", pixels_of(VIEW_YELLOW, 8, 31, 224, 60) > low_edge * 3 / 2);
    save(directory, "14_ring_folded");
    outside = 0;
    r = 11;
    for (i = 0; i < 3000; i++) {                /* any values on the noise's page: nothing outside the screen */
        uint32_t p;
        r = r * 1664525u + 1013904223u;
        m.selected = (uint8_t)(r >> 3 & 3u);
        m.voices_heard = (uint8_t)(r >> 5);
        m.touched = (uint8_t)(r >> 9 & 7u);
        m.page = (uint8_t)(PANEL_NOISE + i % DRONE_DISRUPTORS);
        for (p = 0; p < DRONE_DISRUPTORS * DRONE_DIS_NPARAM; p++)
            m.dis[p / DRONE_DIS_NPARAM][p % DRONE_DIS_NPARAM] = (uint8_t)(r >> (p + 8));
        for (p = 0; p < DRONE_DISRUPTORS * DRONE_VOICES; p++) {
            m.dis_send[p / DRONE_VOICES][p % DRONE_VOICES] = (uint8_t)(r >> (p + 12));
            m.dis_to[p / DRONE_VOICES][p % DRONE_VOICES] = (uint8_t)(r >> (p + 17));
        }
        view_show(&m);
    }
    check("the noise's page with any values: nothing drawn outside the screen", !outside);

    /* ---- the bank's page (V0.32; its sets, pattern and loop V0.33) ---- */
    {
        uint32_t frames = engine_cycle_frames(40), fast = engine_cycle_frames(127);
        check("a free bank LFO's cycle, as the engine runs it: 6 s at 40, 1/24 s at 127",
              frames / 100u == view_bank_cycle_frames(40) / 100u && fast * 100u / view_bank_cycle_frames(127) >= 99u
              && fast * 100u / view_bank_cycle_frames(127) <= 101u);
    }
    view_bank_rate_text(text, 40);
    check("RATE 40: seconds a cycle, one decimal", same(text, "6.2 S"));
    view_bank_rate_text(text, 0);
    check("RATE 0: the slowest", same(text, "62.6 S"));
    view_bank_rate_text(text, 127);
    check("RATE 127: cycles a second", same(text, "24.5 HZ"));
    view_bank_rate_text(text, 72);
    check("from a second a cycle: seconds", same(text, "1.0 S"));
    view_bank_rate_text(text, 73);
    check("below a second a cycle: cycles a second", same(text, "1.1 HZ"));
    view_bank_ratio_text(text, 0);
    check("a synced LFO's ratio: 32 beats a cycle", same(text, "32 BEATS"));
    view_bank_ratio_text(text, 1);
    check("24 beats", same(text, "24 BEATS"));
    view_bank_ratio_text(text, 9);
    check("2 beats", same(text, "2 BEATS"));
    view_bank_ratio_text(text, 10);
    check("more than one cycle in more than one beat: 2 in 3 beats", same(text, "2 IN 3 BEATS"));
    view_bank_ratio_text(text, 11);
    check("5 in 7 beats", same(text, "5 IN 7 BEATS"));
    view_bank_ratio_text(text, 13);
    check("1 beat", same(text, "1 BEAT"));
    view_bank_ratio_text(text, 15);
    check("faster than the beat: 7 in 5 beats", same(text, "7 IN 5 BEATS"));
    view_bank_ratio_text(text, 17);
    check("then cycles a beat", same(text, "X2"));
    view_bank_ratio_text(text, 22);
    check("7 a beat", same(text, "X7"));
    view_bank_ratio_text(text, DRONE_BANK_RATIOS - 1u);
    check("16 a beat", same(text, "X16"));
    m = bank_model();
    view_bank_value_text(text, &m);
    check("the value line: RATE and its time", same(text, "RATE 6.2 S"));
    m.touched = DRONE_BANK_PHASE;
    bank_value(&m, DRONE_BANK_PHASE, 32);
    view_bank_value_text(text, &m);
    check("PHASE in degrees", same(text, "PHASE 90"));
    bank_value(&m, DRONE_BANK_PHASE, 127);
    view_bank_value_text(text, &m);
    check("PHASE at its top: 357, with no sign", same(text, "PHASE 357"));
    m.touched = DRONE_BANK_RANGE;
    bank_value(&m, DRONE_BANK_RANGE, 1);
    view_bank_value_text(text, &m);
    check("RANGE UP", same(text, "RANGE UP"));
    m.touched = DRONE_BANK_SYNC;
    bank_value(&m, DRONE_BANK_SYNC, 1);
    view_bank_value_text(text, &m);
    check("SYNC ON", same(text, "SYNC ON"));
    m.touched = DRONE_BANK_RATIO;
    view_bank_value_text(text, &m);
    check("a synced LFO's RATE is its ratio", same(text, "RATE 1 BEAT"));
    m.touched = DRONE_BANK_WIDTH;
    view_bank_value_text(text, &m);
    check("the WIDTH in percent", same(text, "WIDTH 50%"));
    m.touched = DRONE_BANK_SHAPE;
    bank_value(&m, DRONE_BANK_SHAPE, DRONE_BANK_SOFT_RANDOM);
    view_bank_value_text(text, &m);
    check("the shape", same(text, "SHAPE SOFT RANDOM"));
    m.touched = DRONE_BANK_LEVEL;
    bank_value(&m, DRONE_BANK_LEVEL, 100);
    view_bank_value_text(text, &m);
    check("the level", same(text, "LEVEL 100%"));

    m = bank_model();
    m.bank_phase = 0x40000000u;                 /* a quarter of its cycle */
    m.bank_out[0] = 32767;
    m.bank_used = 1u << 3;
    view_reset();
    view_show(&m);
    check("the bank's page: LFO 1 in yellow in the top line, no voice's box; FREE and the tempo, small, at the right",
          pixels_of(VIEW_YELLOW, 8, 4, 80, 18) > 60 && pixels_of(VIEW_WHITE, 8, 4, 40, 18) == 0 && pixels_of(VIEW_LILAC, 196, 4, 36, 8) > 10
          && pixels_of(VIEW_LILAC, 180, 14, 52, 8) > 20);
    check("the clock at the start of its beat: the small square is lit", pixels_of(VIEW_WHITE, 150, 14, 50, 8) == 25);
    check("the shape: SINE, from the bottom up to the top at the middle of each step and down again; the step before, this one and "
          "the next two", pixels_of(VIEW_WHITE, bank_col(&m, 0, 0) - 4, VIEW_BANK_Y + 52, 8, 12) > 0
          && pixels_of(VIEW_WHITE, bank_col(&m, 0, 0), VIEW_BANK_Y, 10, 20) == 0
          && pixels_of(VIEW_WHITE, bank_col(&m, -1, 0x80000000u) - 6, VIEW_BANK_Y, 12, 8) > 0 && pixels_of(VIEW_WHITE, bank_col(&m, 0, 0x80000000u) - 6, VIEW_BANK_Y, 12, 8) > 0
          && pixels_of(VIEW_WHITE, bank_col(&m, 1, 0) - 4, VIEW_BANK_Y + 52, 8, 12) > 0 && pixels_of(VIEW_WHITE, bank_col(&m, 1, 0x80000000u) - 6, VIEW_BANK_Y, 12, 8) > 0
          && pixels_of(VIEW_WHITE, bank_col(&m, 2, 0) - 4, VIEW_BANK_Y + 52, 8, 12) > 0 && pixels_of(VIEW_WHITE, bank_col(&m, 2, 0x80000000u) - 6, VIEW_BANK_Y, 12, 8) > 0);
    check("a dim line between the cycles", pixels_of(VIEW_DIM, bank_col(&m, 1, 0), VIEW_BANK_Y, 1, 64) > 30
          && pixels_of(VIEW_DIM, bank_col(&m, 2, 0), VIEW_BANK_Y, 1, 64) > 30);
    check("the yellow mark a step in from the left, and its square at the output", pixels_of(VIEW_YELLOW, 8 + VIEW_BANK_NOW, VIEW_BANK_Y, 1, 64) >= 60
          && pixels_of(VIEW_YELLOW, 8 + VIEW_BANK_NOW - 2, VIEW_BANK_Y + 3, 5, 5) == 25 && pixels_of(VIEW_YELLOW, 8 + VIEW_BANK_NOW + 3, VIEW_BANK_Y, 224 - VIEW_BANK_NOW - 3, 64) == 0
          && pixels_of(VIEW_YELLOW, 8, VIEW_BANK_Y, VIEW_BANK_NOW - 2, 64) == 0);
    check("the RATE, large, below it, and the wave's name in lilac at the right", pixels_of(VIEW_WHITE, 8, VIEW_BANK_VALUE_Y, 150, 14) > 100
          && pixels_of(VIEW_LILAC, 170, VIEW_BANK_VALUE_Y, 62, 14) > 40);
    check("four dials, the WAVE set: the RATE at 40 of 127, the WIDTH at half, the LEVEL all up, the OFFSET at its middle",
          near(knob_line(0), 60) && near(knob_line(1), 96) && near(knob_line(2), 192) && near(knob_line(3), 96));
    check("their names: RATE in white, it was turned last; the others in lilac", pixels_of(VIEW_WHITE, 10, 150, 52, 14) > 15
          && pixels_of(VIEW_LILAC, 66, 150, 52, 14) > 15 && pixels_of(VIEW_LILAC, 178, 150, 52, 14) > 15 && pixels_of(VIEW_WHITE, 66, 150, 166, 14) == 0);
    check("no LFO has an amount on them: no arc, no dot, twelve low marks under each", no_arc(0) && no_arc(1) && no_arc(2) && no_arc(3)
          && ring_dot(0) == -1 && ring_dot(1) == -1 && ring_dot(2) == -1 && ring_dot(3) == -1
          && pixels_of(VIEW_FAINT, 13, 169, 48, 2) == 12 * 6 && pixels_of(VIEW_LILAC, 0, 166, 240, 5) == 0);
    check("the top line has no layer's name: nothing between the LFO's number and the tempo", pixels_of(VIEW_NIGHT, 84, 4, 92, 18) == 92 * 18);
    check("the layers' squares at the left of the dials: four, the first at the top; the first layer in hand: yellow, the three others lilac frames",
          pixels_of(VIEW_YELLOW, 4, 117, 5, 5) == 25 && pixels_of(VIEW_LILAC, 4, 125, 5, 21) == 3 * 16 && pixels_of(VIEW_NIGHT, 4, 125, 5, 21) == 105 - 3 * 16
          && pixels_of(VIEW_YELLOW, 0, 125, 10, 30) == 0);
    check("the row of the twelve LFOs: the shown one in the yellow frame", pixels_of(VIEW_YELLOW, 7, VIEW_BANK_ROW_Y, 19, 1) == 19
          && pixels_of(VIEW_YELLOW, 26, VIEW_BANK_ROW_Y, 214, 22) == 0);
    check("its bar at the top: the output all up, clear of the number", pixels_of(VIEW_LILAC, 13, VIEW_BANK_ROW_Y + 10, 7, 4) == 28
          && pixels_of(VIEW_LILAC, 13, VIEW_BANK_ROW_Y + 9, 7, 1) == 0);
    check("an LFO a voice has an amount of: its number brighter", pixels_of(VIEW_WHITE, 8 + 3 * 19, VIEW_BANK_ROW_Y + 2, 18, 7) > 10
          && pixels_of(VIEW_WHITE, 8 + 4 * 19, VIEW_BANK_ROW_Y + 2, 18, 7) == 0 && pixels_of(VIEW_LILAC, 8 + 4 * 19, VIEW_BANK_ROW_Y + 2, 18, 7) > 10);
    check("a free LFO: no line under it", pixels_of(VIEW_WHITE, 8, VIEW_BANK_ROW_Y + 18, 224, 2) == 0);
    check("the voices' boxes below, as on every page", pixels_of(VIEW_WHITE, BOX_X(0), 212, BOX_W, 18) > BOX_FILLED && !outside);
    save(directory, "10_bank");
    watch();
    view_show(&m);
    check("the bank's page, nothing changed: nothing is drawn", draws == 0);
    memcpy(screen_was, screen, sizeof screen);
    m.bank_phase = 0x60000000u;                 /* 7 columns on */
    watch();
    view_show(&m);
    check("the LFO moved on: the wave goes left under the mark, the mark stays; only the picture is drawn",
          draws > 0 && top_drawn >= (int)VIEW_BANK_Y && bottom_drawn <= (int)VIEW_BANK_Y + 64 && picture_moved(7)
          && pixels_of(VIEW_YELLOW, 8 + VIEW_BANK_NOW, VIEW_BANK_Y, 1, 64) >= 60);
    {
        view_model_t ending = m, next = m;      /* from the end of a step to the start of the next one: a column on, no jump */
        ending.bank_phase = 0xFF000000u;
        next.bank_step = 1;
        next.bank_phase = 0x01000000u;
        view_show(&ending);
        memcpy(screen_was, screen, sizeof screen);
        view_show(&next);
        check("into the next step: the wave goes on a column, no jump", picture_moved(1) && as_if_drawn_again(&next));
        view_show(&m);
        memcpy(screen_was, screen, sizeof screen);
        next = m;
        bank_value(&next, DRONE_BANK_WIDTH, 15);
        view_show(&next);
        check("a value turned: the past stays as it was drawn, the wave changes from the mark on",
              picture_moved_to(0, 8 + (int)VIEW_BANK_NOW - 2) && !picture_moved(0));
        memcpy(screen_was, screen, sizeof screen);
        next.bank_phase = 0x70000000u;          /* 3 columns on */
        view_show(&next);
        check("then it goes on: the past goes left as it was", picture_moved_to(3, 8 + (int)VIEW_BANK_NOW - 2));
        view_reset();
        view_show(&m);
    }
    m.bank_out[0] = 0;
    m.bank_out[5] = 20000;
    watch();
    view_show(&m);
    check("the outputs moved: the square and the row's bars, no more", draws > 0 && top_drawn >= (int)VIEW_BANK_Y && bottom_drawn <= (int)VIEW_BANK_ROW_Y + 22
          && pixels_of(VIEW_LILAC, 8 + 5 * 19 + 5, VIEW_BANK_ROW_Y + 12, 7, 2) == 14 && pixels_of(VIEW_LILAC, 13, VIEW_BANK_ROW_Y + 9, 7, 4) == 0);
    m.clock_phase = 0x80000000u;
    watch();
    view_show(&m);
    check("the clock in the second half of its beat: the square is off, nothing else is drawn",
          pixels_of(VIEW_WHITE, 150, 14, 50, 8) == 0 && draws > 0 && bottom_drawn <= 23);
    m.tempo = 120;
    view_show(&m);
    check("the tempo changed (on the SEL page): it is at the right of the top line, and the value line is as it was", pixels_of(VIEW_LILAC, 174, 14, 58, 8) > 30
          && pixels_of(VIEW_WHITE, 8, VIEW_BANK_VALUE_Y, 224, 14) > 100 && as_if_drawn_again(&m));
    m.touched = DRONE_BANK_SLEW;
    watch();
    view_show(&m);
    check("another value turned last: its line and the dials' names, no more", draws > 0 && top_drawn >= (int)VIEW_BANK_VALUE_Y - 2 && bottom_drawn <= 164);
    m.touched = DRONE_BANK_SHAPE;
    view_show(&m);
    check("the SHAPE turned last: its name is not twice on the line", pixels_of(VIEW_LILAC, 170, VIEW_BANK_VALUE_Y, 62, 14) == 0);
    m.touched = DRONE_BANK_PHASE;
    m.bank_set = PANEL_BANK_MORE;
    bank_value(&m, DRONE_BANK_PHASE, 32);
    view_show(&m);
    check("the fourth layer: the first dial is the PHASE, in white; the fourth square is the yellow one; the row of the twelve LFOs stays",
          near(knob_line(0), 48) && pixels_of(VIEW_WHITE, 10, 150, 52, 14) > 15 && pixels_of(VIEW_YELLOW, 4, 141, 5, 5) == 25
          && pixels_of(VIEW_YELLOW, 4, 117, 5, 24) == 0 && pixels_of(VIEW_LILAC, 4, 117, 5, 24) == 3 * 16
          && pixels_of(VIEW_YELLOW, 7, VIEW_BANK_ROW_Y, 19, 1) == 19 && as_if_drawn_again(&m));
    check("its values take an LFO as the others: twelve low marks under each of its four dials, none with an amount yet",
          pixels_of(VIEW_FAINT, 0, 169, 240, 2) == 4 * 12 * 6 && pixels_of(VIEW_LILAC, 0, 166, 240, 5) == 0);
    save(directory, "10_bank_more");
    m.bank_set = PANEL_BANK_WAVE;
    m.bank_lfo = 11;
    view_show(&m);
    check("the twelfth LFO: its number in the top line, the yellow frame on the last cell, and no more", pixels_of(VIEW_YELLOW, 8, 4, 80, 18) > 80
          && pixels_of(VIEW_YELLOW, 7 + 11 * 19, VIEW_BANK_ROW_Y, 19, 1) == 19 && pixels_of(VIEW_YELLOW, 7, VIEW_BANK_ROW_Y, 19, 1) == 0 && !outside);

    m = bank_model();                           /* a synced GATE with a slew: soft edges */
    bank_value(&m, DRONE_BANK_SYNC, 1);
    bank_value(&m, DRONE_BANK_RATIO, 7);            /* 4 beats a cycle */
    bank_value(&m, DRONE_BANK_SHAPE, DRONE_BANK_GATE);
    bank_value(&m, DRONE_BANK_SLEW, 60);
    m.bank_synced = 1u << 0 | 1u << 2;
    m.bank_phase = 0x20000000u;
    m.bank_out[0] = 9000;
    m.bank_out[2] = -32767;
    m.touched = DRONE_BANK_RATIO;
    view_show(&m);
    check("a synced LFO: SYNC in white at the right of the top line", pixels_of(VIEW_WHITE, 196, 4, 36, 8) > 10);
    check("slower than a beat: a small tick for each beat, four a cycle", pixels_of(VIEW_LILAC, 8, VIEW_BANK_Y + 61, 224, 3) >= 15 * 3
          && pixels_of(VIEW_LILAC, 8, VIEW_BANK_Y + 61, 224, 3) <= 17 * 3);
    check("the slew: the gate's rise at the next cycle is soft, not at once", pixels_of(VIEW_WHITE, bank_col(&m, 1, 0) + 2, VIEW_BANK_Y + 48, 1, 8) > 0
          && pixels_of(VIEW_WHITE, bank_col(&m, 1, 0) + 2, VIEW_BANK_Y + 2, 1, 6) == 0);
    check("a short line under each synced LFO in the row", pixels_of(VIEW_WHITE, 14, VIEW_BANK_ROW_Y + 18, 5, 2) == 10
          && pixels_of(VIEW_WHITE, 14 + 2 * 19, VIEW_BANK_ROW_Y + 18, 5, 2) == 10 && pixels_of(VIEW_WHITE, 14 + 19, VIEW_BANK_ROW_Y + 18, 5, 2) == 0);
    check("an output all down: its bar below the middle", pixels_of(VIEW_LILAC, 13 + 2 * 19, VIEW_BANK_ROW_Y + 13, 7, 4) == 28
          && pixels_of(VIEW_LILAC, 13 + 2 * 19, VIEW_BANK_ROW_Y + 17, 7, 1) == 0);
    check("its RATE dial: the ratio, 7 of 25", near(knob_line(0), 52));
    save(directory, "10_bank_sync_gate");
    {   /* a faster LFO: narrower steps, more of them, so the wave does not go by too fast to see */
        view_model_t fast = bank_model();
        int points[4], lines;
        bank_value(&fast, DRONE_BANK_SHAPE, DRONE_BANK_GATE);
        points[0] = view_bank_points(&fast);        /* 6.2 s a step */
        bank_value(&fast, DRONE_BANK_RATE, 90);     /* 0.35 s */
        points[1] = view_bank_points(&fast);
        bank_value(&fast, DRONE_BANK_RATE, 100);    /* 0.2 s */
        points[2] = view_bank_points(&fast);
        bank_value(&fast, DRONE_BANK_RATE, 127);    /* 1/24 s */
        points[3] = view_bank_points(&fast);
        check("a free LFO's step in the picture: 56 pixels to half a second, then 28, 14, and 7 from 1/8 s",
              points[0] == 56 && points[1] == 28 && points[2] == 14 && points[3] == 7);
        fast.bank_phase = 0x80000000u;
        view_reset();
        view_show(&fast);
        for (lines = 0, i = 0; i < 224u; i++)       /* a gate's edge: a white column over the picture's middle */
            lines += pixels_of(VIEW_WHITE, 8 + (int)i, VIEW_BANK_Y + 20, 1, 24) == 24;
        check("at its fastest: 32 gates in the picture, two edges each; the mark where it was, with the wave drawn at its left too",
              lines >= 60 && lines <= 66 && pixels_of(VIEW_YELLOW, 8 + VIEW_BANK_NOW, VIEW_BANK_Y, 1, 64) >= 60
              && pixels_of(VIEW_WHITE, 8, VIEW_BANK_Y + 1, 40, 8) > 20 && pixels_of(VIEW_WHITE, 8, VIEW_BANK_Y + 54, 40, 8) > 20);
        save(directory, "10_bank_fast");
        memcpy(screen_was, screen, sizeof screen);
        fast.bank_phase = 0xC0000000u;              /* a quarter of a step on: the wave goes left, the past as it was drawn */
        view_show(&fast);
        check("it goes left a quarter of its narrow step: 2 pixels", picture_moved(2) && !picture_moved(0));
        bank_value(&fast, DRONE_BANK_SYNC, 1);
        fast.tempo = 120;
        bank_value(&fast, DRONE_BANK_RATIO, 13);    /* 1 beat: 0.5 s */
        points[0] = view_bank_points(&fast);
        bank_value(&fast, DRONE_BANK_RATIO, 17);    /* x2: 0.25 s */
        points[1] = view_bank_points(&fast);
        bank_value(&fast, DRONE_BANK_RATIO, 19);    /* x4: 1/8 s */
        points[2] = view_bank_points(&fast);
        bank_value(&fast, DRONE_BANK_RATIO, 25);    /* x16 */
        points[3] = view_bank_points(&fast);
        fast.tempo = 60;
        bank_value(&fast, DRONE_BANK_RATIO, 23);    /* x8 at 60 BPM: 1/8 s */
        check("a synced LFO's, from the tempo and its ratio: at 120 BPM, 56 at a beat, 28 at x2, 14 at x4, 7 at x16; at 60 BPM x8 is 14",
              points[0] == 56 && points[1] == 28 && points[2] == 14 && points[3] == 7 && view_bank_points(&fast) == 14);
        view_reset();
    }
    bank_value(&m, DRONE_BANK_RATIO, 10);           /* 2 cycles in 3 beats: a beat every two thirds of a step */
    bank_value(&m, DRONE_BANK_SLEW, 0);
    view_reset();
    view_show(&m);
    view_bank_value_text(text, &m);
    check("2 in 3 beats: a tick for each beat, six in the picture's four steps", pixels_of(VIEW_LILAC, 8, VIEW_BANK_Y + 61, 224, 3) >= 5 * 3
          && pixels_of(VIEW_LILAC, 8, VIEW_BANK_Y + 61, 224, 3) <= 7 * 3);
    check("its value line fits", same(text, "RATE 2 IN 3 BEATS") && font_text_width(text, 2) <= 224u);
    {
        view_bank_col_t even[VIEW_BANK_COLS], odd[VIEW_BANK_COLS];
        int x, first[2] = { -1, -1 };
        view_bank_ahead(&m, 0, even);
        m.bank_step = 1;                            /* its second cycle starts half a beat after a beat */
        view_bank_ahead(&m, 0, odd);
        for (x = VIEW_BANK_COLS - 1; x >= 2 * VIEW_BANK_POINTS + 1; x--) {     /* from the step it is in */
            first[0] = even[x].lines & VIEW_BANK_TICK ? x - 2 * VIEW_BANK_POINTS - 1 : first[0];
            first[1] = odd[x].lines & VIEW_BANK_TICK ? x - 2 * VIEW_BANK_POINTS - 1 : first[1];
        }
        check("its first cycle starts on a beat; its second one a third of the way to the next beat's tick", first[0] == 0
              && first[1] == VIEW_BANK_POINTS / 3);
        m.bank_step = 0;
    }
    bank_value(&m, DRONE_BANK_RATIO, 7);
    bank_value(&m, DRONE_BANK_SLEW, 60);
    bank_value(&m, DRONE_BANK_SLEW, 0);
    view_show(&m);
    check("no slew: the rise is at once", pixels_of(VIEW_WHITE, bank_col(&m, 1, 0) + 2, VIEW_BANK_Y + 48, 1, 8) == 0
          && pixels_of(VIEW_WHITE, bank_col(&m, 1, 0) + 2, VIEW_BANK_Y + 2, 1, 6) > 0);

    m = bank_model();                           /* a GATE up only, not at its full level */
    bank_value(&m, DRONE_BANK_SHAPE, DRONE_BANK_GATE);
    bank_value(&m, DRONE_BANK_RANGE, 1);
    bank_value(&m, DRONE_BANK_LEVEL, 60);
    bank_value(&m, DRONE_BANK_WIDTH, 40);
    m.bank_phase = 0xA0000000u;
    m.bank_out[0] = 0;
    m.touched = DRONE_BANK_WIDTH;
    view_reset();                               /* another LFO's values: not a past of this one */
    view_show(&m);
    check("RANGE UP: nothing below the middle", pixels_of(VIEW_WHITE, 8, VIEW_BANK_Y + 35, 224, 29) == 0 && pixels_of(VIEW_WHITE, 8, VIEW_BANK_Y + 30, 224, 4) > 60);
    check("less level: it does not go to the top", pixels_of(VIEW_WHITE, 8, VIEW_BANK_Y, 224, 14) == 0 && pixels_of(VIEW_WHITE, 8, VIEW_BANK_Y + 14, 224, 6) > 40);
    check("its WIDTH: up for less than half of the cycle", pixels_of(VIEW_WHITE, bank_col(&m, 0, 0), VIEW_BANK_Y + 14, 20, 6) > 15
          && pixels_of(VIEW_WHITE, bank_col(&m, 0, 0) + 26, VIEW_BANK_Y + 14, 28, 6) == 0);
    check("WIDTH under the second dial, in white: it was turned last", pixels_of(VIEW_WHITE, 66, 150, 52, 14) > 15);
    save(directory, "10_bank_gate_up");
    m.page = PANEL_PLAY;
    view_show(&m);
    check("back on the play page: no LFO's name or row left, the voice's box again", pixels_of(VIEW_YELLOW, 0, 4, 240, 18) == 0
          && pixels_of(VIEW_WHITE, 8, 4, 40, 18) > 300 && pixels_of(VIEW_LILAC, 0, 186, 240, 12) == 0 && pixels_of(VIEW_DIM, 120, VIEW_BANK_Y, 1, 64) < 20);

    /* ---- the values' texts (V0.33) ---- */
    {
        static const char *const shapes[DRONE_BANK_NSHAPE] = { "GATE", "RATCHET 2", "RATCHET 4", "SOFT GATE", "TRIANGLE", "TRAPEZOID",
                                                               "SINE", "HUMP", "EXP", "SOFT EXP", "LOG", "SOFT LOG", "RANDOM", "SOFT RANDOM" };
        static const struct { uint8_t param, value, sync; const char *text; } line[] = {
            { DRONE_BANK_OFFSET, 120, 0, "OFFSET +20%" }, { DRONE_BANK_OFFSET, 100, 0, "OFFSET 0%" }, { DRONE_BANK_OFFSET, 70, 0, "OFFSET -30%" },
            { DRONE_BANK_OFFSET, 255, 0, "OFFSET +100%" }, { DRONE_BANK_PROB, 60, 0, "PROB 60%" }, { DRONE_BANK_SLEW, 40, 0, "SLEW 31%" }, { DRONE_BANK_SLEW, 127, 0, "SLEW 100%" }, { DRONE_BANK_SLEW, 0, 0, "SLEW 0%" },
            { DRONE_BANK_STEPS, 0, 0, "STEPS OFF" }, { DRONE_BANK_STEPS, 8, 0, "STEPS 8" }, { DRONE_BANK_TRIGS, 3, 0, "TRIGS 3" },
            { DRONE_BANK_TRIGS, 0, 0, "TRIGS 1" }, { DRONE_BANK_PAD, 1, 0, "PAD 1" }, { DRONE_BANK_RAND, 2, 0, "RAND 2" },
            { DRONE_BANK_SHIFT, 5, 0, "SHIFT 5" }, { DRONE_BANK_LOOP, 0, 1, "LOOP OFF" }, { DRONE_BANK_LOOP, 4, 1, "LOOP 4 BEATS" },
            { DRONE_BANK_LOOP, 1, 1, "LOOP 1 BEAT" }, { DRONE_BANK_LOOP, 4, 0, "LOOP 4 CYCLES" }, { DRONE_BANK_LOOP, 1, 0, "LOOP 1 CYCLE" },
            { DRONE_BANK_LOOP, 99, 0, "LOOP 32 CYCLES" }, { DRONE_BANK_NAP, 0, 0, "NAP OFF" }, { DRONE_BANK_NAP, 1, 0, "NAP 1 LOOP" },
            { DRONE_BANK_NAP, 3, 0, "NAP 3 LOOPS" }, { DRONE_BANK_WAKE, 2, 0, "WAKE 2 LOOPS" }, { DRONE_BANK_WAKE, 1, 0, "WAKE 1 LOOP" },
            { DRONE_BANK_WAKE, 0, 0, "WAKE 1 LOOP" }, { DRONE_BANK_LSHIFT, 2, 0, "L SHIFT 2" }, { DRONE_BANK_RANGE, 0, 0, "RANGE BOTH" },
            { DRONE_BANK_RANGE, 1, 0, "RANGE UP" }, { DRONE_BANK_SYNC, 0, 0, "SYNC OFF" }, { DRONE_BANK_SHAPE, DRONE_BANK_EXP, 0, "SHAPE EXP" },
            { DRONE_BANK_SHAPE, 200, 0, "SHAPE SOFT RANDOM" },
        };
        uint32_t k, names = 1;
        for (k = 0; k < DRONE_BANK_NSHAPE; k++)
            names &= !strcmp(view_bank_shape_name[k], shapes[k]);
        check("the fourteen shapes' names", names);
        for (k = 0; k < sizeof line / sizeof line[0]; k++) {
            m = bank_model();
            m.touched = line[k].param;
            bank_value(&m, DRONE_BANK_SYNC, line[k].sync);
            bank_value(&m, line[k].param, line[k].value);
            view_bank_value_text(text, &m);
            check(line[k].text, same(text, line[k].text));
        }
        m = bank_model();
        m.lfo_held = 1;
        m.bank_source = 3;
        cable(m.bank_cables[1], KNOB_FROM_LFO + 3, 40);
        cable(m.bank_cables[1], KNOB_FROM_LFO + 4, -70);
        m.amount_touched = PANEL_ENC_VALUES + 1;
        view_bank_value_text(text, &m);
        check("the LFO key held: the value KNOB2 holds and the source's amount on it", same(text, "WIDTH +40"));
        m.bank_source = 4;
        view_bank_value_text(text, &m);
        check("another source: its own", same(text, "WIDTH -70"));
        m.bank_set = PANEL_BANK_STEPS;
        view_bank_value_text(text, &m);
        check("the STEPS set: KNOB2 is onto STEPS", same(text, "STEPS -70"));
        m.bank_set = PANEL_BANK_LOOP;
        m.amount_touched = PANEL_ENC_VALUES + 3;
        cable(m.bank_cables[3], KNOB_FROM_LFO + 4, 100);
        view_bank_value_text(text, &m);
        check("the LOOP set's KNOB4: onto L SHIFT", same(text, "L SHIFT +100"));
        m.bank_set = PANEL_BANK_MORE;
        view_bank_value_text(text, &m);
        check("the MORE layer's KNOB4: onto RAND", same(text, "RAND +100"));
        m.bank_set = PANEL_BANK_LOOP;
        m.amount_touched = PANEL_ENC_MOVE;
        view_bank_value_text(text, &m);
        check("PRESETS holds nothing on the bank's page: no line", same(text, ""));
    }

    /* ---- the WAVE set: a synced RANDOM in a loop of 4 beats, from the engine (V0.33) ---- */
    engine_start();
    engine_controls.bank[0][DRONE_BANK_SYNC] = 1;
    engine_controls.bank[0][DRONE_BANK_SHAPE] = DRONE_BANK_RANDOM;
    engine_controls.bank[0][DRONE_BANK_WIDTH] = 60;
    engine_controls.bank[0][DRONE_BANK_LOOP] = 4;
    engine_controls.bank[0][DRONE_BANK_STEPS] = 4;  /* cells 0 and 2 are trigs: step 3 does not play, it holds step 2's height at its end */
    engine_controls.bank[0][DRONE_BANK_TRIGS] = 2;
    check("the engine gets to the last step of the second loop", engine_run_to(0, 3, 1, 0x50000000u));
    m = bank_model();
    engine_take(&m, 0, 0, PANEL_BANK_WAVE);
    check("the model takes the shown LFO from the engine: its values, where it is", m.bank_value[DRONE_BANK_SHAPE] == DRONE_BANK_RANDOM
          && m.bank_step == 3 && m.bank_loop == 1 && m.bank_knob[DRONE_BANK_LOOP] == 4 && m.bank_synced == 1u && m.tempo == DRONE_TEMPO_START);
    view_reset();
    view_show(&m);
    {
        int columns = picture_follows_engine(&m, 0);
        check("the wave: a step that does not play holds the height of the last one that did; then the loop starts again with "
              "its first step's random height, as the engine plays them", columns > 150);
        if (columns <= 150)
            printf("  %d columns\n", columns);
    }
    {
        uint8_t *v = bank_engine.bank.view.value[0];
        int32_t held = drone_bank_held_after(0, v, 2, 1, 0), first = drone_bank_shape(DRONE_BANK_RANDOM, 0, 60, drone_bank_random(0, 0, DRONE_BANK_USE_HEIGHT), 0);
        check("step 3 does not play, step 0 does", !drone_bank_plays(0, v, 3, 1) && drone_bank_plays(0, v, 0, 2) && held == m.bank_held);
        int after_mark = 8 + (int)VIEW_BANK_NOW + 3;
        check("the two heights on the screen: step 2's, held, then step 0's",
              pixels_of(VIEW_WHITE, after_mark, VIEW_BANK_Y + view_bank_y(held), bank_col(&m, 1, 0) - 2 - after_mark, 1) == bank_col(&m, 1, 0) - 2 - after_mark
              && pixels_of(VIEW_WHITE, bank_col(&m, 1, 0) + 4, VIEW_BANK_Y + view_bank_y(2 * first - 32767), 46, 1) == 46);
    }
    {
        uint32_t off = ((m.bank_phase >> 16) * VIEW_BANK_POINTS) >> 16;
        memcpy(screen_was, screen, sizeof screen);
        check("into the next loop's first step", engine_run_to(0, 0, 2, 0x08000000u));
        engine_take(&m, 0, 0, PANEL_BANK_WAVE);
        view_show(&m);
        check("the step before, drawn from the engine, is the one it played: the picture goes on, no jump",
              m.bank_step == 0 && m.bank_loop == 2 && picture_moved((int)(VIEW_BANK_POINTS - off + (((m.bank_phase >> 16) * VIEW_BANK_POINTS) >> 16))));
    }
    check("a step before: step 2 plays, step 3 after it holds step 2's height at its end", engine_run_to(0, 2, 1, 0xA0000000u));
    engine_take(&m, 0, 0, PANEL_BANK_WAVE);
    view_show(&m);
    check("the wave, as the engine plays it", picture_follows_engine(&m, 0) > 150 && as_if_drawn_again(&m));
    engine_controls.bank[0][DRONE_BANK_STEPS] = 0;
    engine_controls.bank[0][DRONE_BANK_SLEW] = 24;
    check("then every step plays, with a slew", engine_run_to(0, 3, 1, 0x50000000u));
    m = bank_model();
    engine_take(&m, 0, 0, PANEL_BANK_WAVE);
    m.touched = DRONE_BANK_RATIO;
    m.bank_used = 1u << 0;
    view_reset();
    view_show(&m);
    check("its RATE: one beat a step, the shape's name at the right", pixels_of(VIEW_WHITE, 8, VIEW_BANK_VALUE_Y, 150, 14) > 100 && pixels_of(VIEW_LILAC, 150, VIEW_BANK_VALUE_Y, 82, 14) > 60);
    check("the loop goes round: the next step's height is step 0's", pixels_of(VIEW_WHITE, bank_col(&m, 1, 0) + 30, VIEW_BANK_Y + view_bank_y(2 * drone_bank_shape(DRONE_BANK_RANDOM, 0, 60,
          drone_bank_random(0, 0, DRONE_BANK_USE_HEIGHT), 0) - 32767), 26, 1) == 26);
    save(directory, "10_bank_wave");
    {
        int32_t h2 = 2 * drone_bank_shape(DRONE_BANK_RANDOM, 0, 60, drone_bank_random(0, 2, DRONE_BANK_USE_HEIGHT), 0) - 32767;
        int32_t h3 = 2 * drone_bank_shape(DRONE_BANK_RANDOM, 0, 60, drone_bank_random(0, 3, DRONE_BANK_USE_HEIGHT), 0) - 32767;
        check("the slew: this step starts at the height of the step before, and goes to its own", (h2 - h3 > 8000 || h3 - h2 > 8000)
              && screen[VIEW_BANK_Y + view_bank_y(h2)][bank_col(&m, 0, 0)] == VIEW_WHITE && pixels_of(VIEW_WHITE, bank_col(&m, 0, 0) + 30, VIEW_BANK_Y + view_bank_y(h3), 20, 1) == 20);
    }

    /* ---- the STEPS set: an 8-step pattern of 3 trigs with a pad and a random trig, on a GATE (V0.33) ---- */
    engine_start();
    engine_controls.bank[2][DRONE_BANK_SYNC] = 1;
    engine_controls.bank[2][DRONE_BANK_RATIO] = 17; /* two steps a beat */
    engine_controls.bank[2][DRONE_BANK_SHAPE] = DRONE_BANK_GATE;
    engine_controls.bank[2][DRONE_BANK_RANGE] = 0;
    engine_controls.bank[2][DRONE_BANK_STEPS] = 8;
    engine_controls.bank[2][DRONE_BANK_TRIGS] = 3;
    engine_controls.bank[2][DRONE_BANK_PAD] = 1;
    engine_controls.bank[2][DRONE_BANK_RAND] = 1;
    check("the engine gets to step 11: the pattern's third cell, after one round of its nine", engine_run_to(2, 11, 0, 0x30000000u));
    m = bank_model();
    engine_take(&m, 2, 0, PANEL_BANK_STEPS);
    m.bank_set = PANEL_BANK_STEPS;
    m.touched = DRONE_BANK_TRIGS;
    view_reset();
    view_show(&m);
    {
        uint32_t i, kinds = 0, ok = 1;
        for (i = 0; i < 9u; i++) {              /* a cell is 13 wide here */
            int x = 8 + 13 * (int)i;
            uint32_t cell = drone_bank_cell(2, bank_engine.bank.view.value[2], i);
            kinds |= 1u << (cell == DRONE_BANK_EMPTY && i == 8u ? 3u : cell);
            if (cell == DRONE_BANK_TRIG)
                ok &= pixels_of(VIEW_WHITE, x + 1, 180, 10, 16) == 160;
            else if (cell == DRONE_BANK_RANDOM_TRIG)
                ok &= pixels_of(VIEW_LILAC, x + 1, 180, 10, 16) == 160;
            else if (i == 8u)
                ok &= pixels_of(VIEW_LILAC, x + 5, 187, 2, 2) == 4 && pixels_of(VIEW_LILAC, x + 1, 180, 10, 16) == 4;
            else
                ok &= pixels_of(VIEW_DIM, x + 1, 180, 10, 16) == 48 && pixels_of(VIEW_WHITE, x + 1, 180, 10, 16) == 0;
            ok &= i == 2u ? pixels_of(VIEW_YELLOW, x - 1, 178, 14, 1) == 14 : pixels_of(VIEW_YELLOW, x, 178, 11, 20) == 0;
        }
        check("the pattern row: white trigs, a lilac random trig, a dot for the pad, dim frames for the empty cells; the yellow frame on the "
              "cell it is on", ok && kinds == 0xFu);
    }
    check("the STEPS set's dials: PROB all up, STEPS 8 of 16, TRIGS 3 of 16, SHIFT 0; TRIGS in white", near(knob_line(0), 192)
          && near(knob_line(1), 96) && near(knob_line(2), 36) && near(knob_line(3), 0) && pixels_of(VIEW_WHITE, 122, 150, 52, 14) > 15 && pixels_of(VIEW_WHITE, 10, 150, 108, 14) == 0);
    check("the second layer in hand: the second square is the yellow one", pixels_of(VIEW_YELLOW, 4, 125, 5, 5) == 25
          && pixels_of(VIEW_YELLOW, 4, 117, 5, 5) == 0 && pixels_of(VIEW_LILAC, 4, 117, 5, 5) == 16);
    check("the picture: the gate up for half of the random trig's step, and of the trig's after it",
          pixels_of(VIEW_WHITE, 8 + VIEW_BANK_NOW + 3, VIEW_BANK_Y + view_bank_y(32767), 12, 1) == 12
          && pixels_of(VIEW_WHITE, bank_col(&m, 0, 0) + 30, VIEW_BANK_Y + view_bank_y(-32767), 24, 1) == 24
          && pixels_of(VIEW_WHITE, bank_col(&m, 1, 0) + 1, VIEW_BANK_Y + view_bank_y(32767), 26, 1) == 26
          && pixels_of(VIEW_WHITE, bank_col(&m, 1, 0) + 30, VIEW_BANK_Y + view_bank_y(-32767), 24, 1) == 24);
    save(directory, "10_bank_steps");
    m.bank_set = PANEL_BANK_MORE;
    view_show(&m);
    check("the MORE layer: PAD 1 of 8 and RAND 1 of 8 in the third and fourth dials", near(knob_line(2), 24)
          && near(knob_line(3), 24) && as_if_drawn_again(&m));
    m.bank_set = PANEL_BANK_STEPS;
    view_show(&m);
    check("and back: the pattern row again, as if drawn at once", as_if_drawn_again(&m));
    m.bank_step = 12;
    watch();
    view_show(&m);
    check("the next step: only the picture and the row are drawn", draws > 0 && top_drawn >= (int)VIEW_BANK_Y && pixels_of(VIEW_YELLOW, 8 + 3 * 13 - 1, 178, 14, 1) == 14
          && pixels_of(VIEW_YELLOW, 8 + 2 * 13 - 1, 178, 13, 1) == 0 && as_if_drawn_again(&m));
    bank_value(&m, DRONE_BANK_STEPS, 0);
    view_show(&m);
    check("STEPS off: every step plays, the row says so", pixels_of(VIEW_LILAC, 8, VIEW_BANK_ROW_Y + 8, 162, 7) > 100
          && pixels_of(VIEW_WHITE, 0, 176, 240, 30) == 0 && as_if_drawn_again(&m));

    /* ---- the LOOP set: a loop of 4 beats that plays 2 loops and rests 1 (V0.33) ---- */
    engine_start();
    engine_controls.bank[0][DRONE_BANK_SYNC] = 1;
    engine_controls.bank[0][DRONE_BANK_SHAPE] = DRONE_BANK_TRIANGLE;
    engine_controls.bank[0][DRONE_BANK_LOOP] = 4;
    engine_controls.bank[0][DRONE_BANK_NAP] = 1;
    engine_controls.bank[0][DRONE_BANK_WAKE] = 2;
    check("the engine gets to the third step of the second loop", engine_run_to(0, 2, 1, 0x80000000u));
    m = bank_model();
    engine_take(&m, 0, 0, PANEL_BANK_LOOP);
    m.bank_set = PANEL_BANK_LOOP;
    m.touched = DRONE_BANK_WAKE;
    view_reset();
    view_show(&m);
    check("the loop row: the bar with a lilac mark for each beat, the yellow place two and a half beats in",
          pixels_of(VIEW_DIM, 8, 178, 224, 1) == 224 - 3 - 2 && pixels_of(VIEW_LILAC, 64, 178, 1, 10) == 10 && pixels_of(VIEW_LILAC, 120, 178, 1, 10) == 10
          && pixels_of(VIEW_LILAC, 176, 178, 1, 10) == 10 && pixels_of(VIEW_YELLOW, 8 + 138, 176, 4, 14) == 28 && pixels_of(VIEW_YELLOW, 8, 176, 130, 14) == 0);
    check("under it, the two loops it plays in white, the one it rests framed, the yellow frame on the second loop",
          pixels_of(VIEW_WHITE, 9, 194, 21, 8) == 168 && pixels_of(VIEW_WHITE, 33, 194, 21, 8) == 168 && pixels_of(VIEW_LILAC, 57, 194, 21, 8) == 54
          && pixels_of(VIEW_YELLOW, 31, 192, 25, 1) == 25 && pixels_of(VIEW_YELLOW, 7, 192, 24, 12) == 0);
    check("the LOOP set's dials: LOOP 4 of 32, NAP 1 of 8, WAKE 2 of 8, L SHIFT 0; WAKE in white", near(knob_line(0), 24)
          && near(knob_line(1), 24) && near(knob_line(2), 48) && near(knob_line(3), 0)
          && pixels_of(VIEW_WHITE, 122, 150, 52, 14) > 15);
    view_bank_value_text(text, &m);
    check("the value line: WAKE 2 LOOPS", same(text, "WAKE 2 LOOPS"));
    save(directory, "10_bank_loop");
    check("the engine gets to the third loop, the one it rests", engine_run_to(0, 1, 2, 0x80000000u));
    engine_take(&m, 0, 0, PANEL_BANK_LOOP);
    view_show(&m);
    check("there: the yellow frame on the third loop, the wave flat to its end, then it plays again", pixels_of(VIEW_YELLOW, 55, 192, 25, 1) == 25
          && pixels_of(VIEW_WHITE, 8, VIEW_BANK_Y, bank_col(&m, 3, 0) - 8, 30) == 0 && pixels_of(VIEW_WHITE, bank_col(&m, 3, 0), VIEW_BANK_Y, 8 + 224 - bank_col(&m, 3, 0), 30) > 0
          && as_if_drawn_again(&m));
    m.bank_set = PANEL_BANK_WAVE;
    view_show(&m);
    check("the WAVE set: the row of the twelve LFOs, nothing of the loop's row left", pixels_of(VIEW_YELLOW, 7, VIEW_BANK_ROW_Y, 19, 1) == 19
          && as_if_drawn_again(&m));
    m.bank_set = PANEL_BANK_LOOP;
    view_show(&m);
    check("and the LOOP set again", pixels_of(VIEW_YELLOW, 55, 192, 25, 1) == 25 && as_if_drawn_again(&m));
    bank_value(&m, DRONE_BANK_NAP, 0);
    view_show(&m);
    check("NAP off: the row says so; the wave's past stays as it was", pixels_of(VIEW_LILAC, 8, VIEW_BANK_ROW_Y + 19, 41, 7) > 20 && pixels_of(VIEW_WHITE, 0, 192, 240, 14) == 0
          && as_if_drawn_again_but_the_past(&m));
    bank_value(&m, DRONE_BANK_LOOP, 0);
    view_show(&m);
    check("LOOP off: it never starts again", pixels_of(VIEW_LILAC, 8, VIEW_BANK_ROW_Y + 8, 185, 7) > 100 && pixels_of(VIEW_DIM, 0, 176, 240, 30) == 0
          && as_if_drawn_again(&m));
    view_bank_value_text(text, &m);
    check("WAKE as it was", same(text, "WAKE 2 LOOPS"));

    /* ---- a free SOFT RANDOM; an EXP that plays 60 % of its steps (V0.33) ---- */
    engine_start();
    engine_controls.bank[5][DRONE_BANK_SHAPE] = DRONE_BANK_SOFT_RANDOM;
    engine_controls.bank[5][DRONE_BANK_RATE] = 76;
    engine_controls.bank[5][DRONE_BANK_WIDTH] = 70;
    check("a free LFO gets to its fifth step", engine_run_to(5, 4, 0, 0x60000000u));
    m = bank_model();
    engine_take(&m, 5, 0, PANEL_BANK_WAVE);
    m.touched = DRONE_BANK_WIDTH;
    view_reset();
    view_show(&m);
    check("FREE at the right; the soft random from one height to the next, no step flat", pixels_of(VIEW_LILAC, 196, 4, 36, 8) > 10
          && pixels_of(VIEW_WHITE, 8, VIEW_BANK_Y, 224, 64) > 224 && pixels_of(VIEW_YELLOW, 7 + 5 * 19, VIEW_BANK_ROW_Y, 19, 1) == 19);
    save(directory, "10_bank_soft_random");
    engine_start();
    engine_controls.bank[7][DRONE_BANK_SYNC] = 1;
    engine_controls.bank[7][DRONE_BANK_RATIO] = 17;
    engine_controls.bank[7][DRONE_BANK_SHAPE] = DRONE_BANK_EXP;
    engine_controls.bank[7][DRONE_BANK_RANGE] = 1;
    engine_controls.bank[7][DRONE_BANK_WIDTH] = 30;
    engine_controls.bank[7][DRONE_BANK_PROB] = 60;
    {
        uint32_t step;
        for (step = 0; step < 64u && !(drone_bank_plays(7, engine_controls.bank[7], step, 0) && !drone_bank_plays(7, engine_controls.bank[7], step + 1u, 0)); step++)
            ;
        check("PROB 60: a step that plays with one that does not after it", step < 64u && engine_run_to(7, step, 0, 0x20000000u));
    }
    m = bank_model();
    engine_take(&m, 7, 0, PANEL_BANK_STEPS);
    m.bank_set = PANEL_BANK_STEPS;
    m.touched = DRONE_BANK_PROB;
    view_reset();
    view_show(&m);
    check("the EXP from the top, falling; the next step does not play: flat at 0", pixels_of(VIEW_WHITE, bank_col(&m, 0, 0), VIEW_BANK_Y + view_bank_y(32767), 4, 2) > 0
          && pixels_of(VIEW_WHITE, bank_col(&m, 1, 0) + 2, VIEW_BANK_Y + view_bank_y(0), 52, 1) == 52
          && pixels_of(VIEW_WHITE, bank_col(&m, 1, 0) + 2, VIEW_BANK_Y, 52, view_bank_y(0) - 1) == 0);
    check("PROB 60 of 100 on the first dial, in white", near(knob_line(0), 115) && pixels_of(VIEW_WHITE, 10, 150, 52, 14) > 15);
    view_bank_value_text(text, &m);
    check("PROB 60%", same(text, "PROB 60%"));
    save(directory, "10_bank_exp_prob");

    /* ---- what each LFO gives, from its own RANGE, LEVEL and OFFSET: the dials' ranges are made of it ---- */
    {
        static view_model_t taken;
        uint8_t was[DRONE_BANK_NPARAM];
        memcpy(was, engine_controls.bank[5], sizeof was);
        for (i = 0; i < DRONE_BANK_NPARAM; i++)
            engine_controls.bank[5][i] = drone_bank_spec[i].start;
        engine_take(&taken, 0, 0, PANEL_BANK_WAVE);
        check("an LFO as it starts: all of its output, down and up", taken.bank_low[5] == -32767 && taken.bank_high[5] == 32767);
        engine_controls.bank[5][DRONE_BANK_RANGE] = 1;
        engine_controls.bank[5][DRONE_BANK_LEVEL] = 60;
        engine_controls.bank[5][DRONE_BANK_OFFSET] = DRONE_BANK_OFFSET_ZERO + 20;
        engine_take(&taken, 0, 0, PANEL_BANK_WAVE);
        check("up only, LEVEL 60 %, OFFSET +20 %: the model has it from 0.2 to 0.8, whatever LFO is shown",
              near(taken.bank_low[5] * 100 / 32767, 20) && near(taken.bank_high[5] * 100 / 32767, 80) && taken.bank_low[5] > 6000 && taken.bank_high[5] < 26500);
        memcpy(engine_controls.bank[5], was, sizeof was);
    }

    /* ---- the cables onto the shown LFO, and the LFO key held on its page (V0.33) ---- */
    m = bank_model();
    m.bank_used = 1u << 3;
    m.bank_out[3] = 32767;
    m.bank_out[4] = 16384;
    cable(m.bank_cables[1], KNOB_FROM_LFO + 3, 40);                   /* LFO 4 at its top: WIDTH 50 + 40 */
    cable(m.bank_cables[2], KNOB_FROM_LFO + 9, -20);                  /* LFO 10 at 0: LEVEL as it is */
    view_reset();
    view_show(&m);
    check("a cable moves WIDTH: its line at half, the arc its range 10 % .. 90 %, the dot at 90 %; a tall lilac mark for LFO 4",
          near(knob_line(1), 96) && arc_is(1, VIEW_YELLOW, 19, 173) && near(ring_dot(1), 173)
          && pixels_of(VIEW_LILAC, 92 - 23 + 3 * 4, 166, 3, 5) == 15 && pixels_of(VIEW_LILAC, 148 - 23 + 9 * 4, 166, 3, 5) == 15);
    check("and LEVEL, all up, from LFO 10 at 0 now: its arc 20 % down from the top, the dot at the top",
          arc_is(2, VIEW_YELLOW, 154, 192) && near(ring_dot(2), 192) && no_arc(0) && ring_dot(0) == -1);
    m.bank_set = PANEL_BANK_MORE;
    view_show(&m);
    check("the MORE layer with the same amounts on its second and third knobs: the SLEW, at 0, has LFO 4's arc and its dot 40 % up; two tall marks; none on the PHASE",
          no_arc(0) && !no_arc(1) && near(ring_dot(1), 77) && no_arc(3) && pixels_of(VIEW_LILAC, 0, 166, 240, 5) == 30 && as_if_drawn_again(&m));
    m.bank_set = PANEL_BANK_WAVE;
    view_show(&m);
    check("and back to WAVE: the marks again", pixels_of(VIEW_LILAC, 92 - 23 + 3 * 4, 166, 3, 5) == 15 && arc_is(1, VIEW_YELLOW, 19, 173) && as_if_drawn_again(&m));
    m.lfo_held = 1;
    m.bank_source = 3;
    m.amount_touched = PANEL_ENC_VALUES + 1;
    view_show(&m);
    check("the LFO key held: the path, LFO 4 in turquoise, then LFO 1 in yellow; no sets, no FREE, no tempo, no beat",
          pixels_of(VIEW_TURQUOISE, 8, 4, 70, 18) > 60 && pixels_of(VIEW_LILAC, 80, 4, 20, 18) > 10 && pixels_of(VIEW_YELLOW, 104, 4, 80, 18) > 60
          && pixels_of(VIEW_WHITE, 0, 4, 240, 18) == 0 && pixels_of(VIEW_LILAC, 190, 4, 42, 18) == 0);
    check("the dials: the range the source alone moves each value over, in turquoise, the knobs' lines on their values, its marks turquoise; no yellow",
          arc_is(1, VIEW_TURQUOISE, 19, 173) && near(knob_line(1), 96) && near(ring_dot(1), 173) && no_arc(0) && near(knob_line(0), 60)
          && no_arc(2) && ring_dot(2) == -1 && pixels_of(VIEW_YELLOW, 11, DIALS_TOP, 229, DIALS_H) == 0 /* the dials; the layers' squares are at their left */
          && pixels_of(VIEW_TURQUOISE, 92 - 23 + 3 * 4, 166, 3, 5) == 15 && pixels_of(VIEW_TURQUOISE, 36 - 23 + 3 * 4, 169, 3, 2) == 6);
    check("the names the knobs' amounts are on: WIDTH, turned last, in white", pixels_of(VIEW_WHITE, 66, 150, 52, 14) > 15 && pixels_of(VIEW_LILAC, 10, 150, 52, 14) > 15);
    check("the value line: WIDTH +40, no shape's name", pixels_of(VIEW_WHITE, 8, VIEW_BANK_VALUE_Y, 120, 14) > 60 && pixels_of(VIEW_LILAC, 120, VIEW_BANK_VALUE_Y, 112, 14) == 0);
    check("the row of the twelve LFOs: the source in the turquoise frame, the shown one in the yellow one", pixels_of(VIEW_TURQUOISE, 7 + 3 * 19, VIEW_BANK_ROW_Y, 19, 1) == 19
          && pixels_of(VIEW_YELLOW, 7, VIEW_BANK_ROW_Y, 19, 1) == 19 && as_if_drawn_again(&m));
    save(directory, "10_bank_layer");
    swing(&m, 3, 1, 100, 0);
    view_show(&m);
    check("the source goes up only: WIDTH's range is from its value up, 50 % .. 90 %", arc_is(1, VIEW_TURQUOISE, 96, 173) && as_if_drawn_again(&m));
    m.lfo_held = 0;
    view_show(&m);
    check("the key let go: the same range in yellow", arc_is(1, VIEW_YELLOW, 96, 173) && near(ring_dot(1), 173) && as_if_drawn_again(&m));
    swing(&m, 3, 0, 100, 0);
    m.lfo_held = 1;
    m.bank_source = 0;
    view_show(&m);
    check("the shown LFO as its own source: the turquoise frame on it", pixels_of(VIEW_TURQUOISE, 7, VIEW_BANK_ROW_Y, 19, 1) == 19
          && pixels_of(VIEW_YELLOW, 0, VIEW_BANK_ROW_Y, 240, 22) == 0 && pixels_off_the_faces(VIEW_TURQUOISE, 0, DIALS_TOP, 240, DIALS_H) == 0 && as_if_drawn_again(&m));
    m.bank_set = PANEL_BANK_LOOP;
    m.amount_touched = PANEL_ENC_MOVE;
    view_show(&m);
    check("held in the LOOP set: still the row of the twelve LFOs; the dials' names the LOOP set's", pixels_of(VIEW_TURQUOISE, 7, VIEW_BANK_ROW_Y, 19, 1) == 19
          && pixels_of(VIEW_WHITE, 66, 150, 166, 14) == 0 && as_if_drawn_again(&m));
    view_bank_value_text(text, &m);
    check("PRESETS turned last: nothing (it holds no amount here)", same(text, ""));
    m.lfo_held = 0;
    view_show(&m);
    check("the key let go: the LOOP row, the third layer's square in yellow, no turquoise", pixels_off_the_faces(VIEW_TURQUOISE, 0, 0, 240, 240) == 0
          && pixels_of(VIEW_YELLOW, 4, 133, 5, 5) == 25 && as_if_drawn_again(&m));
    m.bank_set = PANEL_BANK_WAVE;
    view_show(&m);
    check("and the WAVE set again: the row of the twelve LFOs", pixels_of(VIEW_YELLOW, 7, VIEW_BANK_ROW_Y, 19, 1) == 19 && as_if_drawn_again(&m));

    /* ---- the bank on the play page: the marks, the white dot, and the amounts while the LFO key is held ---- */
    m = bank_model();
    m.page = PANEL_PLAY;
    m.touched = PANEL_ENC_VALUES;
    m.style = STYLE_GLASS;
    m.freq = 50u * 128u + 40u;
    m.bank_lfo = 2;
    cable(m.banked_mod[PLAY_BANKED_TONE], KNOB_FROM_LFO + 2, 40);
    cable(m.banked_mod[PLAY_BANKED_GRIT], KNOB_FROM_LFO + 2, -60);
    cable(m.banked_mod[PLAY_BANKED_GRIT], KNOB_FROM_LFO + 7, 20);
    cable(m.banked_mod[PLAY_BANKED_FREQ], KNOB_FROM_LFO + 2, -12);
    view_reset();
    view_show(&m);
    check("under each dial, twelve marks: taller and lilac, an LFO with an amount on that knob; low and faint, none",
          pixels_of(VIEW_LILAC, 21, 166, 3, 5) == 15 && pixels_of(VIEW_FAINT, 13, 169, 3, 2) == 6 && pixels_of(VIEW_FAINT, 13, 166, 3, 3) == 0
          && pixels_of(VIEW_LILAC, 69, 166, 48, 5) == 0 && pixels_of(VIEW_FAINT, 69, 169, 48, 2) == 12 * 6
          && pixels_of(VIEW_LILAC, 148 - 23 + 2 * 4, 166, 3, 5) == 15 && pixels_of(VIEW_LILAC, 148 - 23 + 7 * 4, 166, 3, 5) == 15);
    check("LFOs on TONE and GRIT: their ranges in yellow; all at 0 now: the dots on the knobs' places; SPEED and LINK: none",
          arc_is(0, VIEW_YELLOW, 20, 174) && near(ring_dot(0), 97) && arc_is(2, VIEW_YELLOW, 0, 192) && near(ring_dot(2), 97)
          && no_arc(1) && ring_dot(1) == -1 && no_arc(3) && ring_dot(3) == -1);
    m.bank_out[2] = 32767;
    watch();
    view_show(&m);
    check("an LFO moves TONE up: the dot at the value now, the line where the knob is, and no more is drawn",
          near(ring_dot(0), 174) && near(knob_line(0), 97) && top_drawn >= DIALS_TOP && bottom_drawn <= 164);
    check("and GRIT down to 0: its dot at the start", near(ring_dot(2), 0));
    save(directory, "11_play_marks");
    watch();
    view_show(&m);
    check("the play page with the bank, nothing changed: nothing is drawn", draws == 0);
    m.bank_out[2] = 200;
    view_show(&m);
    check("the LFO near its middle: the dots on the knobs' places", near(ring_dot(0), 97) && near(ring_dot(2), 97));
    m.bank_out[2] = 32767;
    m.lfo_held = 1;
    view_show(&m);
    check("the LFO key held: LFO 3 in turquoise in the place of the style, its wave's name in lilac in the place of the frequency",
          pixels_of(VIEW_TURQUOISE, 56, 4, 80, 18) > 60 && pixels_of(VIEW_WHITE, 56, 4, 176, 18) == 0 && pixels_of(VIEW_LILAC, 160, 4, 72, 18) > 40
          && pixels_of(VIEW_WHITE, 8, 4, 40, 18) > 300);
    check("the dials: the range this LFO alone moves each knob over, in turquoise, with its dot; the knobs' lines stay; no yellow",
          arc_is(0, VIEW_TURQUOISE, 20, 174) && near(knob_line(0), 97) && near(ring_dot(0), 174) && arc_is(2, VIEW_TURQUOISE, 0, 192) && near(knob_line(2), 97)
          && near(ring_dot(2), 0) && no_arc(1) && near(knob_line(1), 97) /* the SPEED, at its middle */ && ring_dot(1) == -1 && no_arc(3) && near(knob_line(3), 0)
          && pixels_of(VIEW_YELLOW, 11, DIALS_TOP, 229, DIALS_H) == 0 /* the dials; the layers' squares are at their left */);
    check("its marks are turquoise under each dial", pixels_of(VIEW_TURQUOISE, 21, 166, 3, 5) == 15 && pixels_of(VIEW_TURQUOISE, 77, 169, 3, 2) == 6
          && pixels_of(VIEW_TURQUOISE, 69, 166, 48, 3) == 0);
    check("the value line: the knob's name and the signed amount", pixels_of(VIEW_WHITE, 8, 174, 120, 14) > 60);
    check("the row of the twelve LFOs in the links' band, the turquoise frame on the current one", pixels_of(VIEW_TURQUOISE, 7 + 2 * 19, 190, 19, 1) == 19
          && pixels_of(VIEW_TURQUOISE, 7 + 2 * 19, 210, 19, 1) == 19 && pixels_of(VIEW_TURQUOISE, 0, 211, 240, 1) == 0 && pixels_of(VIEW_LILAC, 8, 192, 224, 7) > 60
          && pixels_of(VIEW_WHITE, BOX_X(0), 212, BOX_W, 18) > BOX_FILLED);
    save(directory, "11_play_amounts");
    view_amount_line_text(text, &m);
    check("TONE +40", same(text, "TONE +40"));
    m.amount_touched = PANEL_ENC_MOVE;
    view_amount_line_text(text, &m);
    check("PRESETS: FREQ -12", same(text, "FREQ -12"));
    m.amount_touched = PANEL_ENC_KIND;
    view_amount_line_text(text, &m);
    check("ALGORITHM, no amount: STYLE +0", same(text, "STYLE +0"));
    m.amount_touched = PANEL_ENC_VALUES + 1;
    view_amount_line_text(text, &m);
    check("KNOB2, no amount: SPEED +0", same(text, "SPEED +0"));
    {   /* an LFO on the SPEED: its dial has the range, as any knob's */
        view_model_t sped = m;
        sped.lfo_held = 0;
        cable(sped.banked_mod[PLAY_BANKED_SPEED], KNOB_FROM_LFO + 7, 25);    /* LFO 8, -1 .. 1: a quarter of the knob's range each way of its middle */
        sped.bank_out[7] = 32767;
        view_show(&sped);
        check("an LFO on the SPEED, 25: its range a quarter of the dial each way of the knob's line, the dot where it has it now, its mark",
              arc_is(1, VIEW_YELLOW, 49, 145) && near(ring_dot(1), 145) && near(knob_line(1), 97)
              && pixels_of(VIEW_LILAC, 69 + 7 * 4, 166, 3, 5) == 15 && as_if_drawn_again(&sped));
        view_show(&m);
    }
    {   /* ALGORITHM is the amount onto the STYLE: no dial has it, the value line shows it */
        view_model_t styled = m;
        styled.amount_touched = PANEL_ENC_KIND;
        cable(styled.banked_mod[PLAY_BANKED_STYLE], KNOB_FROM_LFO + 2, 40);
        view_show(&styled);
        view_amount_line_text(text, &styled);
        check("an LFO on the STYLE, 40: STYLE +40 on the value line, no dial's name in white, and no dial has an arc for it",
              same(text, "STYLE +40") && pixels_of(VIEW_WHITE, 8, 174, 120, 14) > 60 && pixels_of(VIEW_WHITE, 0, 150, 240, 14) == 0
              && no_arc(1) && ring_dot(1) == -1 && as_if_drawn_again(&styled));
        view_show(&m);
    }
    m.bank_lfo = 7;
    view_show(&m);
    check("another LFO: its range on GRIT only, 20 each way; its marks", pixels_of(VIEW_TURQUOISE, 148 - 23 + 7 * 4, 166, 3, 5) == 15 && no_arc(0)
          && arc_is(2, VIEW_TURQUOISE, 58, 135) && near(ring_dot(2), 97) && pixels_of(VIEW_TURQUOISE, 7 + 7 * 19, 190, 19, 1) == 19);
    m.lfo_held = 0;
    view_show(&m);
    check("the key let go: the page as before, no turquoise left but the scene's own", scene_shown(m.style) && pixels_off_the_faces(VIEW_TURQUOISE, 0, 0, 240, 30) == 0
          && pixels_off_the_faces(VIEW_TURQUOISE, 0, 92, 240, 148) == 0 && pixels_of(VIEW_WHITE, 56, 4, 60, 18) > 60
          && pixels_of(VIEW_NIGHT, 0, 190, 240, 22) == 240 * 22 && near(ring_dot(0), 174) && arc_is(0, VIEW_YELLOW, 20, 174));
    swing(&m, 2, 1, 100, 0);
    watch();
    view_show(&m);
    check("LFO 3 goes up only (0 .. 1): TONE's range is from the knob's place up, not below it; GRIT's, upside down, from it down, "
          "with LFO 8's 20 each way; only the dials and their names are drawn again",
          arc_is(0, VIEW_YELLOW, 97, 174) && near(ring_dot(0), 174) && arc_is(2, VIEW_YELLOW, 0, 135)
          && draws > 0 && top_drawn >= DIALS_TOP && bottom_drawn <= 164 && as_if_drawn_again(&m));
    swing(&m, 2, 0, 50, -50);
    m.bank_out[2] = -32767;
    view_show(&m);
    check("LFO 3 goes from -1 to 0 (LEVEL 50 %, OFFSET -50 %): TONE's range is from below the knob's place up to it, not above it",
          arc_is(0, VIEW_YELLOW, 20, 97) && near(ring_dot(0), 20) && near(knob_line(0), 97) && as_if_drawn_again(&m));
    m.lfo_held = 1;
    m.bank_lfo = 2;
    view_show(&m);
    check("the LFO key held: the same range in turquoise", arc_is(0, VIEW_TURQUOISE, 20, 97) && near(ring_dot(0), 20) && as_if_drawn_again(&m));
    save(directory, "11_play_range");
    m.lfo_held = 0;
    m.layer = 1;
    cable(m.banked_mod[PLAY_BANKED_FREQ], KNOB_FROM_LFO + 2, 100);   /* LFO 3, -1 .. 0 here, onto the FREQ: an octave down at its bottom */
    m.freq = 60u * 128u;
    m.bank_out[2] = -32767;
    view_show(&m);
    check("the second layer: the FREQ's dial has the range the LFO moves the frequency over, an octave down from the knob's place, and the dot at "
          "its bottom; SPEED takes no LFO: no arc, no marks under it",
          near(knob_line(0), 91) && arc_is(0, VIEW_YELLOW, 73, 91) && near(ring_dot(0), 73) && no_arc(1) && ring_dot(1) == -1
          && pixels_of(VIEW_LILAC, 69, 166, 48, 5) == 0 && pixels_of(VIEW_FAINT, 69, 166, 48, 5) == 0
          && pixels_of(VIEW_LILAC, 21, 166, 3, 5) == 15 && as_if_drawn_again(&m));
    m.lfo_held = 1;
    m.amount_touched = PANEL_ENC_VALUES;
    view_show(&m);
    view_amount_line_text(text, &m);
    check("the LFO key held there: KNOB1 is the amount onto the FREQ, its range in turquoise", same(text, "FREQ +100") && arc_is(0, VIEW_TURQUOISE, 73, 91)
          && pixels_of(VIEW_WHITE, 10, 150, 52, 14) > 15 && as_if_drawn_again(&m));
    m.amount_touched = PANEL_ENC_VALUES + 1;
    view_amount_line_text(text, &m);
    check("KNOB2 (SPEED) holds no amount there: nothing on the line", same(text, ""));
    save(directory, "11_play_freq");
    m.layer = 0;
    cable(m.banked_mod[PLAY_BANKED_FREQ], KNOB_FROM_LFO + 2, -12);
    m.amount_touched = PANEL_ENC_VALUES;
    m.lfo_held = 0;
    view_show(&m);

    /* ---- EDIT's menu: a box over the play page, four actions, the chosen one in yellow with a marker ---- */
    {
        view_model_t e = bank_model();
        static uint16_t page_before[240][240];
        uint32_t row;
        e.page = PANEL_PLAY;
        e.touched = PANEL_ENC_VALUES;
        e.style = STYLE_GLASS;
        e.freq = 50u * 128u + 40u;
        e.selected = 1;
        view_reset();
        view_show(&e);
        memcpy(page_before, screen, sizeof screen);
        e.edit_open = 1;
        e.edit_voice = 1;
        e.edit_choice = PANEL_EDIT_RANDOM_VOICE;
        view_show(&e);
        check("the menu: a dark violet box in the middle with a thin lilac frame",
              pixels_of(VIEW_LILAC, VIEW_EDIT_X, VIEW_EDIT_Y, VIEW_EDIT_W, 1) == VIEW_EDIT_W
              && pixels_of(VIEW_LILAC, VIEW_EDIT_X, VIEW_EDIT_Y + VIEW_EDIT_H - 1u, VIEW_EDIT_W, 1) == VIEW_EDIT_W
              && pixels_of(VIEW_LILAC, VIEW_EDIT_X, VIEW_EDIT_Y, 1, VIEW_EDIT_H) == VIEW_EDIT_H
              && pixels_of(VIEW_LILAC, VIEW_EDIT_X + VIEW_EDIT_W - 1u, VIEW_EDIT_Y, 1, VIEW_EDIT_H) == VIEW_EDIT_H
              && VIEW_EDIT_X + VIEW_EDIT_W / 2u == 120u && VIEW_EDIT_Y + VIEW_EDIT_H / 2u == 120u);
        check("the title in white: EDIT OP2, the selected voice's", pixels_of(VIEW_WHITE, VIEW_EDIT_X + 2, VIEW_EDIT_Y + 2, VIEW_EDIT_W - 4, 26) > 60
              && pixels_of(VIEW_WHITE, VIEW_EDIT_X + 2, VIEW_EDIT_Y + 30, VIEW_EDIT_W - 4, VIEW_EDIT_H - 32) == 0);
        {   /* the title says the voice: another voice, another picture, in the same place */
            static uint16_t title_op2[26][VIEW_EDIT_W];
            uint32_t y;
            int same_title = 1;
            for (y = 0; y < 26; y++)
                memcpy(title_op2[y], &screen[VIEW_EDIT_Y + 2 + y][VIEW_EDIT_X + 2], sizeof title_op2[y]);
            e.edit_voice = 2;
            view_show(&e);
            for (y = 0; y < 26; y++)
                same_title &= !memcmp(title_op2[y], &screen[VIEW_EDIT_Y + 2 + y][VIEW_EDIT_X + 2], sizeof title_op2[y]);
            check("the title is of the voice: OP3's is not OP2's", !same_title && pixels_of(VIEW_WHITE, VIEW_EDIT_X + 2, VIEW_EDIT_Y + 2, VIEW_EDIT_W - 4, 26) > 60);
            e.edit_voice = 1;
            view_show(&e);
        }
        for (row = 0; row < PANEL_EDIT_NACTION; row++) {
            uint32_t y = VIEW_EDIT_ROWS_Y + row * VIEW_EDIT_ROW_STEP;
            check("the chosen action: a filled yellow marker at its left and its name in yellow; the others: no marker, lilac names",
                  (row == PANEL_EDIT_RANDOM_VOICE) == (pixels_of(VIEW_YELLOW, VIEW_EDIT_X + 8, y + 3, 8, 8) == 64)
                  && (row == PANEL_EDIT_RANDOM_VOICE) == (pixels_of(VIEW_YELLOW, VIEW_EDIT_X + 24, y, 140, 14) > 30)
                  && (row != PANEL_EDIT_RANDOM_VOICE) == (pixels_of(VIEW_LILAC, VIEW_EDIT_X + 24, y, 140, 14) > 30)
                  && pixels_of(VIEW_LILAC, VIEW_EDIT_X + 24, y, 140, 14) * (row == PANEL_EDIT_RANDOM_VOICE) == 0);
        }
        check("the last line: small and lilac", pixels_of(VIEW_LILAC, VIEW_EDIT_X + 8, VIEW_EDIT_HINT_Y, VIEW_EDIT_W - 16, 7) > 40
              && font_text_width(PANEL_EDIT_HINT, 1) <= VIEW_EDIT_W - 16u);
        save(directory, "12_edit_menu");
        e.edit_choice = PANEL_EDIT_RESET_LFO;
        view_show(&e);
        check("the choice moves: the marker and the yellow name are on the third line, none on the first",
              pixels_of(VIEW_YELLOW, VIEW_EDIT_X + 8, VIEW_EDIT_ROWS_Y + 2u * VIEW_EDIT_ROW_STEP + 3u, 8, 8) == 64
              && pixels_of(VIEW_YELLOW, VIEW_EDIT_X + 6, VIEW_EDIT_ROWS_Y, VIEW_EDIT_W - 12, 14) == 0
              && pixels_of(VIEW_YELLOW, VIEW_EDIT_X + 24, VIEW_EDIT_ROWS_Y + 2u * VIEW_EDIT_ROW_STEP, 140, 14) > 30);
        e.edit_choice = PANEL_EDIT_SET_VOICE;
        view_show(&e);
        check("the last action is chosen on the last line", pixels_of(VIEW_YELLOW, VIEW_EDIT_X + 8, VIEW_EDIT_ROWS_Y + 3u * VIEW_EDIT_ROW_STEP + 3u, 8, 8) == 64
              && pixels_of(VIEW_YELLOW, VIEW_EDIT_X + 2, VIEW_EDIT_ROWS_Y + 2u * VIEW_EDIT_ROW_STEP, VIEW_EDIT_W - 4, 14) == 0);
        watch();
        view_show(&e);
        check("nothing changed: nothing is drawn", draws == 0);
        e.knob[PLAY_TONE] = 120;                /* the page behind is not drawn while the menu is open */
        e.freq = 70u * 128u;
        watch();
        view_show(&e);
        check("the page under the menu changes: nothing is drawn over the menu", draws == 0);
        e.edit_open = 0;
        e.knob[PLAY_TONE] = play_knob_spec[PLAY_TONE].start;
        e.freq = 50u * 128u + 40u;
        view_show(&e);
        check("the menu closed: the page is whole again, as it was", !memcmp(page_before, screen, sizeof screen) && as_if_drawn_again(&e));
        e.freq = 70u * 128u;
        e.edit_open = 1;
        view_show(&e);
        e.edit_open = 0;
        view_show(&e);
        check("and with the page changed while the menu was open: the page as it is now", as_if_drawn_again(&e));
    }

    /* ---- the SEL page: the tempo, the global key, the version and the load ---- */
    {
        static const char *const roots[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        static const char *const modes[7] = { "IONIAN", "DORIAN", "PHRYGIAN", "LYDIAN", "MIXOLYD", "AEOLIAN", "LOCRIAN" };
        static const char *const scales[4] = { "MAJOR", "HARM MIN", "MELO MIN", "OFF" };
        view_model_t sel = bank_model(), before;
        uint32_t k, n, fits = 1, same_texts = 1;
        char want[32];
        sel.page = PANEL_SEL;
        sel.tempo = 120;
        sel.key_mode = 1;
        sel.touched = PANEL_ENC_VALUES;
        view_sel_value_text(text, &sel);
        check("the SEL page, KNOB1 turned last: the tempo, TEMPO 120 BPM", same(text, "TEMPO 120 BPM"));
        sel.touched = PANEL_ENC_VALUES + 1;
        for (k = 0; k < 12u; k++) {
            sel.key_root = (uint8_t)k;
            view_sel_value_text(text, &sel);
            view_put(view_put(want, "ROOT "), roots[k]);
            same_texts &= same(text, want);
        }
        check("ROOT: C, C#, D, D#, E, F, F#, G, G#, A, A#, B", same_texts);
        sel.touched = PANEL_ENC_VALUES + 2;
        for (k = 0, same_texts = 1; k < 4u; k++) {
            sel.key_scale = (uint8_t)k;
            view_sel_value_text(text, &sel);
            view_put(view_put(want, "SCALE "), scales[k]);
            same_texts &= same(text, want);
        }
        check("SCALE: MAJOR, HARM MIN, MELO MIN, and OFF", same_texts && DRONE_SCALE_OFF == 3);
        sel.touched = PANEL_ENC_VALUES + 3;
        sel.key_scale = DRONE_SCALE_MAJOR;
        for (k = 1, same_texts = 1; k <= 7u; k++) {
            sel.key_mode = (uint8_t)k;
            view_sel_value_text(text, &sel);
            view_put(view_put(want, "MODE "), modes[k - 1u]);
            same_texts &= same(text, want);
        }
        check("MODE on MAJOR: the mode's name, IONIAN, DORIAN, PHRYGIAN, LYDIAN, MIXOLYD, AEOLIAN, LOCRIAN", same_texts);
        sel.key_scale = DRONE_SCALE_HARMONIC;
        sel.key_mode = 3;
        view_sel_value_text(text, &sel);
        check("on the two minors: MODE 3", same(text, "MODE 3"));
        sel.key_scale = DRONE_SCALE_MELODIC;
        sel.key_mode = 7;
        view_sel_value_text(text, &sel);
        check("MELO MIN, mode 7: MODE 7", same(text, "MODE 7"));
        for (k = 0; k < 256u; k += 5u)             /* any value the memory has: a line that fits the page's 224 px, and a column's text that fits 52 */
            for (n = PANEL_ENC_VALUES; n < PANEL_ENC_VALUES + 4u; n++) {
                sel.key_root = (uint8_t)k;
                sel.key_scale = (uint8_t)(k >> 1);
                sel.key_mode = (uint8_t)(k >> 2);
                sel.touched = (uint8_t)n;
                sel.tempo = (uint16_t)(k * 3u);
                view_sel_value_text(text, &sel);
                fits &= font_text_width(text, 2) <= 224u && text[0] != 0;
                view_sel_list_text(text, &sel, n - PANEL_ENC_VALUES);
                fits &= font_text_width(text, 1) <= 52u && (n == PANEL_ENC_VALUES || text[0] != 0);
            }
        check("any key, any tempo: the value line and each column's text fit, and are not empty", fits);

        /* the page: the title and the version and the load at the top, the tempo's dial, the three lists as names, the value line, the voices' boxes */
        sel = bank_model();
        sel.page = PANEL_SEL;
        sel.tempo = 120;
        sel.key_root = 7;
        sel.key_scale = DRONE_SCALE_HARMONIC;
        sel.key_mode = 3;
        sel.touched = PANEL_ENC_VALUES + 1;
        sel.load_percent = 31;
        cable(sel.tempo_mod, KNOB_FROM_LFO + 5, 50);
        sel.bank_source = 3;
        view_reset();
        view_show(&sel);
        check("the SEL page's top: SEL in yellow at the left, the version and the load in white; no voice's box", pixels_of(VIEW_YELLOW, 8, 4, 44, 18) > 40
              && pixels_of(VIEW_WHITE, 56, 4, 176, 18) > 100 && pixels_of(VIEW_WHITE, 8, 4, 44, 18) == 0);
        check("KNOB1 is the TEMPO, a dial: its line 110 of 290 up, no arc, its BPM under it in lilac; the marks of the LFOs that have an amount on it", near(knob_line(0), 73) && no_arc(0)
              && pixels_of(VIEW_LILAC, 8, 150, 52, 14) > 20 && pixels_of(VIEW_LILAC, 13 + 4 * 5, 166, 3, 5) == 15 && pixels_of(VIEW_LILAC, 13 + 4 * 4, 166, 3, 5) == 0);
        check("KNOB2, KNOB3 and KNOB4 are dials too, each at its list's place (G: 7 of 11; HARM MIN: 2 of 3, after OFF and MAJOR; mode 3: 2 of 6), the name of the one turned last in white (ROOT)",
              contour_of(0) && contour_of(1) && contour_of(2) && contour_of(3) && near(knob_line(1), 192 * 7 / 11) && near(knob_line(2), 192 * 2 / 3) && near(knob_line(3), 192 * 2 / 6)
              && pixels_of(VIEW_WHITE, 66, 150, 52, 14) > 15 && pixels_of(VIEW_LILAC, 122, 150, 52, 14) > 15 && pixels_of(VIEW_LILAC, 178, 150, 52, 14) > 15);
        check("above the dials, the tempo and the key in large: 120 BPM in white, G HARM MIN and MODE 3 in lilac",
              pixels_of(VIEW_WHITE, 8, 30, 224, 21) > 150 && pixels_of(VIEW_LILAC, 8, 58, 224, 14) > 100 && pixels_of(VIEW_LILAC, 8, 80, 224, 14) > 60);
        before = sel;
        before.key_scale = DRONE_SCALE_OFF;
        view_show(&before);
        check("SCALE OFF: SCALE OFF in the key's place and no MODE under it; its dial at the start", pixels_of(VIEW_LILAC, 8, 58, 224, 14) > 60 && pixels_of(VIEW_LILAC, 8, 80, 224, 14) == 0
              && near(knob_line(2), 0) && as_if_drawn_again(&before));
        view_show(&sel);
        check("and back on HARM MIN: the key and the MODE again", pixels_of(VIEW_LILAC, 8, 80, 224, 14) > 60 && as_if_drawn_again(&sel));
        watch();
        view_show(&sel);
        check("the SEL page shown again with nothing new: nothing is drawn (no flicker)", draws == 0);
        check("the value line: ROOT G, the whole width; the voices' boxes below", pixels_of(VIEW_WHITE, 8, 174, 224, 14) > 40 && pixels_of(VIEW_WHITE, BOX_X(0), 212, BOX_W, 18) > BOX_FILLED
              && as_if_drawn_again(&sel));
        save(directory, "9j_sel_page");
        save(directory, "6_info");               /* the website's page asks for this name (RELEASING.md): the version and the load, which the SEL page shows now (it was SEL held on the play page) */
        before = sel;
        sel.key_root = 8;
        watch();
        view_show(&sel);
        check("ROOT turned a click: its dial, the key's large line and the value line are drawn again, not the top line", draws > 0 && top_drawn >= 58 && bottom_drawn <= 188 && as_if_drawn_again(&sel));
        sel.load_percent = 60;
        watch();
        view_show(&sel);
        check("the load changed: its own place at the top's right (SEL and the version are not drawn again), and the thin line at the bottom", draws > 0 && draws < 80 && bottom_drawn >= 238
              && as_if_drawn_again(&sel));
        sel.tempo = 300;
        sel.touched = PANEL_ENC_VALUES;
        view_show(&sel);
        check("the tempo at 300: its line at the end, its name in white, TEMPO 300 BPM on the value line", near(knob_line(0), 192) && pixels_of(VIEW_WHITE, 8, 150, 52, 14) > 15
              && pixels_of(VIEW_WHITE, 8, 174, 224, 14) > 100 && as_if_drawn_again(&sel));
        sel.tempo = 10;
        view_show(&sel);
        check("at 10: at the start", near(knob_line(0), 0) && as_if_drawn_again(&sel));
        sel.tempo = 120;
        sel.lfo_held = 1;
        sel.amount_touched = PANEL_ENC_VALUES;
        cable(sel.tempo_mod, KNOB_FROM_LFO + 3, 40);
        cable(sel.tempo_mod, KNOB_FROM_LFO + 5, 0);
        view_show(&sel);
        view_sel_value_text(text, &sel);
        check("the LFO key held: the value line is TEMPO +40 (the source's amount)", same(text, "TEMPO +40"));
        check("the top line is the path, LFO 4 in turquoise to the tempo in lilac; the row of the twelve LFOs, the source in the turquoise frame; the mark of the source turquoise",
              pixels_of(VIEW_TURQUOISE, 8, 4, 70, 18) > 60 && pixels_of(VIEW_LILAC, 80, 4, 150, 18) > 30 && pixels_of(VIEW_WHITE, 0, 4, 240, 18) == 0
              && pixels_of(VIEW_TURQUOISE, 7 + 3 * 19, VIEW_LINKS_Y, 19, 1) == 19 && pixels_of(VIEW_TURQUOISE, 13 + 4 * 3, 166, 3, 5) == 15
              && pixels_of(VIEW_YELLOW, 0, VIEW_LINKS_Y, 240, 22) == 0 && as_if_drawn_again(&sel));
        save(directory, "9k_sel_lfo_held");
        sel.lfo_held = 0;
        view_show(&sel);
        check("the key let go: the page as before, the row of the LFOs gone", pixels_of(VIEW_YELLOW, 8, 4, 44, 18) > 40 && pixels_of(VIEW_TURQUOISE, 0, VIEW_LINKS_Y, 240, 22) == 0
              && as_if_drawn_again(&sel));
        sel.page = PANEL_PLAY;
        view_show(&sel);
        sel.page = PANEL_SEL;
        view_show(&sel);
        check("from the play page to the SEL page and back: as if drawn at once", as_if_drawn_again(&sel));
        (void)before;
    }

    {   /* the kick's page (OP6): drawn once, then shown again with nothing new it draws nothing, on either layer and with the LFO key held */
        view_model_t k = plain();
        uint32_t n;
        k.page = PANEL_KICK;
        k.selected = PANEL_KICK_OP;
        k.voices_heard = 7 | 1u << MIXER_KICK;
        for (n = 0; n < DRONE_KICK_NKNOB; n++)
            k.kick_knob[n] = drone_kick_spec[n].start;
        k.touched = PANEL_ENC_VALUES + 1u;
        view_reset();
        view_show(&k);
        view_kick_value_text(text, &k);
        check("the kick's page: OP6 in the white box, BODY 50% on the value line, its box (the sixth) with the yellow mark",
              same(text, "BODY 50%") && pixels_of(VIEW_WHITE, 8, 4, 40, 18) > 300 && pixels_of(VIEW_YELLOW, BOX_X(5), 232, BOX_W, 4) == BOX_W * 4
              && pixels_of(VIEW_YELLOW, 0, 232, BOX_X(5), 4) == 0);
        check("its top line: KICK, and SEQ at the right in lilac, a hint of where its hits are set (no TRIG now)", pixels_of(VIEW_WHITE, 56, 6, 60, 14) == (int)(4u * glyph_pixels("KICK"))
              && pixels_of(VIEW_LILAC, 232 - (int)font_text_width("SEQ", 2), 6, (int)font_text_width("SEQ", 2), 14) == (int)(4u * glyph_pixels("SEQ")));
        save(directory, "9m_kick");
        watch();
        view_show(&k);
        check("the kick's page shown again with nothing new: nothing is drawn", draws == 0);
        check("its first layer has the kick's scene", scene_shown(SCENE_KICK));
        k.kick_knob[DRONE_KICK_BODY] ^= 16u;
        cover_the_scene();
        view_show(&k);
        check("a knob turned: the scene stays, not a pixel of its place is drawn", pixels_of(SENTINEL, 8, 30, 224, 62) == 224 * 62);
        k.kick_layer = 1;
        k.touched = PANEL_ENC_VALUES;
        view_show(&k);
        check("its second layer has the cuts' curve there, all of the place drawn", !scene_shown(SCENE_KICK) && pixels_of(SENTINEL, 8, 30, 224, 62) == 0);
        k.kick_layer = 0;
        view_show(&k);
        check("back on the first: the scene", scene_shown(SCENE_KICK));
        k.kick_layer = 1;
        view_show(&k);
        watch();
        view_show(&k);
        check("its second layer: shown again, nothing is drawn", draws == 0 && as_if_drawn_again(&k));
        k.lfo_held = 1;
        k.amount_touched = PANEL_ENC_VALUES + 3u;
        cable(k.kick_mod[DRONE_KICK_LPQ], KNOB_FROM_LFO + 2, 40);
        k.bank_lfo = 2;
        view_show(&k);
        watch();
        view_show(&k);
        check("the LFO key held: shown again, nothing is drawn", draws == 0 && as_if_drawn_again(&k));
    }

    {   /* the kick has four knobs on each layer: layer 1 CLICK, BODY, TEXTURE, DRIVE; layer 2 HP, LP, HPQ, LPQ. None is empty: each has a dial, a name and its marks */
        view_model_t k = plain();
        uint32_t n;
        int names_ok = 1, marks_ok;
        k.page = PANEL_KICK;
        k.selected = PANEL_KICK_OP;
        k.voices_heard = 7 | 1u << MIXER_KICK;
        for (n = 0; n < DRONE_KICK_NKNOB; n++)
            k.kick_knob[n] = drone_kick_spec[n].start;
        cable(k.kick_mod[DRONE_KICK_DRIVE], KNOB_FROM_LFO + 2, 40);        /* the amounts of the knob at KNOB4 of layer 1, and of the one at KNOB3 of it */
        cable(k.kick_mod[DRONE_KICK_TEXTURE], KNOB_FROM_LFO + 5, -30);
        cable(k.kick_mod[DRONE_KICK_LPQ], KNOB_FROM_LFO + 3, 10);          /* and of the knob at KNOB4 of layer 2 */
        k.touched = PANEL_ENC_VALUES + 3u;              /* DRIVE turned last, on the first layer */
        view_reset();
        view_show(&k);
        view_kick_value_text(text, &k);
        for (n = 0; n < 4u; n++)
            names_ok &= knob_line(n) != -1 && pixels_of(n == 3u ? VIEW_WHITE : VIEW_LILAC, 10 + 56 * (int)n, 150, 52, 14) > 20;
        check("layer 1: CLICK, BODY, TEXTURE and DRIVE named under their dials, the turned one's (KNOB4, DRIVE) in white, DRIVE 0% on the value line",
              names_ok && same(text, "DRIVE 0%") && as_if_drawn_again(&k));
        marks_ok = pixels_of(VIEW_NIGHT, 181, VIEW_MARKS_Y - 5, 47, 5) < 47 * 5;
        check("DRIVE's amount on LFO 3 is a mark under its dial; TEXTURE's under its own", marks_ok && pixels_of(VIEW_NIGHT, 125, VIEW_MARKS_Y - 5, 47, 5) < 47 * 5);
        save(directory, "9m_kick_layer1");
        k.kick_knob[DRONE_KICK_DRIVE] = 127;
        view_show(&k);
        view_kick_value_text(text, &k);
        check("DRIVE turned to its end: DRIVE 100%, the dial at its end", same(text, "DRIVE 100%") && near(knob_line(3), 192) && as_if_drawn_again(&k));
        k.touched = PANEL_ENC_VALUES + 2u;
        view_show(&k);
        view_kick_value_text(text, &k);
        check("TEXTURE turned last: TEXTURE 50% on the value line", same(text, "TEXTURE 50%") && as_if_drawn_again(&k));
        k.lfo_held = 1;
        k.bank_lfo = 5;
        k.amount_touched = PANEL_ENC_VALUES + 2u;
        view_show(&k);
        view_kick_value_text(text, &k);
        check("the LFO key held, TEXTURE's amount turned: TEXTURE -30 on the line", same(text, "TEXTURE -30") && as_if_drawn_again(&k));
        save(directory, "9m_kick_layer1_lfo");
        k.bank_lfo = 2;
        k.amount_touched = PANEL_ENC_VALUES + 3u;
        view_show(&k);
        view_kick_value_text(text, &k);
        check("the LFO key held, DRIVE's amount at KNOB4 of layer 1: DRIVE +40 on the line, its dial drawn", same(text, "DRIVE +40") && knob_line(3) != -1 && as_if_drawn_again(&k));
        k.kick_layer = 1;
        k.bank_lfo = 3;
        view_show(&k);
        view_kick_value_text(text, &k);
        check("layer 2: KNOB4 is LPQ: LPQ +10 on the line, its dial drawn, and none of DRIVE's marks left", same(text, "LPQ +10") && knob_line(3) != -1
              && pixels_of(VIEW_NIGHT, 181, VIEW_MARKS_Y - 5, 47, 5) < 47 * 5 && as_if_drawn_again(&k));
        k.lfo_held = 0;
        k.touched = PANEL_ENC_VALUES + 3u;
        view_show(&k);
        view_kick_value_text(text, &k);
        check("and without the key, LPQ -3DB (no resonance)", same(text, "LPQ -3DB") && as_if_drawn_again(&k));
    }

    {   /* the kick's second layer: HP, LP, HPQ, LPQ; the picture is the curve of both cuts (as the DJ filter page's), no padlock */
        view_model_t k = plain();
        uint32_t n;
        int flat_ok, bends_ok, down_ok;
        k.page = PANEL_KICK;
        k.selected = PANEL_KICK_OP;
        k.voices_heard = 7 | 1u << MIXER_KICK;
        k.kick_layer = 1;
        for (n = 0; n < DRONE_KICK_NKNOB; n++)
            k.kick_knob[n] = drone_kick_spec[n].start;
        cable(k.kick_mod[DRONE_KICK_HP], KNOB_FROM_LFO + 4, 20);
        cable(k.kick_mod[DRONE_KICK_LP], KNOB_FROM_LFO + 4, 20);
        k.touched = PANEL_ENC_VALUES;
        view_reset();
        view_show(&k);
        view_kick_value_text(text, &k);
        flat_ok = pixels_of(VIEW_YELLOW, 16, 38, 208, 20) == 2 * 208 && pixels_of(VIEW_YELLOW, 16, 58, 208, 26) == 0;     /* a line, two pixels thick, a quarter of the way down */
        check("layer 2, HP at 0 and LP open: HP OFF on the line, KNOB1 at its start, its curve a flat line, no padlock", same(text, "HP OFF") && near(knob_line(0), 0) && flat_ok
              && pixels_of(VIEW_WHITE, 12, 34, 9, 11) == 0 && as_if_drawn_again(&k));
        check("its names: HP, LP, HPQ, LPQ, each with its dial; LP at its end (open)", pixels_of(VIEW_WHITE, 10, 150, 52, 14) > 10 && pixels_of(VIEW_LILAC, 66, 150, 52, 14) > 10
              && pixels_of(VIEW_LILAC, 122, 150, 52, 14) > 20 && pixels_of(VIEW_LILAC, 178, 150, 52, 14) > 20 && knob_line(1) != -1 && near(knob_line(1), 192)
              && knob_line(2) != -1 && knob_line(3) != -1);
        save(directory, "9m_kick_hp_off");
        k.kick_knob[DRONE_KICK_HP] = 33;
        view_show(&k);
        view_kick_value_text(text, &k);
        bends_ok = pixels_of(VIEW_YELLOW, 16, 58, 40, 26) > 0 && pixels_of(VIEW_YELLOW, 190, 38, 34, 20) > 0;       /* it falls to the left and is level at the right */
        check("HP turned to 33: the cut in Hz on the line, the knob a quarter of the way, the curve down at the left, no padlock", same(text, "HP 120 HZ") && near(knob_line(0), 50)
              && bends_ok && pixels_of(VIEW_WHITE, 12, 34, 9, 11) == 0 && as_if_drawn_again(&k));
        save(directory, "9m_kick_hp");
        k.kick_knob[DRONE_KICK_HP] = 127;
        view_show(&k);
        view_kick_value_text(text, &k);
        check("HP at 127: 20 kHz, the knob at its end", same(text, "HP 20 KHZ") && near(knob_line(0), 192) && as_if_drawn_again(&k));
        k.kick_knob[DRONE_KICK_HP] = 0;
        k.touched = PANEL_ENC_VALUES + 1u;
        view_show(&k);
        view_kick_value_text(text, &k);
        check("LP open (127): LP OFF on the line, the curve flat", same(text, "LP OFF") && flat_ok && pixels_of(VIEW_YELLOW, 16, 38, 208, 20) == 2 * 208 && as_if_drawn_again(&k));
        k.kick_knob[DRONE_KICK_LP] = 126;
        view_show(&k);
        view_kick_value_text(text, &k);
        check("LP one place from open: not OFF, its frequency in Hz (as HP's), the curve bends down at the right edge", !strncmp(text, "LP ", 3) && strcmp(text, "LP OFF") && same(text, "LP 19 KHZ")
              && as_if_drawn_again(&k));
        k.kick_knob[DRONE_KICK_LP] = 33;
        view_show(&k);
        view_kick_value_text(text, &k);
        bends_ok = pixels_of(VIEW_YELLOW, 190, 58, 34, 26) > 0 && pixels_of(VIEW_YELLOW, 16, 38, 40, 20) > 0;        /* it falls to the right and is level at the left */
        check("LP turned to 33: the cut in Hz on the line (the same law as HP's), the knob a quarter of the way, the curve down at the right", same(text, "LP 120 HZ") && near(knob_line(1), 50)
              && bends_ok && as_if_drawn_again(&k));
        save(directory, "9m_kick_lp");
        k.kick_knob[DRONE_KICK_LP] = 0;
        view_show(&k);
        view_kick_value_text(text, &k);
        check("LP at 0: 20 Hz, the knob at its start", same(text, "LP 20 HZ") && near(knob_line(1), 0) && as_if_drawn_again(&k));
        {   /* near LP's open end the engine takes less of LPQ: the curve shows that, the line says the knob's own value */
            uint16_t cut[DRONE_DJ_CUTS];
            uint8_t res[DRONE_DJ_CUTS];
            k.kick_knob[DRONE_KICK_LPQ] = 100;
            k.kick_knob[DRONE_KICK_LP] = 127;
            view_kick_cuts(&k, cut, res);
            check("LPQ with LP open: none of it in the curve (0); a quarter of the way in (LP 121: 6 of 24 steps) a quarter of it (25); 24 steps in, all of it",
                  res[DRONE_DJ_LOW] == 0);
            k.kick_knob[DRONE_KICK_LP] = 121;
            view_kick_cuts(&k, cut, res);
            check("LP 121: LPQ 25 in the curve", res[DRONE_DJ_LOW] == 25);
            k.kick_knob[DRONE_KICK_LP] = 103;
            view_kick_cuts(&k, cut, res);
            check("LP 103: all of LPQ, 100", res[DRONE_DJ_LOW] == 100);
            k.touched = PANEL_ENC_VALUES + 3u;
            k.kick_knob[DRONE_KICK_LP] = 127;
            view_kick_value_text(text, &k);
            check("the value line has the knob's own LPQ even with LP OFF", same(text, "LPQ 16DB"));
            k.kick_knob[DRONE_KICK_LPQ] = 0;
        }
        k.kick_knob[DRONE_KICK_HP] = 40;
        k.kick_knob[DRONE_KICK_LP] = 90;
        k.touched = PANEL_ENC_VALUES + 3u;
        k.kick_knob[DRONE_KICK_LPQ] = 127;
        view_show(&k);
        view_kick_value_text(text, &k);
        down_ok = same(text, "LPQ 22DB");
        k.kick_knob[DRONE_KICK_LPQ] = 0;
        view_show(&k);
        view_kick_value_text(text, &k);
        check("LPQ: the DJ filter's text, its peak in dB", down_ok && same(text, "LPQ -3DB") && as_if_drawn_again(&k));
        k.touched = PANEL_ENC_VALUES + 2u;
        k.kick_knob[DRONE_KICK_HPQ] = 127;
        view_show(&k);
        view_kick_value_text(text, &k);
        down_ok = same(text, "HPQ 22DB");
        k.kick_knob[DRONE_KICK_HPQ] = 0;
        view_show(&k);
        view_kick_value_text(text, &k);
        check("HPQ: the DJ filter's text, its peak in dB", down_ok && same(text, "HPQ -3DB") && as_if_drawn_again(&k));
        for (n = 0; n < DRONE_BANK_LFOS; n++) {        /* every LFO swings its whole range, and is in the middle of it now */
            k.bank_low[n] = -32767;
            k.bank_high[n] = 32767;
        }
        k.lfo_held = 1;
        k.bank_lfo = 4;
        k.amount_touched = PANEL_ENC_VALUES;
        view_show(&k);
        view_kick_value_text(text, &k);
        check("the LFO key held: HP +20 on the line, its range in turquoise over the 0 to 127 travel (40 +- 25), the dot and the curve follow", same(text, "HP +20")
              && arc_is(0, VIEW_TURQUOISE, 22, 99) && near(knob_line(0), 60) && pixels_of(VIEW_WHITE, 12, 34, 9, 11) == 0 && as_if_drawn_again(&k));
        save(directory, "9m_kick_hp_lfo");
        k.amount_touched = PANEL_ENC_VALUES + 1u;
        view_show(&k);
        view_kick_value_text(text, &k);
        check("the LFO key held, LP's amount turned at KNOB2: LP +20, its range over the travel (90 +- 25), its dial drawn", same(text, "LP +20") && arc_is(1, VIEW_TURQUOISE, 98, 174)
              && knob_line(1) != -1 && as_if_drawn_again(&k));
        k.amount_touched = 0;
        view_show(&k);
        view_kick_value_text(text, &k);
        check("the LFO key held, an encoder that holds no value (ALGORITHM's amount): nothing to show, a blank line", same(text, "") && as_if_drawn_again(&k));
    }

    {   /* the kick's third layer (Kevin, 2026-12-21, his D2: "Third layer, white key 3"): TAIL on KNOB1, the three other places empty as a designed voice's empty knob (no ring, no name, no marks) */
        view_model_t k = plain();
        uint32_t n, blank = VIEW_DIAL_SIZE * (VIEW_DIAL_ROWS + FONT_TALL_H + 7);
        int blank_ok = 1;
        k.page = PANEL_KICK;
        k.selected = PANEL_KICK_OP;
        k.voices_heard = 7 | 1u << MIXER_KICK;
        k.kick_layer = 2;
        for (n = 0; n < DRONE_KICK_NKNOB; n++)
            k.kick_knob[n] = drone_kick_spec[n].start;
        cable(k.kick_mod[DRONE_KICK_TAIL], KNOB_FROM_LFO + 6, 65);
        cable(k.kick_mod[DRONE_KICK_CLICK], KNOB_FROM_LFO + 1, 20);      /* layer 1's marks: none of them may stay on this layer */
        k.touched = PANEL_ENC_VALUES;
        view_reset();
        view_show(&k);
        view_kick_value_text(text, &k);
        check("layer 3: TAIL 100% on the value line at the start, its dial at the middle of its travel, its name in white", same(text, "TAIL 100%") && near(knob_line(0), 96)
              && pixels_of(VIEW_WHITE, 10, 150, 52, 14) == (int)tall_pixels("TAIL") && as_if_drawn_again(&k));
        for (n = 1; n < 4u; n++)
            blank_ok &= pixels_of(VIEW_NIGHT, VIEW_DIAL_X(n) - VIEW_DIAL_HALF, VIEW_DIAL_Y - VIEW_DIAL_HALF, VIEW_DIAL_SIZE, VIEW_DIAL_ROWS + FONT_TALL_H + 7) == (int)blank
                        && screen[VIEW_DIAL_Y][VIEW_DIAL_X(n)] == VIEW_NIGHT;
        check("its KNOB2, KNOB3 and KNOB4 draw nothing: no ring, no name, no marks", blank_ok);
        check("TAIL's own marks (LFO 7: 65) are under its dial, and only there", pixels_of(VIEW_LILAC, VIEW_DIAL_X(0) - 23 + 24, VIEW_MARKS_Y - 5, 3, 5) == 15
              && pixels_of(VIEW_NIGHT, VIEW_DIAL_X(0) - 23, VIEW_MARKS_Y - 5, 47, 5) < 47 * 5);
        check("its picture is the kick's scene, as layer 1's; its square is the third, in hand", scene_shown(SCENE_KICK)
              && pixels_of(VIEW_YELLOW, VIEW_LAYER_X, VIEW_LAYER_Y + 16, 5, 5) == 25 && pixels_of(VIEW_LILAC, VIEW_LAYER_X, VIEW_LAYER_Y, 5, 5) == 16
              && pixels_of(VIEW_LILAC, VIEW_LAYER_X, VIEW_LAYER_Y + 8, 5, 5) == 16 && pixels_of(VIEW_YELLOW, VIEW_LAYER_X, VIEW_LAYER_Y + 24, 5, 5) == 0);
        save(directory, "9m_kick_layer3");
        watch();
        view_show(&k);
        check("layer 3 shown again with nothing new: nothing is drawn", draws == 0);
        k.kick_knob[DRONE_KICK_TAIL] = 0;
        view_show(&k);
        view_kick_value_text(text, &k);
        check("TAIL at 0: TAIL 0%, its dial at its start", same(text, "TAIL 0%") && near(knob_line(0), 0) && as_if_drawn_again(&k));
        k.kick_knob[DRONE_KICK_TAIL] = 100;
        view_show(&k);
        view_kick_value_text(text, &k);
        check("TAIL at its top: TAIL 200%, its dial at its end", same(text, "TAIL 200%") && near(knob_line(0), 192) && as_if_drawn_again(&k));
        k.kick_knob[DRONE_KICK_TAIL] = 50;
        k.lfo_held = 1;
        k.bank_lfo = 6;
        k.amount_touched = PANEL_ENC_VALUES;
        view_show(&k);
        view_kick_value_text(text, &k);
        check("the LFO key held, TAIL's amount: TAIL +65 on the line", same(text, "TAIL +65") && knob_line(0) != -1 && as_if_drawn_again(&k));
        k.amount_touched = PANEL_ENC_VALUES + 2u;
        view_show(&k);
        view_kick_value_text(text, &k);
        check("... and an empty place's amount turned: the line is empty", same(text, "") && as_if_drawn_again(&k));
        k.lfo_held = 0;
        k.touched = PANEL_ENC_VALUES + 3u;
        view_show(&k);
        view_kick_value_text(text, &k);
        check("with no key, the knob turned last an empty one of this layer: the line is empty", same(text, "") && as_if_drawn_again(&k));
        k.touched = PANEL_ENC_VALUES;
        k.kick_layer = 0;
        view_show(&k);
        check("back on layer 1: CLICK's dial, its name and its marks are there again, as if all drawn at once", knob_line(0) != -1 && knob_line(3) != -1 && as_if_drawn_again(&k)
              && scene_shown(SCENE_KICK) && pixels_of(VIEW_LILAC, 178, 150, 52, 14) > 20 && pixels_of(VIEW_NIGHT, VIEW_DIAL_X(0) - 23, VIEW_MARKS_Y - 5, 47, 5) < 47 * 5);
        k.kick_layer = 2;
        view_show(&k);
        k.kick_layer = 1;
        view_show(&k);
        check("layer 3 to layer 2: the cuts' curve, HP, LP, HPQ and LPQ with their dials and names, as if all drawn at once", !scene_shown(SCENE_KICK) && knob_line(3) != -1
              && pixels_of(VIEW_LILAC, 178, 150, 52, 14) > 20 && as_if_drawn_again(&k));
        k.kick_layer = 2;
        view_show(&k);
        check("layer 2 to layer 3 and back: the scene again, TAIL and the blank places", scene_shown(SCENE_KICK) && screen[VIEW_DIAL_Y][VIEW_DIAL_X(1)] == VIEW_NIGHT && as_if_drawn_again(&k));
        k.kick_layer = 0;
        view_show(&k);
        check("layer 1 to 3 to 2 to 1: the same as all drawn at once", as_if_drawn_again(&k) && knob_line(3) != -1);
    }

    {   /* the kick's sequencer's page (SEQ): the loop that plays, its knobs, the branches */
        view_model_t q = plain();
        static const char *const layer_name[3] = { "9s_seq_layer1", "9s_seq_layer2", "9s_seq_layer3" };
        uint32_t n, k, layer, value;
        int widths = 1, hits_drawn = 1, cells = 1;
        q.page = PANEL_SEQ;
        q.selected = PANEL_KICK_OP;
        q.voices_heard = 7 | 1u << MIXER_KICK;
        q.tempo = 125;
        for (n = 0; n < KICKSEQ_NVALUE; n++)
            q.seq_knob[n] = q.seq_value[n] = kickseq_spec[n].start;
        q.seq_knob[KICKSEQ_HITS] = q.seq_value[KICKSEQ_HITS] = 4;
        q.seq_count = 4;                        /* the fifth step of the first loop */
        q.touched = PANEL_ENC_VALUES + 1u;      /* HITS */
        view_reset();
        view_show(&q);
        view_seq_value_text(text, &q);
        check("the SEQ page: OP6 in the white box, SEQ, #1 (the DICE) in lilac, 1/16 at the right; HITS 4 OF 16; the sixth box with the yellow mark", same(text, "HITS 4 OF 16")
              && pixels_of(VIEW_WHITE, 8, 4, 40, 18) > 300 && pixels_of(VIEW_WHITE, 56, 6, 40, 14) == (int)(4u * glyph_pixels("SEQ"))
              && pixels_of(VIEW_LILAC, 96, 6, 50, 14) == (int)(4u * glyph_pixels("#1"))
              && pixels_of(VIEW_WHITE, 232 - (int)font_text_width("1/16", 2), 6, (int)font_text_width("1/16", 2), 14) == (int)(4u * glyph_pixels("1/16"))
              && pixels_of(VIEW_YELLOW, BOX_X(5), 232, BOX_W, 4) == BOX_W * 4);
        for (k = 0; k < 16u; k++) {             /* the box: hits on 0, 4, 8, 12, the bar of the fifth step (the step now) white, the others yellow; a dim dash at the foot of each of the other steps */
            int hit = k % 4u == 0u, x = 8 + 14 * (int)k + 2;
            hits_drawn &= hit ? pixels_of(k == 4u ? VIEW_WHITE : VIEW_YELLOW, x, 30, 2, 10) == 20 : pixels_of(VIEW_DIM, x, 30 + 11, 10, 2) == 20 && pixels_of(VIEW_YELLOW, x, 30, 10, 10) == 0;
        }
        check("the picture (the box): a bar 2 wide (GATE OFF: a trig) and 10 tall on each hit's step (white on the step now), a dash on the others", hits_drawn && seq_box_wrong(&q) == 0);
        check("BRANCHES 1: every loop is the trunk, so no branch is drawn: the band is night",
              pixels_of(VIEW_NIGHT, 0, VIEW_LINKS_Y, 240, VIEW_VOICES_Y - VIEW_LINKS_Y) == 240 * (int)(VIEW_VOICES_Y - VIEW_LINKS_Y));
        save(directory, "9s_seq");
        watch();
        view_show(&q);
        check("the SEQ page shown again with nothing new: nothing is drawn", draws == 0);
        q.bank_out[3] = 9000;
        q.clock_phase += 0x10000000u;
        watch();
        view_show(&q);
        check("the bank moves, the sequencer does not: nothing is drawn", draws == 0);
        q.seq_count = 5;
        watch();
        view_show(&q);
        check("the next step: the white goes from the hit of the fifth step to the dash of the sixth, as if drawn at once", draws > 0 && pixels_of(VIEW_YELLOW, 8 + 58, 30, 2, 10) == 20
              && pixels_of(VIEW_WHITE, 8, 30, 224, 62) == 20 && pixels_of(VIEW_WHITE, 8 + 14 * 5 + 2, 30 + 11, 10, 2) == 20 && as_if_drawn_again(&q));
        q.seq_knob[KICKSEQ_STEPS] = q.seq_value[KICKSEQ_STEPS] = 12;
        q.seq_value[KICKSEQ_HITS] = 3;          /* an LFO takes HITS down: the picture is the engine's */
        view_show(&q);
        check("STEPS 12, HITS 3 with an LFO: bars on 0, 4, 8 (LIN puts 4 and 8 a hair before: their steps), nothing past the twelfth step, as drawn at once",
              pixels_of(VIEW_YELLOW, 8 + 2, 30, 2, 10) == 20 && pixels_of(VIEW_YELLOW, 8 + 58, 30, 2, 10) == 20 && pixels_of(VIEW_YELLOW, 8 + 114, 30, 2, 10) == 20
              && pixels_of(VIEW_NIGHT, 8 + 14 * 12, 30, 224 - 14 * 12, 62) == (224 - 14 * 12) * 62
              && seq_box_wrong(&q) == 0 && as_if_drawn_again(&q));
        q.seq_knob[KICKSEQ_STEPS] = q.seq_value[KICKSEQ_STEPS] = 16;
        q.seq_value[KICKSEQ_HITS] = 4;
        q.seq_knob[KICKSEQ_GATE] = q.seq_value[KICKSEQ_GATE] = 99;
        q.seq_count = 4;
        view_show(&q);
        check("GATE 2 steps on layer 1: the bars are as wide as the gate (27 pixels), the curve shows on layers 2 and 3 only", pixels_of(VIEW_WHITE, 8 + 58, 30, 27, 10) == 27 * 10 && pixels_of(VIEW_TURQUOISE, 8, 30, 224, 62) == 0 && as_if_drawn_again(&q));
        q.seq_knob[KICKSEQ_GATE] = q.seq_value[KICKSEQ_GATE] = 0;
        /* the value line: what the knob turned last sets, never its place */
        {
            static const struct { uint8_t layer, encoder, which, value; const char *text; } line[] = {
                { 0, PANEL_ENC_VALUES, KICKSEQ_STEPS, 12, "STEPS 12" }, { 0, PANEL_ENC_VALUES + 1u, KICKSEQ_HITS, 5, "HITS 5 OF 16" },
                { 0, PANEL_ENC_VALUES + 2u, KICKSEQ_ROT, 3, "ROT 3" }, { 0, PANEL_ENC_VALUES + 3u, KICKSEQ_REST, 8, "REST 8" },
                { 1, PANEL_ENC_VALUES, KICKSEQ_CURVE, 64, "CURVE LIN" }, { 1, PANEL_ENC_VALUES, KICKSEQ_CURVE, 100, "CURVE EXP 57%" },
                { 1, PANEL_ENC_VALUES, KICKSEQ_CURVE, 45, "CURVE LOG 30%" }, { 1, PANEL_ENC_VALUES + 1u, KICKSEQ_GRID, 0, "GRID OFF" },
                { 1, PANEL_ENC_VALUES + 1u, KICKSEQ_GRID, 7, "GRID 128" }, { 1, PANEL_ENC_VALUES + 2u, KICKSEQ_BRANCHES, 2, "BRANCHES 3" },
                { 1, PANEL_ENC_VALUES + 3u, KICKSEQ_PHASE, 0, "PHASE 0" }, { 1, PANEL_ENC_VALUES + 3u, KICKSEQ_PHASE, 32, "PHASE 90" },
                { 1, PANEL_ENC_VALUES + 3u, KICKSEQ_PHASE, 127, "PHASE 357" }, { 2, PANEL_ENC_VALUES, KICKSEQ_SHAPE, 106, "SHAPE SINE" },
                { 2, PANEL_ENC_VALUES, KICKSEQ_SHAPE, 116, "SINE>SQUARE 48%" }, { 2, PANEL_ENC_VALUES + 1u, KICKSEQ_CYCLES, 5, "CYCLES 2 A BAR" },
                { 2, PANEL_ENC_VALUES + 2u, KICKSEQ_GATE, 0, "GATE OFF" }, { 2, PANEL_ENC_VALUES + 2u, KICKSEQ_GATE, 15, "GATE 0.031 STEP" },
                { 2, PANEL_ENC_VALUES + 2u, KICKSEQ_GATE, 93, "GATE 1.49 STEPS" }, { 2, PANEL_ENC_VALUES + 2u, KICKSEQ_GATE, 85, "GATE 1.00 STEP" },
                { 2, PANEL_ENC_VALUES + 3u, KICKSEQ_DEPTH, 0, "DEPTH X1.0" }, { 2, PANEL_ENC_VALUES + 3u, KICKSEQ_DEPTH, 64, "DEPTH X2.0" },
                { 2, PANEL_ENC_VALUES + 3u, KICKSEQ_DEPTH, 127, "DEPTH X4.0" }, { 0, PANEL_ENC_KIND, KICKSEQ_LENGTH, 3, "LENGTH 1/16" },
                { 2, PANEL_ENC_KIND, KICKSEQ_LENGTH, 2, "LENGTH 1/8T" }, { 1, PANEL_ENC_MOVE, KICKSEQ_DICE, 11, "DICE 12" },
            };
            view_model_t t = q;
            int all = 1;
            for (n = 0; n < sizeof line / sizeof line[0]; n++) {
                t = q;
                t.seq_layer = line[n].layer;
                t.touched = line[n].encoder;
                t.seq_knob[line[n].which] = line[n].value;
                view_seq_value_text(text, &t);
                if (strcmp(text, line[n].text))
                    printf("  SEQ value line: \"%s\", wanted \"%s\"\n", text, line[n].text);
                all &= !strcmp(text, line[n].text);
            }
            check("each value line (the demo's): STEPS 12, HITS 5 OF 16, ROT 3, REST 8, CURVE LIN / EXP 57% / LOG 30%, GRID OFF / 128, BRANCHES 3, PHASE 0 / 90 / 357 (degrees), "
                  "SHAPE SINE / SINE>SQUARE 48% (with SHAPE before it, past 224 pixels), CYCLES 2 A BAR, GATE OFF / 0.031 STEP / 1.49 STEPS / 1.00 STEP, DEPTH X1.0 / X2.0 / X4.0, LENGTH 1/16 / 1/8T, DICE 12", all);
            t = q;
            t.seq_layer = 2;
            t.touched = PANEL_ENC_VALUES + 1u;
            t.seq_knob[KICKSEQ_CYCLES] = 0;
            t.seq_knob[KICKSEQ_PER] = 1;
            view_seq_value_text(text, &t);
            check("CYCLES with PER LOOP: so many turns a loop", same(text, "CYCLES 1/4 A LOOP"));
            t = q;
            t.lfo_held = 1;
            t.bank_lfo = 2;
            t.amount_touched = PANEL_ENC_VALUES + 1u;
            cable(t.seq_mod[KICKSEQ_HITS], KNOB_FROM_LFO + 2, 40);
            view_seq_value_text(text, &t);
            check("the LFO key held: the knob's name and the LFO's amount on it", same(text, "HITS +40"));
        }
        for (layer = 0; layer < PANEL_SEQ_LAYERS; layer++)      /* every value line fits the line, at the slowest and the fastest tempo, each LENGTH */
            for (n = 0; n < 6u; n++)
                for (value = 0; value < 256u; value++) {
                    view_model_t t = q;
                    t.seq_layer = (uint8_t)layer;
                    t.touched = (uint8_t)(n < 4u ? PANEL_ENC_VALUES + n : n == 4u ? PANEL_ENC_KIND : PANEL_ENC_MOVE);
                    t.tempo = (uint16_t)(value & 1u ? DRONE_TEMPO_LOW : DRONE_TEMPO_HIGH);
                    for (k = 0; k < KICKSEQ_NVALUE; k++)
                        t.seq_knob[k] = (uint8_t)(k == KICKSEQ_LENGTH ? value % KICKSEQ_LENGTHS : value);
                    view_seq_value_text(text, &t);
                    widths &= font_text_width(text, 2) <= 224u && text[0];
                }
        check("every value line, at any value, tempo and LENGTH, fits its 224 pixels", widths);
        for (n = 0, widths = 1; n < KICKSEQ_LENGTHS; n++)       /* the top line: SEQ at 56, the DICE at 100, LENGTH right-aligned at 232 */
            widths &= 100u + font_text_width("#128", 2) + 2u <= 232u - font_text_width(view_seq_length_name[n], 2) && 56u + font_text_width("SEQ", 2) < 100u;
        check("the top line: the widest DICE (#128) ends before the widest LENGTH (1/16T) starts", widths);
        for (layer = 0; layer < PANEL_SEQ_LAYERS; layer++) {
            q.seq_layer = (uint8_t)layer;
            q.touched = PANEL_ENC_VALUES;
            q.seq_knob[KICKSEQ_BRANCHES] = q.seq_value[KICKSEQ_BRANCHES] = 3;
            q.seq_count = 3u * 16u + 13u;       /* loop 3: the third branch */
            view_show(&q);
            check("every layer: LENGTH at the top line's right: 1/16 in white; on layer 3 with PER in small letters (1/16 BAR), where the line has room for them",
                  layer < 2u ? pixels_of(VIEW_WHITE, 150, 6, 82, 14) == (int)(4u * glyph_pixels("1/16")) : pixels_of(VIEW_WHITE, 150, 4, 82, 18) == (int)glyph_pixels("1/16 BAR"));
            check("... and drawn bit by bit as all at once", as_if_drawn_again(&q));
            save(directory, layer_name[layer]);
        }
        for (k = 0, cells = 1; k < 4u; k++) {   /* BRANCHES 4: the trunk white, three branches lilac; loop 3 is now, in the yellow frame */
            int x = 8 + 56 * (int)k;
            cells &= pixels_of(k ? VIEW_LILAC : VIEW_WHITE, x + 2, VIEW_LINKS_Y + 5, 50, 10) == 500;
            cells &= (pixels_of(VIEW_YELLOW, x, VIEW_LINKS_Y + 3, 54, 14) > 0) == (k == 3u);
        }
        check("the branches: the trunk white, the branches lilac, the loop now in the yellow frame", cells);
        q.lfo_held = 1;
        q.bank_lfo = 2;
        q.seq_layer = 2;
        q.amount_touched = PANEL_ENC_VALUES + 3u;
        cable(q.seq_mod[KICKSEQ_DEPTH], KNOB_FROM_LFO + 2, -60);
        q.seq_knob[KICKSEQ_DEPTH] = 64;
        q.bank_low[2] = -32767;
        q.bank_high[2] = 32767;
        view_show(&q);
        save(directory, "9s_seq_lfo");
        view_seq_value_text(text, &q);
        check("the LFO key held: LFO 3 on the top line, its amount on DEPTH on the value line, the twelve LFOs in the branches' place, the arc in turquoise on DEPTH's dial",
              pixels_of(VIEW_TURQUOISE, 56, 6, 60, 14) == (int)(4u * glyph_pixels("LFO 3")) && same(text, "DEPTH -60")
              && pixels_of(VIEW_TURQUOISE, 0, VIEW_LINKS_Y, 240, 22) > 0 && pixels_of(VIEW_WHITE, 10, VIEW_LINKS_Y + 5, 50, 10) < 500
              && !no_arc(3) && pixels_off_the_faces(VIEW_TURQUOISE, (int)VIEW_DIAL_X(3) - 25, (int)VIEW_DIAL_Y - 25, 51, 51) > 0 && as_if_drawn_again(&q));
        watch();
        view_show(&q);
        check("and shown again, nothing is drawn", draws == 0);
        q.lfo_held = 0;
        view_show(&q);
        check("the key let go: the branches again, as if drawn at once", pixels_of(VIEW_WHITE, 10, VIEW_LINKS_Y + 5, 50, 10) == 500 && as_if_drawn_again(&q));
        q.seq_knob[KICKSEQ_BRANCHES] = q.seq_value[KICKSEQ_BRANCHES] = 0;
        watch();
        view_show(&q);
        check("BRANCHES back to 1: the row goes at once, the band is night, as if drawn at once", pixels_of(VIEW_NIGHT, 0, VIEW_LINKS_Y, 240, VIEW_VOICES_Y - VIEW_LINKS_Y) == 240 * (int)(VIEW_VOICES_Y - VIEW_LINKS_Y)
              && bottom_drawn >= (int)VIEW_LINKS_Y && as_if_drawn_again(&q));
        q.seq_count += 16u;                     /* the next loop, and a step on: the picture moves, the band is not touched */
        watch();
        view_show(&q);
        check("with the row hidden, a new loop draws nothing in its place", draws > 0 && bottom_drawn < (int)VIEW_LINKS_Y && as_if_drawn_again(&q));
        q.seq_knob[KICKSEQ_BRANCHES] = q.seq_value[KICKSEQ_BRANCHES] = 1;
        watch();
        view_show(&q);
        check("BRANCHES turned up to 2: the row comes at once, the trunk and one branch", bottom_drawn >= (int)VIEW_LINKS_Y && pixels_of(VIEW_WHITE, 10, VIEW_LINKS_Y + 5, 50, 10) == 500
              && pixels_of(VIEW_LILAC, 66, VIEW_LINKS_Y + 5, 50, 10) == 500 && pixels_of(VIEW_LILAC, 122, VIEW_LINKS_Y + 5, 50, 10) == 0 && as_if_drawn_again(&q));
        q.seq_knob[KICKSEQ_BRANCHES] = q.seq_value[KICKSEQ_BRANCHES] = 0;
        watch();
        view_show(&q);
        check("and back to 1: the row goes at once", pixels_of(VIEW_NIGHT, 0, VIEW_LINKS_Y, 240, VIEW_VOICES_Y - VIEW_LINKS_Y) == 240 * (int)(VIEW_VOICES_Y - VIEW_LINKS_Y)
              && bottom_drawn >= (int)VIEW_LINKS_Y && as_if_drawn_again(&q));
        q.lfo_held = 1;
        view_show(&q);
        q.lfo_held = 0;
        view_show(&q);
        check("the LFO key held and let go with the row hidden: the band is night again, not left with the twelve LFOs", pixels_of(VIEW_NIGHT, 0, VIEW_LINKS_Y, 240, VIEW_VOICES_Y - VIEW_LINKS_Y)
              == 240 * (int)(VIEW_VOICES_Y - VIEW_LINKS_Y) && as_if_drawn_again(&q));
        q.page = PANEL_KICK;
        view_show(&q);
        q.page = PANEL_SEQ;
        view_show(&q);
        check("from the kick's page to the SEQ page and back: as if drawn at once", as_if_drawn_again(&q));
    }
    {   /* ---- the preview: SELECT turned with the LFO key held, the chosen LFO's wave in small on the top line for a second, still ---- */
        static const uint8_t page_of[5] = { PANEL_PLAY, PANEL_KICK, PANEL_SEQ, PANEL_BANK, PANEL_SEL };
        static const char *const preview_name[5] = { "11_play_preview", "9m_kick_preview", "9s_seq_preview", "10_bank_preview", "9k_sel_preview" };
        static uint16_t top_was[22][240];
        uint32_t n, p;
        for (n = 0; n < 5u; n++) {
            view_model_t pre = bank_model();
            int on_voice = page_of[n] == PANEL_PLAY || page_of[n] == PANEL_KICK || page_of[n] == PANEL_SEQ, x = on_voice ? 136 : 192, w = 232 - x;
            pre.page = page_of[n];
            pre.selected = page_of[n] == PANEL_KICK || page_of[n] == PANEL_SEQ ? PANEL_KICK_OP : 0;
            pre.lfo_held = 1;
            pre.bank_lfo = pre.bank_source = 11;        /* the widest top line: LFO 12 > LFO 12 */
            for (p = 0; p < DRONE_BANK_NPARAM; p++)
                pre.bank_knob[p] = pre.bank_source_knob[p] = drone_bank_spec[p].start;
            pre.bank_knob[DRONE_BANK_SHAPE] = DRONE_BANK_SINE;
            pre.bank_source_knob[DRONE_BANK_SHAPE] = DRONE_BANK_SINE;
            view_reset();
            view_show(&pre);
            check("the LFO key held, SELECT not turned: no wave on the top line", pixels_of(VIEW_TURQUOISE, x, 0, w, 22) == 0);
            memcpy(top_was, screen, sizeof top_was);
            pre.lfo_preview = 1;
            watch();
            view_show(&pre);
            check("SELECT turned: the wave in turquoise at the top line's right, in every column, up and down from its middle; only the top line is drawn again",
                  first_column_of(VIEW_TURQUOISE, x, 4, w, 18) == x && last_column_of(VIEW_TURQUOISE, x, 4, w, 18) == 231
                  && pixels_of(VIEW_TURQUOISE, x, 4, w, 4) > 3 && pixels_of(VIEW_TURQUOISE, x, 18, w, 4) > 3 && pixels_of(VIEW_TURQUOISE, x, 0, w, 4) == 0
                  && pixels_of(VIEW_TURQUOISE, x - 8, 4, 8, 18) == 0 && pixels_of(VIEW_LILAC, x, 4, w, 18) == 0 && bottom_drawn <= 22 && as_if_drawn_again(&pre));
            save(directory, preview_name[n]);
            watch();
            pre.bank_out[11] = 20000;
            pre.bank_phase += 0x30000000u;
            pre.bank_step++;
            pre.bank_value[DRONE_BANK_LEVEL] = 20;      /* a cable moves it */
            pre.bank_value[DRONE_BANK_WIDTH] = 90;
            view_show(&pre);
            check("the LFO goes on, and a cable moves its values: the preview does not move", draws == 0 || top_drawn >= 22);
            {
                static uint16_t sine[18][240];
                memcpy(sine, &screen[4], sizeof sine);
                pre.bank_knob[DRONE_BANK_SHAPE] = pre.bank_source_knob[DRONE_BANK_SHAPE] = DRONE_BANK_GATE;
                pre.bank_lfo = pre.bank_source = 10;
                view_show(&pre);
                check("another LFO, a GATE: its own wave", memcmp(sine, &screen[4], sizeof sine) != 0 && pixels_of(VIEW_TURQUOISE, x, 4, w, 18) > w && as_if_drawn_again(&pre));
            }
            pre.bank_lfo = pre.bank_source = 11;
            pre.bank_knob[DRONE_BANK_SHAPE] = pre.bank_source_knob[DRONE_BANK_SHAPE] = DRONE_BANK_SINE;
            pre.lfo_preview = 0;
            view_show(&pre);
            check("the second is over: the top line as it was", memcmp(top_was, screen, sizeof top_was) == 0 && as_if_drawn_again(&pre));
            pre.lfo_preview = 1;
            pre.lfo_held = 0;
            view_show(&pre);
            check("the LFO key let go: no preview", pixels_of(VIEW_TURQUOISE, 0, 0, 240, 22) == 0 && as_if_drawn_again(&pre));
        }
        {   /* the wave's name in the place of the preview: each name with each LFO's number, on the play page, the kick's and its sequencer's */
            view_model_t named = bank_model();
            uint32_t shape, l, clear = 1, sized = 1;
            named.lfo_held = 1;
            for (n = 0; n < 3u; n++)
                for (shape = 0; shape < DRONE_BANK_NSHAPE; shape++)
                    for (l = 0; l < DRONE_BANK_LFOS; l++) {
                        char number[8];
                        const char *name = view_bank_shape_name[shape];
                        uint32_t room, scale;
                        named.page = page_of[n];
                        named.selected = page_of[n] == PANEL_KICK || page_of[n] == PANEL_SEQ ? PANEL_KICK_OP : 0;
                        named.bank_lfo = (uint8_t)l;
                        named.bank_knob[DRONE_BANK_SHAPE] = (uint8_t)shape;
                        view_show(&named);
                        view_put_number(view_put(number, "LFO "), l + 1u);
                        room = 232u - 56u - font_text_width(number, 2);
                        scale = font_text_width(name, 2) + 12u <= room ? 2u : 1u;
                        clear &= pixels_of(VIEW_TURQUOISE, 56, 4, 176, 18) == (int)(4u * glyph_pixels(number))
                              && first_column_of(VIEW_LILAC, 56, 4, 176, 18) - last_column_of(VIEW_TURQUOISE, 56, 4, 176, 18) >= 12;
                        sized &= pixels_of(VIEW_LILAC, 56, 4, 176, 18) == (int)(scale * scale * glyph_pixels(name));
                    }
            check("the LFO key held: no wave's name covers or touches the LFO's number", clear);
            check("a name with room is in the large size, one without (SOFT RANDOM; TRAPEZOID with LFO 12) in half of it", sized);
            check("and the last one drawn is as if drawn again", as_if_drawn_again(&named));
        }
        {   /* the values of the LFO that SELECT chooses: the source's on the bank's page, whatever the shown one's are */
            view_model_t pre = bank_model();
            static drone_controls_t given;
            static drone_bank_view_t engine;
            given.tempo = 120;
            for (p = 0; p < DRONE_BANK_NPARAM; p++)
                given.bank[4][p] = (uint8_t)(p + 1u);
            view_bank_take(&pre, &given, &engine, 2, 4, PANEL_BANK_WAVE);
            check("view_bank_take gives the source's own values", memcmp(pre.bank_source_knob, (const void *)given.bank[4], DRONE_BANK_NPARAM) == 0);
        }
    }

    env_key_pages_tests(directory);
    trigger_tests(directory);
    seq_box_tests(directory);
    outside = 0;
    r = 23;
    for (i = 0; i < 4000; i++) {                /* any values on the bank's page and the play page: nothing outside the screen */
        uint32_t p;
        r = r * 1664525u + 1013904223u;
        m.page = (uint8_t)((r >> 3 & 3u) == 0 ? PANEL_SEL : (r >> 3 & 1u) ? PANEL_BANK : PANEL_PLAY);
        m.layer = (uint8_t)(r >> 4 & 1u);
        m.bank_set = (uint8_t)(r >> 9 & 3u);
        m.lfo_held = (uint8_t)(r >> 5 & 1u);
        m.env_held = (uint8_t)(r >> 6 & 1u), m.env_source = (uint8_t)(r >> 17), m.env_shown = (uint8_t)(r >> 21);    /* the ENV key too, with any envelopes */
        m.lfo_preview = (uint8_t)(r >> 6 & 1u);
        m.touched = (uint8_t)(r >> 10 & 31u);
        m.amount_touched = (uint8_t)(r >> 14 & 7u);
        m.bank_lfo = (uint8_t)(r >> 17 & 15u);
        m.selected = (uint8_t)(r >> 21 & 3u);
        m.tempo = (uint16_t)(r >> 8);
        m.bank_used = (uint16_t)(r >> 12);
        m.bank_source = (uint8_t)(r >> 13 & 15u);
        m.bank_set = (uint8_t)(r >> 23 & 3u);
        m.bank_synced = (uint16_t)(r >> 7);
        m.bank_phase = r * 2654435761u;
        m.bank_step = r >> (r & 31u);
        m.bank_loop = r * 69069u >> (r >> 27);
        m.bank_loop_at = r * 1103515245u >> (r >> 26 & 15u);
        m.bank_held = (int16_t)(r >> 9);
        m.tempo_mod[(r >> 3) % KNOB_MODS] = (knob_mod_t){ (uint8_t)(r >> 5), (int8_t)(r >> 3) };
        m.key_root = (uint8_t)(r >> 5);
        m.key_scale = (uint8_t)(r >> 11);
        m.key_mode = (uint8_t)(r >> 15);
        m.clock_phase = r * 40503u;
        m.edit_open = (r >> 25 & 3u) == 0;      /* EDIT's menu too, with any choice and voice */
        m.edit_choice = (uint8_t)(r >> 27 & 7u);
        m.edit_voice = (uint8_t)(r >> 24);
        for (p = 0; p < DRONE_BANK_LFOS; p++)
            m.bank_out[p] = (int16_t)(r >> (p % 16u));
        for (p = 0; p < DRONE_BANK_NPARAM; p++) {     /* any values, also out of their ranges: the screen keeps them in */
            m.bank_knob[p] = (uint8_t)(r >> (p % 24u));
            m.bank_value[p] = (uint8_t)(r >> ((p + 5u) % 24u) ^ r >> 20);
            m.bank_source_knob[p] = (uint8_t)(r >> ((p + 9u) % 24u) ^ r >> 18);
        }
        for (p = 0; p < 4u * KNOB_MODS; p++)
            m.bank_cables[p / KNOB_MODS][p % KNOB_MODS] = (knob_mod_t){ (uint8_t)(r >> (p % 19u)), (int8_t)(r >> (p % 23u)) };
        for (p = 0; p < PLAY_NBANKED * KNOB_MODS; p++)
            m.banked_mod[p / KNOB_MODS][p % KNOB_MODS] = (knob_mod_t){ (uint8_t)(r >> (p % 21u)), (int8_t)(r >> (p % 24u)) };
        if (i % 89 == 0)
            view_reset();
        view_show(&m);
    }
    check("the bank's page and the play page with any values, in any set: nothing drawn outside the screen", !outside);
    puts(failed ? "view_test: FAILED" : "view_test: ok");
    return failed;
}

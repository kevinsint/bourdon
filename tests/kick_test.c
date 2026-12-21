/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Kevin Sint */
/* The KICK's engine on this computer, against Kick Craft's own engine: the page plays the FM-1 preset at the FM-1's rate and
 * tools/kick_golden.js writes what an ear hears of each case (tests/kick_golden.h): the level, the level in each 10 ms, the
 * body's pitch, the power in three bands, the time to fall 60 dB. The C must hear the same within the bounds below. Then what
 * the instrument counts on: silence, the range, the hit's frame, no click when a MOD LEVEL moves or when a hit
 * lands on one that sounds.
 * It prints the worst gap of each bound, for the report. Build it as tests/run_host_tests.sh does, and also with
 * -DKICK_TEXTURE_EVERY=4 and =1 (every part at the full rate). */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "kick.h"
#include "kick_golden.h"

#define RATE (24e6 / 544.0)
#define PI 3.14159265358979323846
#define LEVEL_DB 1.0          /* the level over 1.5 s */
#define WINDOW_DB 2.5         /* the level in each 10 ms, where the page's is above WINDOW_FLOOR: 2.3 dB at the worst with the texture one frame in 8
                               * (1.3 dB with one in 4), taken by ear on the page's TEXTURE RATE, FM-1 HALF (2026-12-02) */
#define WINDOW_FLOOR (-40.0)
#define PITCH_SHARE 0.02      /* the body's pitch at 20 and 200 ms */
#define BAND_DB 2.0           /* the power in each band, where the page's is above BAND_FLOOR */
#define BAND_FLOOR (-50.0)
#define FALL_SHARE 0.15       /* the time to fall 60 dB */
#define GLIDE_ROOM 656        /* a MOD LEVEL's move adds at most 2 % of full scale to a frame's step */

static int failed;
static void check(const char *what, int ok)
{
    if (!ok) {
        printf("FAIL: %s\n", what);
        failed = 1;
    }
}

static int32_t wave[KICK_GOLDEN_FRAMES];
static double worst_level, worst_window, worst_pitch, worst_band, worst_fall;

static void mods_of(const int32_t knob[KICK_PARTS], int32_t mod[KICK_PARTS])
{
    uint32_t k;
    for (k = 0u; k < KICK_PARTS; k++) mod[k] = knob[k] * 256;
}

/* one hit at frame 0 from rest, in calls of 256 frames cut at the marks; the body's pitch in Hz after each mark */
static void render_case(kick_t *kick, const int32_t knob[KICK_PARTS], int32_t *out, uint32_t frames, double pitch[2])
{
    int32_t mod[KICK_PARTS];
    uint32_t at = 0u, mark = 0u;
    mods_of(knob, mod);
    kick_rest(kick);
    while (at < frames) {
        uint32_t n = frames - at > 256u ? 256u : frames - at;
        if (mark < 2u && at + n > kick_golden_marks[mark]) n = kick_golden_marks[mark] - at;
        kick_render(kick, mod, at == 0u ? 0 : KICK_NO_HIT, out + at, n);
        at += n;
        if (mark < 2u && at == kick_golden_marks[mark]) pitch[mark++] = kick_body_step(kick) * RATE / 4294967296.0;
    }
}

/* ---- the measures of tools/kick_golden.js, on full scale 32767 ---- */
static double db_of(double power) { return power > 0.0 ? 10.0 * log10(power) : -999.0; }
static double mean_square(const int32_t *w, uint32_t from, uint32_t to)
{
    double a = 0.0;
    uint32_t i;
    for (i = from; i < to; i++) a += (w[i] / 32767.0) * (w[i] / 32767.0);
    return a / (to - from);
}
static double fall60(const int32_t *w, uint32_t frames)
{
    int32_t top = 0;
    uint32_t i, j, last = 0u;
    for (i = 0u; i < frames; i++) top = w[i] > top ? w[i] : -w[i] > top ? -w[i] : top;
    if (!top) return 0.0;
    for (i = 0u; i < frames; i += KICK_GOLDEN_WINDOW) {
        double m = 0.0;
        for (j = i; j < frames && j < i + KICK_GOLDEN_WINDOW; j++) m = fabs((double)w[j]) > m ? fabs((double)w[j]) : m;
        if (m > top / 1000.0) last = i + KICK_GOLDEN_WINDOW;
    }
    return last >= frames ? -1.0 : last / RATE;
}
static double re[KICK_GOLDEN_FFT], im[KICK_GOLDEN_FFT];
static void fft(uint32_t n)
{
    uint32_t i, j = 0u, len, k;
    for (i = 1u; i < n; i++) {
        uint32_t bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) {
            double t = re[i]; re[i] = re[j]; re[j] = t;
            t = im[i]; im[i] = im[j]; im[j] = t;
        }
    }
    for (len = 2u; len <= n; len <<= 1) {
        double a = -2.0 * PI / len;
        for (i = 0u; i < n; i += len)
            for (k = 0u; k < len / 2u; k++) {
                double c = cos(a * k), s = sin(a * k), tr, ti;
                uint32_t u = i + k, v = i + k + len / 2u;
                tr = re[v] * c - im[v] * s;
                ti = re[v] * s + im[v] * c;
                re[v] = re[u] - tr; im[v] = im[u] - ti; re[u] += tr; im[u] += ti;
            }
    }
}
static void bands_db(const int32_t *w, double *band)
{
    uint32_t i, b, k;
    for (i = 0u; i < KICK_GOLDEN_FFT; i++) {
        re[i] = w[i] / 32767.0;
        im[i] = 0.0;
    }
    fft(KICK_GOLDEN_FFT);
    for (b = 0u; b < KICK_GOLDEN_BANDS; b++) {
        double e = 0.0;
        for (k = 1u; k < KICK_GOLDEN_FFT / 2u; k++) {
            double f = k * RATE / KICK_GOLDEN_FFT;
            if (f >= kick_golden_band_edges[b][0] && f < kick_golden_band_edges[b][1]) e += re[k] * re[k] + im[k] * im[k];
        }
        band[b] = db_of(2.0 * e / ((double)KICK_GOLDEN_FFT * KICK_GOLDEN_FFT));
    }
}

static double worse(double was, double gap) { return gap > was ? gap : was; }

/* each case of the page: the same within the bounds */
static void golden_cases(void)
{
    static kick_t kick;
    uint32_t c, k;
    char what[240];
    for (c = 0u; c < KICK_GOLDEN_CASES; c++) {
        const kick_golden_t *g = &kick_golden[c];
        double pitch[2] = { 0.0, 0.0 }, band[KICK_GOLDEN_BANDS], level, fall;
        render_case(&kick, g->knob, wave, KICK_GOLDEN_FRAMES, pitch);
        if (g->rms <= -999.0) {      /* the page is silent: so is the C, to the sample */
            int silent = 1;
            for (k = 0u; k < KICK_GOLDEN_FRAMES; k++) silent &= wave[k] == 0;
            snprintf(what, sizeof what, "%s: silent, as the page", g->name);
            check(what, silent);
            continue;
        }
        level = db_of(mean_square(wave, 0u, KICK_GOLDEN_SLOT));
        worst_level = worse(worst_level, fabs(level - g->rms));
        snprintf(what, sizeof what, "%s: the level %.2f dB, the page's %.2f dB (within %.1f dB)", g->name, level, g->rms, LEVEL_DB);
        check(what, fabs(level - g->rms) <= LEVEL_DB);
        for (k = 0u; k < KICK_GOLDEN_WINDOWS; k++) {
            double here = db_of(mean_square(wave, k * KICK_GOLDEN_WINDOW, (k + 1u) * KICK_GOLDEN_WINDOW));
            if (g->windows[k] <= WINDOW_FLOOR) continue;
            worst_window = worse(worst_window, fabs(here - g->windows[k]));
            snprintf(what, sizeof what, "%s: the level in 10 ms at %u ms is %.2f dB, the page's %.2f dB (within %.1f dB)", g->name, k * 10u, here, (double)g->windows[k], WINDOW_DB);
            check(what, fabs(here - g->windows[k]) <= WINDOW_DB);
        }
        for (k = 0u; k < 2u; k++) {
            double gap = fabs(pitch[k] / g->pitch[k] - 1.0);
            worst_pitch = worse(worst_pitch, gap);
            snprintf(what, sizeof what, "%s: the body's pitch at %s ms is %.2f Hz, the page's %.2f Hz (within %.0f %%)", g->name, k ? "200" : "20", pitch[k], g->pitch[k], PITCH_SHARE * 100.0);
            check(what, gap <= PITCH_SHARE);
        }
        bands_db(wave, band);
        for (k = 0u; k < KICK_GOLDEN_BANDS; k++) {
            if (g->bands[k] <= BAND_FLOOR) continue;
            worst_band = worse(worst_band, fabs(band[k] - g->bands[k]));
            snprintf(what, sizeof what, "%s: the power %.0f .. %.0f Hz is %.2f dB, the page's %.2f dB (within %.1f dB)", g->name, kick_golden_band_edges[k][0],
                kick_golden_band_edges[k][1], band[k], g->bands[k], BAND_DB);
            check(what, fabs(band[k] - g->bands[k]) <= BAND_DB);
        }
        fall = fall60(wave, KICK_GOLDEN_FRAMES);
        snprintf(what, sizeof what, "%s: it falls 60 dB in %.3f s, the page in %.3f s (within %.0f %%)", g->name, fall, g->fall, FALL_SHARE * 100.0);
        if (g->fall < 0.0) check(what, fall < 0.0);
        else {
            worst_fall = worse(worst_fall, fabs(fall / g->fall - 1.0));
            check(what, fall > 0.0 && fabs(fall / g->fall - 1.0) <= FALL_SHARE);
        }
    }
    printf("worst gaps: level %.2f dB, 10 ms level %.2f dB, pitch %.2f %%, band %.2f dB, fall %.1f %%\n", worst_level, worst_window, worst_pitch * 100.0, worst_band, worst_fall * 100.0);
}

/* no hit since rest: silence, whatever the MOD LEVELs; with every MOD LEVEL at 0: silence, whatever the hits */
static void silence(void)
{
    static kick_t kick;
    int32_t out[256], full[KICK_PARTS] = { KICK_MOD_TOP, KICK_MOD_TOP, KICK_MOD_TOP }, none[KICK_PARTS] = { 0, 0, 0 };
    uint32_t call, n;
    int silent = 1;
    memset(&kick, 0x5a, sizeof kick);      /* rest must set every field */
    kick_rest(&kick);
    for (call = 0u; call < 400u; call++) {
        kick_render(&kick, full, KICK_NO_HIT, out, 256u);
        for (n = 0u; n < 256u; n++) silent &= out[n] == 0;
    }
    check("no hit since rest: silence with every MOD LEVEL at its top", silent);
    kick_rest(&kick);
    for (call = 0u; call < 400u; call++) {
        kick_render(&kick, none, call % 20u == 0u ? (int32_t)(call % 256u) : KICK_NO_HIT, out, 256u);
        for (n = 0u; n < 256u; n++) silent &= out[n] == 0;
    }
    check("every MOD LEVEL at 0: silence, with a hit each 116 ms", silent);
    /* a rest stops what rings */
    kick_rest(&kick);
    kick_render(&kick, full, 0, out, 256u);
    for (call = 0u; call < 20u; call++) kick_render(&kick, full, KICK_NO_HIT, out, 256u);
    kick_rest(&kick);
    for (call = 0u; call < 100u; call++) {
        kick_render(&kick, full, KICK_NO_HIT, out, 256u);
        for (n = 0u; n < 256u; n++) silent &= out[n] == 0;
    }
    check("after a rest nothing rings", silent);
}

/* a MOD LEVEL moved to 0 while the kick plays: two calls after the glide's call the texture is off, and once the
 * glide's call is over (it is silent 2 calls after the move; checked from 30 calls, a slack left from the days of the click's low cuts' tail)
 * the kick is silent for good (each part alone, then all three) */
static void down_to_nothing(void)
{
    static kick_t kick;
    int32_t out[256];
    uint32_t part, call, n, k;
    char what[200];
    for (part = 0u; part <= KICK_PARTS; part++) {
        int32_t high[KICK_PARTS] = { 0, 0, 0 }, none[KICK_PARTS] = { 0, 0, 0 };
        int silent = 1, off = 1;
        for (k = 0u; k < KICK_PARTS; k++)
            if (part == KICK_PARTS || k == part) high[k] = KICK_MOD_TOP;
        kick_rest(&kick);
        for (call = 0u; call < 400u; call++) {      /* calls of 250 (no power of 2): 1.1 s at the top, then 1.1 s at 0; a hit each 20 calls (113 ms) */
            kick_render(&kick, call < 200u ? high : none, call % 20u == 0u ? (int32_t)(call * 37u % 250u) : KICK_NO_HIT, out, 250u);
            if (call >= 203u) off &= kick.texture_on == 0u;
            if (call >= 230u)
                for (n = 0u; n < 250u; n++) silent &= out[n] == 0;
        }
        snprintf(what, sizeof what, "%s from 127 to 0 while it plays: silent after 30 calls", part == KICK_PARTS ? "all three" : part == KICK_CLICK ? "the click" :
            part == KICK_BODY ? "the body" : "the texture");
        check(what, silent);
        snprintf(what, sizeof what, "%s from 127 to 0 while it plays: the texture is off", part == KICK_PARTS ? "all three" : part == KICK_CLICK ? "the click" :
            part == KICK_BODY ? "the body" : "the texture");
        check(what, off);
    }
}

/* after one hit at every MOD LEVEL's top, once every tail is over, the output is back at 0 (no stuck DC, no ring of the rounding) */
static void back_to_nothing(void)
{
    static kick_t kick;
    int32_t out[256], full[KICK_PARTS] = { KICK_MOD_TOP, KICK_MOD_TOP, KICK_MOD_TOP }, most = 0;
    uint32_t call, n;
    char what[160];
    kick_rest(&kick);
    for (call = 0u; call * 256u < (uint32_t)(10.0 * RATE); call++) {
        kick_render(&kick, full, call == 0u ? 0 : KICK_NO_HIT, out, 256u);
        if (call * 256u > (uint32_t)(9.0 * RATE))
            for (n = 0u; n < 256u; n++) most = out[n] > most ? out[n] : -out[n] > most ? -out[n] : most;
    }
    snprintf(what, sizeof what, "9 s after one hit the output is within 4 of 0 (%d)", most);
    check(what, most <= 4);
}

/* the kick has no low cut (2026-12-03): nothing in it blocks a DC, so nothing may hold one. A hit from rest starts with no step (the body
 * and the texture at 0; the click at its own first sample, 1176 here, 3.6 % of full scale), and once its life and the texture's
 * tail are over the output is exactly 0, not within 4 of it: each part alone, then all three. Then a kick that rests as
 * drone.h rests it, after its output has been 0 for KICK_QUIET_FRAMES, plays exactly 0 */
static void no_stuck_value(void)
{
    static kick_t kick;
    int32_t out[256];
    uint32_t part, call, n, k, quiet, resting;
    char what[200];
    for (part = 0u; part <= KICK_PARTS; part++) {
        int32_t mod[KICK_PARTS] = { 0, 0, 0 }, first = 0;
        int zero = 1, idle = 1;
        for (k = 0u; k < KICK_PARTS; k++)
            if (part == KICK_PARTS || k == part) mod[k] = KICK_MOD_TOP;
        kick_rest(&kick);
        quiet = resting = 0u;
        for (call = 0u; call * 256u < (uint32_t)(10.0 * RATE); call++) {
            int32_t hit = call == 0u ? 0 : KICK_NO_HIT;
            if (hit == KICK_NO_HIT && quiet >= KICK_QUIET_FRAMES && !kick_playing(&kick)) {
                if (!resting) kick_hush(&kick);
                resting = 1u;
                kick_idle(&kick, mod, out, 256u);
            } else {
                resting = 0u;
                kick_render(&kick, mod, hit, out, 256u);
            }
            if (call == 0u) first = out[0];
            for (n = 0u; n < 256u; n++) {
                quiet = out[n] ? 0u : quiet + 1u;
                if (call * 256u > (uint32_t)(9.0 * RATE)) zero &= out[n] == 0;
                if (resting) idle &= out[n] == 0;
            }
        }
        snprintf(what, sizeof what, "%s: the first frame is %d, no step (the click's own start at most 1200)", part == KICK_PARTS ? "all three" : part == KICK_CLICK ? "the click" :
            part == KICK_BODY ? "the body" : "the texture", first);
        check(what, part == KICK_CLICK || part == KICK_PARTS ? first >= -1200 && first <= 1200 : first == 0);
        snprintf(what, sizeof what, "%s: 9 s after one hit the output is exactly 0", part == KICK_PARTS ? "all three" : part == KICK_CLICK ? "the click" :
            part == KICK_BODY ? "the body" : "the texture");
        check(what, zero);
        snprintf(what, sizeof what, "%s: at rest after the quiet time its output is exactly 0", part == KICK_PARTS ? "all three" : part == KICK_CLICK ? "the click" :
            part == KICK_BODY ? "the body" : "the texture");
        check(what, idle);
    }
}

/* never past +-32767: every MOD LEVEL 0, 64 or 127, a hit each 50 ms; then MOD LEVELs that jump each call */
static void in_range(void)
{
    static kick_t kick;
    static const int32_t places[3] = { 0, 64 * 256, KICK_MOD_TOP };
    int32_t out[256], mod[KICK_PARTS];
    uint32_t combo, call, n, k, gap = (uint32_t)(0.05 * RATE), seed = 12345u, since = 0u;
    int ok = 1;
    char what[160];
    for (combo = 0u; combo < 27u; combo++) {
        uint32_t at = 0u, next = 0u;
        for (k = 0u, n = combo; k < KICK_PARTS; k++, n /= 3u) mod[k] = places[n % 3u];
        kick_rest(&kick);
        for (call = 0u; call < 100u; call++) {
            int32_t hit = KICK_NO_HIT;
            if (next < at + 256u) {
                hit = (int32_t)(next - at);
                next += gap;
            }
            kick_render(&kick, mod, hit, out, 256u);
            for (n = 0u; n < 256u; n++) ok &= out[n] >= -32767 && out[n] <= 32767;
            at += 256u;
        }
        snprintf(what, sizeof what, "within +-32767, MOD LEVELs %d %d %d", mod[0] / 256, mod[1] / 256, mod[2] / 256);
        check(what, ok);
    }
    kick_rest(&kick);
    for (call = 0u; call < 4000u; call++) {      /* MOD LEVELs at random each call, out of range too, calls of 1 .. 256 frames */
        uint32_t frames;
        int32_t hit = KICK_NO_HIT;
        for (k = 0u; k < KICK_PARTS; k++) {
            seed = seed * 1664525u + 1013904223u;
            mod[k] = (int32_t)(seed >> 16) - 2000;      /* -2000 .. 63535: clamped to 0 .. KICK_MOD_TOP */
        }
        seed = seed * 1664525u + 1013904223u;
        frames = 1u + (seed >> 24);
        if (since >= gap) {
            hit = (int32_t)(seed % frames);
            since = 0u;
        }
        since += frames;
        seed = seed * 1664525u + 1013904223u;
        kick_render(&kick, mod, hit, out, frames);
        for (n = 0u; n < frames; n++) ok &= out[n] >= -32767 && out[n] <= 32767;
    }
    check("within +-32767 with MOD LEVELs at random each call", ok);
}

/* a hit at frame n of a call starts at frame n: before it the output is the one with no hit, at it the output moves */
static void hit_frame(void)
{
    static kick_t kick, twin;
    int32_t out[256], twin_out[256], full[KICK_PARTS] = { KICK_MOD_TOP, KICK_MOD_TOP, KICK_MOD_TOP };
    uint32_t call, n, same = 1u;
    kick_rest(&kick);
    kick_render(&kick, full, 100, out, 256u);
    for (n = 0u; n < 100u; n++) same &= out[n] == 0;
    check("from rest, a hit at frame 100: frames 0 .. 99 are silent", same);
    check("from rest, a hit at frame 100: frame 100 sounds", out[100] != 0);
    kick_rest(&kick);
    kick_rest(&twin);
    for (call = 0u; call < 30u; call++) {      /* the same 30 calls, then a hit at frame 77 in one only */
        kick_render(&kick, full, call == 0u ? 5 : KICK_NO_HIT, out, 256u);
        kick_render(&twin, full, call == 0u ? 5 : KICK_NO_HIT, twin_out, 256u);
    }
    kick_render(&kick, full, 77, out, 256u);
    kick_render(&twin, full, KICK_NO_HIT, twin_out, 256u);
    same = 1u;
    for (n = 0u; n < 77u; n++) same &= out[n] == twin_out[n];
    check("a hit at frame 77 while a hit sounds: frames 0 .. 76 are as with no hit", same);
    check("a hit at frame 77 while a hit sounds: frame 77 is not as with no hit", out[77] != twin_out[77]);
}

/* a MOD LEVEL that moves between two calls adds no click: the largest step of a frame after the move is at most the largest
 * step of the two cases that do not move (the MOD LEVELs before and after, the whole time) plus GLIDE_ROOM */
static uint32_t largest_step(const int32_t *w, uint32_t from, uint32_t to)
{
    uint32_t n, most = 0u;
    for (n = from; n < to; n++) {
        int32_t d = w[n] - w[n - 1u];
        uint32_t step = (uint32_t)(d < 0 ? -d : d);
        most = step > most ? step : most;
    }
    return most;
}
static void play_moving(const int32_t before[KICK_PARTS], const int32_t after[KICK_PARTS], uint32_t move_at, int32_t *out, uint32_t frames)
{
    static kick_t kick;
    uint32_t at;
    kick_rest(&kick);
    for (at = 0u; at < frames; at += 256u) kick_render(&kick, at < move_at ? before : after, at == 0u ? 0 : KICK_NO_HIT, out + at, 256u);
}
static void glide(void)
{
    static int32_t moving[8192], from_twin[8192], to_twin[8192];
    static const uint32_t moves[2] = { 1024u, 4096u };      /* at 23 ms (the body and the click at their loudest) and at 93 ms */
    uint32_t part, way, m, most = 0u;
    char what[200];
    for (part = 0u; part <= KICK_PARTS; part++)      /* each part alone, then all three */
        for (way = 0u; way < 2u; way++)
            for (m = 0u; m < 2u; m++) {
                int32_t low[KICK_PARTS] = { 0, 0, 0 }, high[KICK_PARTS] = { 0, 0, 0 };
                const int32_t *before, *after;
                uint32_t k, step, room;
                for (k = 0u; k < KICK_PARTS; k++)
                    if (part == KICK_PARTS || k == part) high[k] = KICK_MOD_TOP;
                    else low[k] = high[k] = 64 * 256;      /* the others play in the middle */
                before = way ? high : low;
                after = way ? low : high;
                play_moving(before, after, moves[m], moving, 8192u);
                play_moving(before, before, moves[m], from_twin, 8192u);
                play_moving(after, after, moves[m], to_twin, 8192u);
                step = largest_step(moving, moves[m], moves[m] + 1024u);
                room = largest_step(from_twin, moves[m], moves[m] + 1024u);
                k = largest_step(to_twin, moves[m], moves[m] + 1024u);
                room = (k > room ? k : room) + GLIDE_ROOM;
                most = step + GLIDE_ROOM > room && step + GLIDE_ROOM - room > most ? step + GLIDE_ROOM - room : most;
                snprintf(what, sizeof what, "%s %s at frame %u: the largest step %u, at most %u", part == KICK_PARTS ? "all three" : part == KICK_CLICK ? "the click" :
                    part == KICK_BODY ? "the body" : "the texture", way ? "from 127 to 0" : "from 0 to 127", moves[m], step, room);
                check(what, step <= room);
            }
    printf("glide: the largest step beyond the cases that do not move: %u (room %d)\n", most, GLIDE_ROOM);
}

/* a hit on a kick that sounds makes no step: what the kick gave is held and fades in 2 ms under the new hit. `hits` frames, each but the last with a
 * DECAY 100000 frames longer (kick_longer), so that the body is up when the next one lands. No step bigger than a hit's from rest, and the fade's slope */
#define OVER_FROM 4000u
#define OVER_ROOM 100u        /* the 88 frames of the fade, and some more */
#define OVER_SLOPE 400        /* what moves beside the new hit in a frame: the fade itself, a full scale in 88 (373), and the texture that still rings from the hit before (up to 394 in all, with the
                               * engine of a15b1d7 too: 2615 against 2221 with a gate of 2000 frames; with TEXTURE 0 it is 150) */
static void play_hits(const int32_t mod[KICK_PARTS], const uint32_t *hits, uint32_t count, int32_t *out, uint32_t frames)
{
    static kick_t kick;
    uint32_t at = 0u, next = 0u;
    kick_rest(&kick);
    while (at < frames) {
        uint32_t n = frames - at > 256u ? 256u : frames - at;
        int32_t hit = KICK_NO_HIT;
        if (next < count && hits[next] == at) {
            kick_longer(&kick, next + 1u < count ? 100000u : 0u);
            hit = 0;
            next++;
        }
        if (next < count && hits[next] - at < n) n = hits[next] - at;
        kick_render(&kick, mod, hit, out + at, n);
        at += n;
    }
}
static void hit_over_hit(void)
{
    static const int32_t sets[3][KICK_PARTS] = { { 0, 127, 0 }, { 64, 64, 64 }, { 127, 127, 127 } };
    static const char *const names[3] = { "the body alone", "all at 64", "all at 127" };
    int32_t mod[KICK_PARTS];
    uint32_t set, from, k;
    char what[200];
    for (set = 0u; set < 3u; set++) {
        uint32_t rest_hit = 0u, most[2] = { 0u, 0u }, plain;
        mods_of(sets[set], mod);
        play_hits(mod, &rest_hit, 1u, wave, 8192u);
        plain = largest_step(wave, 1u, OVER_ROOM);
        for (from = OVER_FROM; from < OVER_FROM + 900u; from += 29u)      /* anywhere in a cycle of the body */
            for (k = 0u; k < 2u; k++) {
                uint32_t hits[3] = { 0u, from, from + 44u }, step;      /* one hit over the body, then a second one in its 2 ms */
                play_hits(mod, hits, 2u + k, wave, 8192u);
                step = largest_step(wave, from, from + (k ? 44u : 0u) + OVER_ROOM);
                most[k] = step > most[k] ? step : most[k];
            }
        for (k = 0u; k < 2u; k++) {
            snprintf(what, sizeof what, "%s: %s: the largest step %u, a hit's from rest %u", names[set], k ? "a second hit in the 2 ms after it" : "a hit over a held body", most[k], plain);
            printf("%s\n", what);
            check(what, most[k] <= plain + OVER_SLOPE);
        }
    }
}

/* the held value is gone after 2 ms (with no voice it is all there is), after kick_hush and after kick_rest */
static void held_is_gone(void)
{
    static kick_t kick, twin;
    int32_t out[256], twin_out[256], full[KICK_PARTS] = { KICK_MOD_TOP, KICK_MOD_TOP, KICK_MOD_TOP };
    uint32_t way, n, call;
    int same = 1, silent = 1;
    for (way = 0u; way < 2u; way++) {      /* a hit held over another one, to 10 frames into its fade, then hushed: the next hit is a first hit, to the sample */
        kick_rest(&kick);
        kick_rest(&twin);
        kick_longer(&kick, 100000u);
        for (call = 0u; call < 8u; call++) {
            kick_render(&kick, full, call ? KICK_NO_HIT : 0, out, 256u);
            kick_render(&twin, full, KICK_NO_HIT, twin_out, 256u);
        }
        kick_render(&kick, full, 0, out, 10u);
        kick_render(&twin, full, KICK_NO_HIT, twin_out, 10u);
        check("10 frames after a hit on a kick that sounds, the value before it is there", kick.held_fade > 0);
        if (way == 0u) {
            kick_hush(&kick);
            check("hushed: nothing plays", !kick_playing(&kick));
            kick_render(&kick, full, KICK_NO_HIT, out, 256u);
            kick_render(&twin, full, KICK_NO_HIT, twin_out, 256u);
            for (n = 0u; n < 256u; n++) silent &= out[n] == 0;
            check("hushed with a value that fades: silent at once", silent);
            for (call = 0u; call < 4u; call++) {
                kick_render(&kick, full, call ? KICK_NO_HIT : 0, out, 256u);
                kick_render(&twin, full, call ? KICK_NO_HIT : 0, twin_out, 256u);
                same &= !memcmp(out, twin_out, sizeof out);
            }
            check("hushed with a value that fades: the next hit is a first hit, to the sample", same);
        } else {
            kick_rest(&twin);
            kick_rest(&kick);
            check("kick_rest: nothing of it is left", !memcmp(&kick, &twin, sizeof kick));
        }
    }
    kick_rest(&kick);      /* the 2 ms: 88 frames of the fade, over in the 89th. The new voice is stopped after its first frame, so the fade plays alone */
    kick_longer(&kick, 100000u);
    for (call = 0u; call < 8u; call++) kick_render(&kick, full, call ? KICK_NO_HIT : 0, out, 256u);
    kick_render(&kick, full, 0, out, 1u);
    kick.voice.on = 0u;
    kick_render(&kick, full, KICK_NO_HIT, out, 87u);
    check("the new voice has ended, and the value before it still fades at 88 frames: the kick plays", !kick.voice.on && kick.held_fade > 0 && kick_playing(&kick));
    kick_render(&kick, full, KICK_NO_HIT, out, 1u);
    check("at 89 frames, 2 ms, it is gone: nothing plays", !kick.held_fade && !kick_playing(&kick));
}

/* a hit after a rest against the same hit after the same silence with no rest. The kick rests (kick_hush once, then kick_idle a call) as the
 * FM-1 rests it: no hit in the call, no voice, and its output at 0 for KICK_QUIET_FRAMES; the twin never rests. Both get the same calls
 * of 250 frames (no power of 2: the hit falls at another place of the /4 and /8 grid with each length of silence). `in_rest`: the MOD
 * LEVELs while it rests (0: as `mod`). `first_hit` 0: no hit before the silence. The worst gap of a frame from the first rest on, the
 * rest and the hit after it; -1 if the kick had not rested when the hit after the silence came, -2 if the two differ before it rests (they must be the same, to the bit) */
static int32_t rest_gap(const int32_t mod[KICK_PARTS], const int32_t *in_rest, uint32_t first_hit, uint32_t silence, int32_t hit_at)
{
    static kick_t kick, twin;
    int32_t out[250], twin_out[250], gap = 0;
    uint32_t call, n, quiet = 0u, resting = 0u, rested = 0u;
    kick_rest(&kick);
    kick_rest(&twin);
    for (call = 0u; call < first_hit + silence + 400u; call++) {
        int32_t hit = (first_hit && call == first_hit) || call == first_hit + silence ? hit_at : KICK_NO_HIT;
        const int32_t *now = resting && in_rest ? in_rest : mod;
        if (call == first_hit + silence && !rested) return -1;
        if (hit == KICK_NO_HIT && quiet >= KICK_QUIET_FRAMES && !kick_playing(&kick)) {
            if (!resting) kick_hush(&kick);
            resting = rested = 1u;
            kick_idle(&kick, now, out, 250u);
        } else {
            resting = 0u;
            kick_render(&kick, now, hit, out, 250u);
        }
        kick_render(&twin, now, hit, twin_out, 250u);
        for (n = 0u; n < 250u; n++) {
            int32_t d = out[n] > twin_out[n] ? out[n] - twin_out[n] : twin_out[n] - out[n];
            quiet = out[n] ? 0u : quiet + 1u;
            if (!rested && d) return -2;
            gap = d > gap ? d : gap;
        }
    }
    return gap;
}
static void rest(void)
{
    static const int32_t sets[4][KICK_PARTS] = { { 64, 64, 64 }, { 127, 127, 127 }, { 64, 64, 0 }, { 30, 100, 90 } };
    static const char *const names[4] = { "the start", "the tops", "TEXTURE 0", "30 100 90" };
    static const int32_t hits[3] = { 0, 37, 249 };
    static const uint32_t silences[3] = { 853u, 1153u, 1502u };      /* 4.8 .. 8.5 s */
    int32_t mod[KICK_PARTS], top[KICK_PARTS] = { KICK_MOD_TOP, KICK_MOD_TOP, KICK_MOD_TOP }, worst, gap, never, moved;
    uint32_t set, h, s, k;
    char what[200];
    for (set = 0u; set < 4u; set++) {
        mods_of(sets[set], mod);
        worst = 0;
        for (h = 0u; h < 3u; h++)
            for (s = 0u; s < 3u; s++) {
                gap = rest_gap(mod, 0, 2u, silences[s], hits[h]);
                snprintf(what, sizeof what, "%s, a hit at frame %d after %u calls of silence: it rested, and the rest and the hit after it are within 2 of the twin (%d)",
                         names[set], hits[h], silences[s], gap);
                check(what, gap >= 0 && gap <= 2);
                worst = gap > worst ? gap : worst;
            }
        never = rest_gap(mod, 0, 0u, 600u, 37);
        snprintf(what, sizeof what, "%s: no hit since kick_rest: it rests, and its first hit is within 2 of the twin (%d)", names[set], never);
        check(what, never >= 0 && never <= 2);
        moved = rest_gap(mod, top, 2u, 853u, 37);
        snprintf(what, sizeof what, "%s: every MOD LEVEL up to its top while it rests: the rest and the hit after it within 2 (%d)", names[set], moved);
        check(what, moved >= 0 && moved <= 2);
        printf("rest, %s: the worst gap against the twin with no rest: after a silence %d, never hit %d, MOD LEVELs up in the rest %d\n", names[set], worst, never, moved);
    }
    for (k = 0u; k < KICK_PARTS; k++) mod[k] = 64 * 256;
    gap = rest_gap(mod, 0, 2u, 60u, 37);
    check("a silence shorter than its life and KICK_QUIET_FRAMES (0.34 s): it does not rest", gap == -1);
}

/* the sound pinned to the sample: a hash (FNV-1a over the bytes) of every sample of a long script, taken from a plain engine that runs one
 * frame at a time (2026-12-03, local/kick_one/ref, not in git), not from this one: the kick of three parts, and one value held at a hit. Hits at many
 * frames and gaps, the MOD LEVELs through 0, the middle and the top (and moving each call for a while), calls of 1 .. 256
 * frames, and rests as drone.h takes them (kick_hush, kick_idle), muted ones too: each call's way is in the hash. A change that only makes
 * the kick cost less keeps it */
static void pinned(void)
{
    static kick_t kick;
    static const int32_t places[4] = { 0, 64 * 256, KICK_MOD_TOP, 0 };
    static const uint32_t gaps[8] = { 43u, 3u, 11u, 43u, 120u, 1500u, 7u, 600u };
    int32_t out[256], mod[KICK_PARTS] = { 0, 0, 0 }, most = 0;
    uint32_t call, n, k, seed = 2024u, h = 0x811c9dc5u, frames, gap = 43u, since = 0u, quiet = KICK_QUIET_FRAMES, resting = 0u;
    char what[160];
    kick_rest(&kick);
    for (call = 0u; call < 24000u; call++) {
        int32_t hit = KICK_NO_HIT;
        uint32_t muted = call % 6000u >= 5000u && call % 6000u < 5400u, moving = call % 3000u >= 2000u && call % 3000u < 2300u;
        if (call % 300u == 0u || moving)      /* each MOD LEVEL at 0, the middle, the top or anywhere */
            for (k = 0u; k < KICK_PARTS; k++) {
                seed = seed * 1664525u + 1013904223u;
                mod[k] = seed >> 30 == 3u ? (int32_t)((seed >> 8) % (KICK_MOD_TOP + 1u)) : places[seed >> 30];
            }
        if (call % 300u == 0u) gap = gaps[(seed >> 12) & 7u];
        seed = seed * 1664525u + 1013904223u;
        frames = seed & 3u ? 256u : 1u + (seed >> 24);
        if (++since >= gap) {
            hit = (int32_t)((seed >> 8) % frames);
            since = 0u;
        }
        if (muted || (hit == KICK_NO_HIT && quiet >= KICK_QUIET_FRAMES && !kick_playing(&kick))) {
            if (resting != (muted ? 2u : 1u)) {
                kick_hush(&kick);
                h = (h ^ (2u + muted)) * 0x01000193u;      /* where it rests is pinned too */
            }
            resting = muted ? 2u : 1u;
            kick_idle(&kick, mod, out, frames);
        } else {
            resting = 0u;
            kick_render(&kick, mod, hit, out, frames);
        }
        h = (h ^ resting) * 0x01000193u;
        for (n = 0u; n < frames; n++) {
            quiet = out[n] ? 0u : quiet < KICK_QUIET_FRAMES ? quiet + 1u : KICK_QUIET_FRAMES;
            most = out[n] > most ? out[n] : -out[n] > most ? -out[n] : most;
            for (k = 0u; k < 32u; k += 8u) h = (h ^ (((uint32_t)out[n] >> k) & 255u)) * 0x01000193u;
        }
    }
    printf("pinned: the script's hash %08x, its loudest sample %d\n", h, most);
#if KICK_TEXTURE_EVERY == 8u
    snprintf(what, sizeof what, "the script's every sample, the texture one frame in 8: hash %08x", h);
    check(what, h == 0x73a302d1u);
#elif KICK_TEXTURE_EVERY == 4u
    snprintf(what, sizeof what, "the script's every sample, the texture one frame in 4: hash %08x", h);
    check(what, h == 0x68d82753u);
#elif KICK_TEXTURE_EVERY == 1u
    snprintf(what, sizeof what, "the script's every sample, every part at the full rate: hash %08x", h);
    check(what, h == 0xda58f7c4u);
#else
    (void)what;
#endif
}

static void mod_percent(void)
{
    check("kick_mod_percent(0) is 0", kick_mod_percent(0u) == 0u);
    check("kick_mod_percent(64) is 50", kick_mod_percent(64u) == 50u);
    check("kick_mod_percent(127) is 100", kick_mod_percent(127u) == 100u);
    check("kick_mod_percent past 127 is 100", kick_mod_percent(200u) == 100u);
}

/* the body's DECAY made longer by a hit's gate (kick_longer; Kevin, 2026-12-21: "use a decay from the trigger, but make it longer if the gate is longer, so the kick doesn't
 * sound sustained"): it falls from the hit, never flat, it is over LONGER frames later, and for one hit only */
#define LONGER_FRAMES 11025u        /* 250 ms */
static void longer_hit(kick_t *kick, const int32_t mod[KICK_PARTS], uint32_t longer, int32_t *out)      /* from rest, the hit's first call */
{
    kick_rest(kick);
    kick_longer(kick, longer);
    kick_render(kick, mod, 0, out, 256u);
}
static void longer_falls(void)
{
    static const int32_t body_at[3] = { 40 * 256, 64 * 256, KICK_MOD_TOP };
    static const uint32_t more[4] = { 0u, 2205u, LONGER_FRAMES, 100000u };
    static kick_t kick;
    int32_t out[256];
    uint32_t b, m, falls = 1u, more_of_it = 1u, over = 1u;
    for (b = 0u; b < 3u; b++) {
        int32_t mod[KICK_PARTS] = { 0, body_at[b], 0 }, shorter = 0;
        for (m = 0u; m < 4u; m++) {
            uint32_t decay, attack, at = 256u;
            int32_t level;
            longer_hit(&kick, mod, more[m], out);
            decay = (80u << 24) / kick.decay16, attack = (16u << 24) / kick.attack16 + 256u;      /* the plain DECAY and the ATTACK, in frames */
            level = 0x7FFFFFFF;
            for (; at < decay + more[m]; at += 256u) {
                kick_render(&kick, mod, KICK_NO_HIT, out, 256u);
                if (at > attack && kick.voice.level >= 256) falls &= kick.voice.level < level;      /* after the ATTACK, each call lower than the one before */
                level = kick.voice.level;
                if (at <= decay && decay < at + 256u) {      /* where the plain DECAY is over: the longer it is, the more there is of it */
                    more_of_it &= level > shorter;
                    shorter = level;
                }
            }
            over &= kick.voice.u_decay > (5u << 24) - (1u << 22) && kick.voice.u_decay < (5u << 24) + (1u << 22);      /* 5 time constants (-43 dB) at DECAY + LONGER */
        }
    }
    check("the body falls from the hit at every length: after its ATTACK each call is lower than the one before, never flat", falls);
    check("the longer it is, the more body there is where the plain DECAY is over", more_of_it);
    check("the DECAY is over (5 time constants) at its own time and the frames it is longer by, at BODY 40, 64 and 127", over);
}
/* a voice that ends is silent by then, whatever its length: no step at its end */
static void longer_ends(void)
{
    static const uint32_t more[4] = { 0u, 1u, 3000u, 100000u };
    static const int32_t body_at[2] = { 64 * 256, KICK_MOD_TOP };
    static kick_t kick;
    int32_t out[256];
    uint32_t b, m, silent = 1u, on = 1u, off = 1u;
    for (b = 0u; b < 2u; b++)
        for (m = 0u; m < 4u; m++) {
            int32_t mod[KICK_PARTS] = { 0, body_at[b], 0 };
            uint32_t life, n;
            longer_hit(&kick, mod, more[m], out);
            life = kick.life + 3u * more[m];
            for (n = 256u; n < life - 1u; n += 256u) kick_render(&kick, mod, KICK_NO_HIT, out, life - 1u - n > 256u ? 256u : life - 1u - n);
            on &= kick.voice.on == 1u;
            silent &= kick.voice.level < 256 && !kick.last_b;
            kick_render(&kick, mod, KICK_NO_HIT, out, 2u);
            off &= kick.voice.on == 0u;
        }
    check("the voice lives three times the frames it is longer by more than a plain one, then ends", on && off);
    check("and its body is silent before its end: no step there", silent);
}
static void longer(void)
{
    static kick_t kick, twin;
    int32_t body[KICK_PARTS] = { 0, 64 * 256, 0 }, full[KICK_PARTS] = { KICK_MOD_TOP, KICK_MOD_TOP, KICK_MOD_TOP };
    static int32_t out[256], twin_out[256];
    uint32_t call, n;
    int32_t top = 0;
    longer_falls();
    longer_ends();
    kick_rest(&kick);      /* for one hit only: the second hit's voice is a plain hit's, to the byte */
    kick_longer(&kick, 5000u);
    kick_render(&kick, body, 0, out, 256u);
    check("a hit takes the frames: none are left for the next", kick.longer_next == 0u);
    kick_render(&kick, body, 0, out, 256u);
    kick_rest(&twin);
    kick_render(&twin, body, 0, twin_out, 256u);
    kick_render(&twin, body, 0, twin_out, 256u);
    check("a second hit with no kick_longer is a plain hit's voice, to the byte", memcmp(&kick.voice, &twin.voice, sizeof kick.voice) == 0);
    check("BODY moved in the note: its new DECAY, longer by the same frames", (longer_hit(&kick, body, 5000u, out), kick_render(&kick, full, KICK_NO_HIT, out, 256u),
          kick.voice.decay16 == (80u << 24) / ((80u << 24) / kick.decay16 + 5000u)));
    check("the longest there is (32 steps of 1/4 at 10 BPM, twice: 17 million frames) still falls", kick_decay16_of(kick.decay16, 17000000u) > 0u);
    kick_rest(&kick);      /* never past 16 bits */
    kick_longer(&kick, 100000u);
    for (call = 0u; call < 400u; call++) {
        kick_render(&kick, full, call == 0u ? 0 : KICK_NO_HIT, out, 256u);
        for (n = 0u; n < 256u; n++) top = out[n] > top ? out[n] : -out[n] > top ? -out[n] : top;
    }
    check("a DECAY 100000 frames longer at every MOD LEVEL 127: never past 32767", top <= 32767);
}

int main(void)
{
    printf("sizeof(kick_t) %u bytes, texture every %u frames\n", (unsigned)sizeof(kick_t), (unsigned)KICK_TEXTURE_EVERY);
    golden_cases();
    silence();
    down_to_nothing();
    back_to_nothing();
    no_stuck_value();
    in_range();
    hit_frame();
    glide();
    hit_over_hit();
    held_is_gone();
    mod_percent();
    longer();
    rest();
    pinned();
    printf("kick_test: %s\n", failed ? "FAIL" : "ok");
    return failed;
}

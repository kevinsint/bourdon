/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Kevin Sint */
#ifndef RUNGLER_H
#define RUNGLER_H

#include <stdint.h>

/* ---- The RUNGLER voice: two oscillators, A and B, and a shift register of 8 bits that they drive and that drives them. ----
 * The Voice Lab page's engine (voices/rungler/engine.js, makeRunglerCore) in whole numbers, to the bit: tests/rungler_test.c checks it against the page's samples.
 * Each rising edge of B's square clocks the register: it shifts right, and its new first bit is A's square at that moment, or (by LOOP) its own last bit put back.
 * The last three bits are the rung, 0 .. 7. The rung bends both oscillators: A up and B down, from their own notes, by RUNG, up to 3 octaves at RUNG 127.
 * The sound is A's triangle blended (TONE) into the exclusive-or of the two squares.
 * FREQ is A's note and comes as a phase step (drone_step_q8's); the four knobs come as `value`. */

enum { RUNGLER_RATE, RUNGLER_RUNG, RUNGLER_LOOP, RUNGLER_TONE, RUNGLER_NVALUE };      /* RATE is the clock of B */
enum { RUNGLER_RUNGS = 8, RUNGLER_BEND_Q8 = 9216, RUNGLER_LOOP_TOP = 65536, RUNGLER_TONE_TOP = 16384 };      /* a full rung is 3 octaves in 1/256 semitone */

typedef struct {
    uint32_t bits;                      /* the register: the first bit is bit 7 */
    uint32_t chance;                    /* the random number of LOOP's choice */
    uint32_t phase_a, phase_b;          /* 2^32 a cycle */
    int32_t step_a[RUNGLER_RUNGS];      /* A's and B's phase step for each rung, where the last call ended */
    int32_t step_b[RUNGLER_RUNGS];
    int32_t loop, tone;                 /* the chance of LOOP in 1/65536 and TONE's blend in 1/16384, where the last call ended */
    uint32_t fresh;                     /* 1 after rest: the first call takes its values at once, with no glide */
} rungler_t;

/* B's phase step for each RATE 0 .. 127: round(0.2 Hz * 10000^(RATE / 127) * 2^32 / (24000000 / 544)). A table, so that no float is run */
static const uint32_t rungler_rate_step[128] = {
    19471u, 20935u, 22510u, 24203u, 26023u, 27981u,
    30085u, 32348u, 34781u, 37397u, 40210u, 43235u,
    46487u, 49983u, 53743u, 57785u, 62132u, 66805u,
    71830u, 77233u, 83042u, 89288u, 96004u, 103225u,
    110990u, 119338u, 128314u, 137966u, 148343u, 159501u,
    171498u, 184398u, 198268u, 213181u, 229215u, 246456u,
    264994u, 284926u, 306357u, 329400u, 354177u, 380817u,
    409461u, 440259u, 473374u, 508980u, 547263u, 588427u,
    632686u, 680275u, 731443u, 786460u, 845615u, 909220u,
    977608u, 1051141u, 1130205u, 1215215u, 1306620u, 1404899u,
    1510572u, 1624192u, 1746359u, 1877714u, 2018950u, 2170809u,
    2334090u, 2509653u, 2698422u, 2901388u, 3119622u, 3354270u,
    3606567u, 3877842u, 4169521u, 4483139u, 4820347u, 5182918u,
    5572761u, 5991927u, 6442621u, 6927214u, 7448257u, 8008492u,
    8610866u, 9258548u, 9954947u, 10703726u, 11508827u, 12374485u,
    13305254u, 14306034u, 15382089u, 16539081u, 17783099u, 19120687u,
    20558885u, 22105260u, 23767948u, 25555698u, 27477917u, 29544720u,
    31766981u, 34156393u, 36725530u, 39487908u, 42458064u, 45651626u,
    49085398u, 52777447u, 56747201u, 61015547u, 65604944u, 70539542u,
    75845304u, 81550149u, 87684095u, 94279416u, 101370817u, 108995611u,
    117193918u, 126008876u, 135486867u, 145677763u, 156635186u, 168416791u,
    181084572u, 194705184u,
};
/* the RATE shown, in millihertz: round(1000 * 0.2 Hz * 10000^(RATE / 127)) */
static const uint32_t rungler_rate_mhz[128] = {
    200u, 215u, 231u, 249u, 267u, 287u, 309u, 332u,
    357u, 384u, 413u, 444u, 478u, 513u, 552u, 594u,
    638u, 686u, 738u, 793u, 853u, 917u, 986u, 1060u,
    1140u, 1226u, 1318u, 1417u, 1524u, 1638u, 1762u, 1894u,
    2037u, 2190u, 2354u, 2532u, 2722u, 2927u, 3147u, 3384u,
    3638u, 3912u, 4206u, 4522u, 4862u, 5228u, 5621u, 6044u,
    6499u, 6988u, 7513u, 8078u, 8686u, 9339u, 10042u, 10797u,
    11609u, 12483u, 13422u, 14431u, 15517u, 16684u, 17938u, 19288u,
    20739u, 22298u, 23976u, 25779u, 27718u, 29803u, 32045u, 34455u,
    37046u, 39833u, 42829u, 46051u, 49514u, 53239u, 57243u, 61549u,
    66178u, 71156u, 76508u, 82263u, 88450u, 95103u, 102257u, 109948u,
    118218u, 127110u, 136671u, 146951u, 158004u, 169888u, 182667u, 196407u,
    211180u, 227064u, 244143u, 262507u, 282252u, 303482u, 326309u, 350852u,
    377242u, 405617u, 436127u, 468931u, 504202u, 542127u, 582904u, 626748u,
    673890u, 724578u, 779078u, 837678u, 900686u, 968433u, 1041275u, 1119596u,
    1203809u, 1294356u, 1391713u, 1496393u, 1608947u, 1729967u, 1860090u, 2000000u,
};
/* 2^(n / 12) for n 0 .. 11 and 2^(n / 3072) for n 0 .. 255, both in 1/65536: a bend of x in 1/256 semitone is
 * coarse[x >> 8 mod 12] * fine[x & 255] / 65536, times 2 for each 12 semitones of x >> 8 (3072 is an octave) */
static const uint32_t rungler_coarse[12] = { 65536u, 69433u, 73562u, 77936u, 82570u, 87480u, 92682u, 98193u, 104032u, 110218u, 116772u, 123715u };
static const uint32_t rungler_fine[256] = {
    65536u, 65551u, 65566u, 65580u, 65595u, 65610u, 65625u, 65640u, 65654u, 65669u, 65684u, 65699u,
    65714u, 65729u, 65743u, 65758u, 65773u, 65788u, 65803u, 65818u, 65832u, 65847u, 65862u, 65877u,
    65892u, 65907u, 65922u, 65936u, 65951u, 65966u, 65981u, 65996u, 66011u, 66026u, 66041u, 66056u,
    66071u, 66085u, 66100u, 66115u, 66130u, 66145u, 66160u, 66175u, 66190u, 66205u, 66220u, 66235u,
    66250u, 66265u, 66280u, 66294u, 66309u, 66324u, 66339u, 66354u, 66369u, 66384u, 66399u, 66414u,
    66429u, 66444u, 66459u, 66474u, 66489u, 66504u, 66519u, 66534u, 66549u, 66564u, 66579u, 66594u,
    66609u, 66624u, 66639u, 66654u, 66670u, 66685u, 66700u, 66715u, 66730u, 66745u, 66760u, 66775u,
    66790u, 66805u, 66820u, 66835u, 66850u, 66865u, 66880u, 66896u, 66911u, 66926u, 66941u, 66956u,
    66971u, 66986u, 67001u, 67016u, 67032u, 67047u, 67062u, 67077u, 67092u, 67107u, 67122u, 67137u,
    67153u, 67168u, 67183u, 67198u, 67213u, 67228u, 67244u, 67259u, 67274u, 67289u, 67304u, 67320u,
    67335u, 67350u, 67365u, 67380u, 67395u, 67411u, 67426u, 67441u, 67456u, 67472u, 67487u, 67502u,
    67517u, 67532u, 67548u, 67563u, 67578u, 67593u, 67609u, 67624u, 67639u, 67655u, 67670u, 67685u,
    67700u, 67716u, 67731u, 67746u, 67761u, 67777u, 67792u, 67807u, 67823u, 67838u, 67853u, 67869u,
    67884u, 67899u, 67915u, 67930u, 67945u, 67961u, 67976u, 67991u, 68007u, 68022u, 68037u, 68053u,
    68068u, 68083u, 68099u, 68114u, 68129u, 68145u, 68160u, 68176u, 68191u, 68206u, 68222u, 68237u,
    68252u, 68268u, 68283u, 68299u, 68314u, 68330u, 68345u, 68360u, 68376u, 68391u, 68407u, 68422u,
    68438u, 68453u, 68468u, 68484u, 68499u, 68515u, 68530u, 68546u, 68561u, 68577u, 68592u, 68608u,
    68623u, 68639u, 68654u, 68670u, 68685u, 68701u, 68716u, 68732u, 68747u, 68763u, 68778u, 68794u,
    68809u, 68825u, 68840u, 68856u, 68871u, 68887u, 68902u, 68918u, 68933u, 68949u, 68965u, 68980u,
    68996u, 69011u, 69027u, 69042u, 69058u, 69074u, 69089u, 69105u, 69120u, 69136u, 69152u, 69167u,
    69183u, 69198u, 69214u, 69230u, 69245u, 69261u, 69276u, 69292u, 69308u, 69323u, 69339u, 69355u,
    69370u, 69386u, 69402u, 69417u,
};

/* silent: the register and the chance at their start (10110010: its rotations give rungs of every size, so LOOP 100 % is a pattern of 8 steps and not a
 * still note), both phases at 0. The next render takes its values at once */
static void rungler_rest(rungler_t *voice)
{
    voice->bits = 0xB2u;
    voice->chance = 20251130u;
    voice->phase_a = voice->phase_b = 0;
    voice->loop = voice->tone = 0;
    for (uint32_t i = 0; i < RUNGLER_RUNGS; i++)
        voice->step_a[i] = voice->step_b[i] = 0;
    voice->fresh = 1;
}

/* a * b in 64 bits, alone in a function of its own (not inlined) with no load beside it: a 64-bit multiply among 16-bit
 * loads now and then leaves a register one bit off on the FM-1 (bsp/docs/CPU.md) */
#if defined(__GNUC__)
__attribute__((noinline))
#endif
static uint64_t rungler_wide(uint32_t a, uint32_t b)
{
    return (uint64_t)a * b;
}

/* base * 2^(x / 3072) / 2^lower for a bend x in 0 .. 9216. Once a call: its products pass 2^32, so they are 64-bit, through
 * rungler_wide. base is under 2^30, the ratio under 2^17 */
#if defined(__GNUC__)
__attribute__((noinline))
#endif
static uint32_t rungler_bend(uint32_t base, uint32_t x, uint32_t lower)
{
    uint32_t semitones = x >> 8, octave = semitones / 12u;
    uint32_t ratio = (uint32_t)(rungler_wide(rungler_coarse[semitones % 12u], rungler_fine[x & 255u]) >> 16);
    return (uint32_t)((rungler_wide(base, ratio) << octave) >> (16u + lower));
}

static void rungler_render(rungler_t *voice, uint32_t step, const uint8_t *value, int32_t *out, uint32_t frames)
{
    int32_t step_a_to[RUNGLER_RUNGS], step_b_to[RUNGLER_RUNGS], change_a[RUNGLER_RUNGS], change_b[RUNGLER_RUNGS];
    uint32_t rate = value[RUNGLER_RATE], rung = value[RUNGLER_RUNG], loop_value = value[RUNGLER_LOOP], tone_value = value[RUNGLER_TONE];
    int32_t full, loop_to, tone_to, loop_change, tone_change, count = (int32_t)frames, n, i;
    uint32_t base_b;

    if (frames == 0)
        return;
    rate = rate > 127u ? 127u : rate;
    rung = rung > 127u ? 127u : rung;
    loop_value = loop_value > 127u ? 127u : loop_value;
    tone_value = tone_value > 127u ? 127u : tone_value;
    base_b = rungler_rate_step[rate];
    full = (int32_t)(rung * RUNGLER_BEND_Q8) / 127;
    /* the targets of this call: A's and B's step for each rung (A up, B down, by i / 7 of a full rung) */
    for (i = 0; i < RUNGLER_RUNGS; i++) {
        uint32_t moved = (uint32_t)(full * i / 7);
        step_a_to[i] = (int32_t)rungler_bend(step, moved, 0);
        step_b_to[i] = (int32_t)rungler_bend(base_b, RUNGLER_BEND_Q8 - moved, 3u);      /* 2^-(moved / 3072) as 2^((9216 - moved) / 3072) / 2^3 */
    }
    loop_to = (int32_t)(loop_value * RUNGLER_LOOP_TOP / 127u);
    tone_to = (int32_t)(tone_value * RUNGLER_TONE_TOP / 127u);
    if (voice->fresh) {
        for (i = 0; i < RUNGLER_RUNGS; i++) {
            voice->step_a[i] = step_a_to[i];
            voice->step_b[i] = step_b_to[i];
        }
        voice->loop = loop_to;
        voice->tone = tone_to;
        voice->fresh = 0;
    }
    for (i = 0; i < RUNGLER_RUNGS; i++) {
        change_a[i] = (step_a_to[i] - voice->step_a[i]) / count;
        change_b[i] = (step_b_to[i] - voice->step_b[i]) / count;
    }
    loop_change = (loop_to - voice->loop) / count;
    tone_change = (tone_to - voice->tone) / count;

    for (n = 0; n < count; n++) {
        uint32_t r = voice->bits & 7u, previous = voice->phase_b, triangle_at;
        int32_t moved = n + 1, loop_now = voice->loop + loop_change * moved, tone_now = voice->tone + tone_change * moved;
        int32_t triangle, mix;
        /* only this rung's steps are needed: the start plus n + 1 changes (each change times frames stays within the move) */
        voice->phase_a += (uint32_t)(voice->step_a[r] + change_a[r] * moved);
        voice->phase_b += (uint32_t)(voice->step_b[r] + change_b[r] * moved);
        if ((previous >> 31) == 0u && (voice->phase_b >> 31) == 1u) {      /* B's square rises: clock the register */
            uint32_t level;
            voice->chance = voice->chance * 1664525u + 1013904223u;
            level = (voice->chance >> 16) < (uint32_t)loop_now ? voice->bits & 1u : voice->phase_a >> 31;      /* its own last bit back, or A's state */
            voice->bits = (voice->bits >> 1) | (level << 7);
        }
        triangle_at = voice->phase_a >> 16;      /* A's triangle: up for the first half cycle, down for the second, -32767 .. 32767 */
        triangle = (int32_t)((triangle_at < 32768u ? triangle_at : 65535u - triangle_at) << 1) - 32767;
        mix = ((voice->phase_a >> 31) == (voice->phase_b >> 31)) ? -32767 : 32767;      /* the exclusive-or of the two squares */
        out[n] = triangle + (((mix - triangle) * tone_now) >> 14);      /* |mix - triangle| < 2^16 and tone <= 2^14: under 2^30 */
    }
    for (i = 0; i < RUNGLER_RUNGS; i++) {      /* the glide's rounding does not stay: each call ends on its targets */
        voice->step_a[i] = step_a_to[i];
        voice->step_b[i] = step_b_to[i];
    }
    voice->loop = loop_to;
    voice->tone = tone_to;
}

/* what the screen shows for a knob's value 0 .. 127: RATE in millihertz (200 .. 2000000), RUNG in cents a full rung bends (0 is OFF .. 3600),
 * LOOP and TONE in percent (0 .. 100: for TONE, 0 is A's triangle and 100 the exclusive-or of the squares). 0 for another knob */
static int32_t rungler_shown(uint32_t which, uint32_t value)
{
    value = value > 127u ? 127u : value;
    switch (which) {
    case RUNGLER_RATE: return (int32_t)rungler_rate_mhz[value];
    case RUNGLER_RUNG: return (int32_t)((value * 7200u + 127u) / 254u);
    case RUNGLER_LOOP:
    case RUNGLER_TONE: return (int32_t)((value * 200u + 127u) / 254u);
    default: return 0;
    }
}

#endif

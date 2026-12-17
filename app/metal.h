/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Kevin Sint */
/* The METAL voice's engine: a piece of metal as eight modes (eight resonators, each with one ringing frequency), hit by
 * dust (small random grains). It gives the samples of the Voice Lab page (voices/metal/engine.js) bit for bit:
 * tests/metal_test.c checks that against tests/metal_golden.h.
 * A mode is a two-state rotation (the "magic circle"): x = (1 - g) (x - e y), then y = y + e x. e = 2 sin(pi f / rate)
 * sets the tune exactly and stays stable up to 18 kHz; g sets the ring time, as the pair's |pole|^2 is 1 - g. e and g are
 * fractions of 2^22, the state is held under 2^28, and a product of the two goes in three int32 parts (metal_qm).
 * Once a call, from the tables: each mode's e and g, the grain's size, the dust's chance. Those few products may pass 2^31
 * (64-bit, under 2^53 as the page's doubles, each through metal_wide: bsp/docs/CPU.md); the frame loop has only 32-bit products: 6 a mode, 3 more for the decay
 * once in 2^s frames, and 6 for the dust, the low-passes and the soft bound (8 on a frame with a grain). */
#ifndef METAL_H
#define METAL_H

#include <stdint.h>

enum { METAL_SHAPE, METAL_RING, METAL_DUST, METAL_HIT, METAL_NVALUE };
#define METAL_MODES 8u
#define METAL_SEED 7u
#define METAL_TOP_STEP 1752346657u      /* the phase step of 18 kHz: a mode above it is silent */
#define METAL_RING_FALL 336243927u      /* 13.8155 (60 dB of energy) / rate in 1/2^30, times 1000: over RING's ms, the lowest mode's fall a frame */
#define METAL_DECAY_ROOM 32212254u      /* 0.03 in 1/2^30: a decay a frame under half of it is applied once in 2, 4, 8 or 16 frames, so that it is not rounded to nothing */
#define METAL_STATE_MAX 268435455
#define METAL_GRAIN_MAX 33554432u
#define METAL_SOFT 65536

typedef struct {
    int32_t x[METAL_MODES], y[METAL_MODES];   /* each mode's two states, under 2^28 */
    int32_t turn[METAL_MODES];                /* each mode's e now, in 1/2^22: it glides over a call to the one asked */
    int32_t low1, low2;                       /* the grain's two low-passes */
    uint32_t seed;                            /* the dust's random numbers */
    uint32_t count;                           /* how many modes sound (the ones under 18 kHz) */
    uint32_t fresh;                           /* 1 from rest: the first call takes its e with no glide */
} metal_t;

/* The tables by knob value 0 .. 127, the page's metalTables (tests/metal_test.c checks each against it):
 *   metal_multiples   each mode's multiple of the lowest in 1/65536: a string (1 .. 8), a free bar, a bell; SHAPE blends them
 *   metal_ring_ms     RING: the time to -60 dB in ms, 50 * 400^(v / 127)
 *   metal_ring_scale  RING: 65536 / sqrt(max(time, 0.25 s)), for the grain's size
 *   metal_dust_step   DUST: the chance of a grain each frame in 1/2^32, (0.5 * 4000^(v / 127) a second) / rate
 *   metal_dust_scale  DUST: 65536 / sqrt(that rate), so that the power is the same from 0.5 to 2000 hits a second
 *   metal_hit_alpha   HIT: each low-pass's alpha in 1/32768 for a time of 4 ms * (1 - v / 127)^2 (32768: none)
 *   metal_hit_ahead   HIT: 2 pi times that time times the rate, in 1/256: the make-up of the lowest mode, which a soft grain moves less
 *   metal_sine        2 sin(pi i / 128) in 1/2^22: e for a step of i * 2^25, with a straight line between (the LFO's parabola sine is far too coarse for a tune) */
static const int32_t metal_multiples[3][METAL_MODES] = {
    { 65536, 131072, 196608, 262144, 327680, 393216, 458752, 524288 },
    { 65536, 180879, 353894, 585236, 874250, 1221591, 1625948, 2088632 },
    { 65536, 131072, 157286, 196608, 294912, 349307, 437125, 524288 },
};
static const uint32_t metal_ring_ms[128] = {
    50u, 52u, 55u, 58u, 60u, 63u, 66u, 70u, 73u, 76u, 80u, 84u, 88u, 92u, 97u, 101u,
    106u, 112u, 117u, 123u, 128u, 135u, 141u, 148u, 155u, 163u, 170u, 179u, 187u, 196u, 206u, 216u,
    226u, 237u, 249u, 261u, 273u, 286u, 300u, 315u, 330u, 346u, 363u, 380u, 399u, 418u, 438u, 459u,
    481u, 505u, 529u, 554u, 581u, 609u, 639u, 670u, 702u, 736u, 771u, 809u, 848u, 889u, 932u, 977u,
    1024u, 1073u, 1125u, 1180u, 1237u, 1296u, 1359u, 1425u, 1493u, 1565u, 1641u, 1720u, 1803u, 1891u, 1982u, 2078u,
    2178u, 2283u, 2394u, 2509u, 2630u, 2757u, 2891u, 3030u, 3177u, 3330u, 3491u, 3660u, 3836u, 4022u, 4216u, 4420u,
    4633u, 4857u, 5092u, 5338u, 5595u, 5866u, 6149u, 6446u, 6758u, 7084u, 7426u, 7785u, 8161u, 8555u, 8969u, 9402u,
    9856u, 10332u, 10831u, 11354u, 11903u, 12478u, 13081u, 13713u, 14375u, 15069u, 15797u, 16561u, 17361u, 18199u, 19078u, 20000u,
};
static const uint32_t metal_ring_scale[128] = {
    131072u, 131072u, 131072u, 131072u, 131072u, 131072u, 131072u, 131072u, 131072u, 131072u, 131072u, 131072u,
    131072u, 131072u, 131072u, 131072u, 131072u, 131072u, 131072u, 131072u, 131072u, 131072u, 131072u, 131072u,
    131072u, 131072u, 131072u, 131072u, 131072u, 131072u, 131072u, 131072u, 131072u, 131072u, 131072u, 128280u,
    125429u, 122545u, 119652u, 116768u, 114084u, 111415u, 108774u, 106313u, 103751u, 101366u, 99025u, 96733u,
    94495u, 92222u, 90106u, 88049u, 85979u, 83979u, 81984u, 80065u, 78219u, 76391u, 74637u, 72863u,
    71168u, 69507u, 67885u, 66303u, 64763u, 63267u, 61788u, 60331u, 58924u, 57568u, 56217u, 54900u,
    53635u, 52387u, 51159u, 49971u, 48807u, 47658u, 46551u, 45463u, 44407u, 43374u, 42356u, 41374u,
    40411u, 39469u, 38544u, 37649u, 36768u, 35914u, 35076u, 34256u, 33461u, 32678u, 31918u, 31172u,
    30447u, 29737u, 29043u, 28366u, 27706u, 27059u, 26429u, 25813u, 25210u, 24623u, 24049u, 23488u,
    22941u, 22406u, 21883u, 21373u, 20875u, 20389u, 19913u, 19449u, 18996u, 18553u, 18120u, 17698u,
    17285u, 16883u, 16489u, 16104u, 15729u, 15362u, 15004u, 14654u,
};
static const uint32_t metal_dust_step[128] = {
    48676u, 51961u, 55468u, 59211u, 63207u, 67473u, 72027u, 76888u, 82077u, 87616u,
    93529u, 99841u, 106579u, 113771u, 121449u, 129646u, 138395u, 147735u, 157705u, 168348u,
    179710u, 191838u, 204784u, 218604u, 233358u, 249106u, 265918u, 283864u, 303021u, 323471u,
    345301u, 368604u, 393480u, 420035u, 448382u, 478642u, 510945u, 545427u, 582236u, 621530u,
    663475u, 708251u, 756049u, 807073u, 861540u, 919683u, 981749u, 1048005u, 1118732u, 1194232u,
    1274827u, 1360862u, 1452703u, 1550742u, 1655397u, 1767115u, 1886372u, 2013678u, 2149576u, 2294645u,
    2449504u, 2614814u, 2791281u, 2979656u, 3180745u, 3395405u, 3624551u, 3869162u, 4130281u, 4409022u,
    4706574u, 5024208u, 5363278u, 5725230u, 6111610u, 6524065u, 6964356u, 7434361u, 7936085u, 8471670u,
    9043399u, 9653713u, 10305215u, 11000685u, 11743090u, 12535599u, 13381591u, 14284677u, 15248710u, 16277803u,
    17376346u, 18549027u, 19800849u, 21137153u, 22563640u, 24086397u, 25711921u, 27447147u, 29299478u, 31276818u,
    33387602u, 35640838u, 38046139u, 40613766u, 43354676u, 46280561u, 49403907u, 52738039u, 56297181u, 60096520u,
    64152266u, 68481723u, 73103363u, 78036905u, 83303397u, 88925310u, 94926631u, 101332964u, 108171642u, 115471843u,
    123264715u, 131583506u, 140463708u, 149943211u, 160062459u, 170864626u, 182395802u, 194705184u,
};
static const uint32_t metal_dust_scale[128] = {
    92682u, 89704u, 86822u, 84033u, 81334u, 78721u, 76192u, 73744u, 71375u, 69082u, 66862u, 64714u,
    62635u, 60623u, 58675u, 56790u, 54966u, 53200u, 51491u, 49837u, 48236u, 46686u, 45186u, 43734u,
    42329u, 40970u, 39653u, 38379u, 37146u, 35953u, 34798u, 33680u, 32598u, 31551u, 30537u, 29556u,
    28607u, 27688u, 26798u, 25937u, 25104u, 24297u, 23517u, 22761u, 22030u, 21322u, 20637u, 19974u,
    19333u, 18712u, 18110u, 17529u, 16965u, 16420u, 15893u, 15382u, 14888u, 14410u, 13947u, 13499u,
    13065u, 12645u, 12239u, 11846u, 11465u, 11097u, 10741u, 10395u, 10062u, 9738u, 9425u, 9123u,
    8830u, 8546u, 8271u, 8006u, 7748u, 7499u, 7259u, 7025u, 6800u, 6581u, 6370u, 6165u,
    5967u, 5775u, 5590u, 5410u, 5236u, 5068u, 4905u, 4748u, 4595u, 4448u, 4305u, 4166u,
    4033u, 3903u, 3778u, 3656u, 3539u, 3425u, 3315u, 3209u, 3106u, 3006u, 2909u, 2816u,
    2725u, 2638u, 2553u, 2471u, 2392u, 2315u, 2240u, 2168u, 2099u, 2031u, 1966u, 1903u,
    1842u, 1783u, 1725u, 1670u, 1616u, 1564u, 1514u, 1465u,
};
static const int32_t metal_hit_alpha[128] = {
    185, 188, 191, 194, 197, 201, 204, 207, 211, 214, 218, 222, 226, 230, 234, 238,
    242, 247, 251, 256, 261, 265, 271, 276, 281, 287, 292, 298, 304, 310, 317, 323,
    330, 337, 344, 352, 360, 368, 376, 384, 393, 402, 412, 422, 432, 442, 453, 465,
    476, 489, 501, 514, 528, 542, 557, 573, 589, 606, 623, 641, 660, 680, 701, 723,
    746, 770, 795, 821, 849, 878, 909, 941, 975, 1011, 1049, 1089, 1131, 1176, 1224, 1274,
    1328, 1385, 1446, 1511, 1580, 1655, 1734, 1819, 1911, 2010, 2116, 2231, 2356, 2491, 2638, 2798,
    2973, 3164, 3374, 3606, 3861, 4144, 4458, 4808, 5199, 5639, 6134, 6693, 7329, 8054, 8884, 9838,
    10939, 12212, 13688, 15398, 17372, 19630, 22166, 24911, 27694, 30181, 31921, 32660, 32767, 32768, 32768, 32768,
};
static const uint32_t metal_hit_ahead[128] = {
    283852u, 279400u, 274982u, 270600u, 266253u, 261942u, 257665u, 253424u, 249218u, 245047u, 240911u, 236810u,
    232745u, 228715u, 224720u, 220760u, 216836u, 212946u, 209092u, 205273u, 201489u, 197741u, 194028u, 190349u,
    186706u, 183099u, 179526u, 175989u, 172487u, 169020u, 165588u, 162191u, 158830u, 155504u, 152213u, 148957u,
    145736u, 142551u, 139401u, 136286u, 133206u, 130161u, 127152u, 124178u, 121239u, 118335u, 115466u, 112633u,
    109835u, 107072u, 104344u, 101651u, 98994u, 96371u, 93784u, 91233u, 88716u, 86234u, 83788u, 81377u,
    79001u, 76661u, 74355u, 72085u, 69850u, 67650u, 65485u, 63356u, 61262u, 59203u, 57179u, 55190u,
    53237u, 51318u, 49435u, 47587u, 45775u, 43997u, 42255u, 40548u, 38876u, 37239u, 35638u, 34071u,
    32540u, 31044u, 29584u, 28158u, 26768u, 25413u, 24093u, 22808u, 21559u, 20344u, 19165u, 18021u,
    16913u, 15839u, 14801u, 13798u, 12830u, 11897u, 10999u, 10137u, 9310u, 8518u, 7761u, 7040u,
    6353u, 5702u, 5086u, 4505u, 3960u, 3449u, 2974u, 2534u, 2129u, 1760u, 1426u, 1126u,
    862u, 634u, 440u, 282u, 158u, 70u, 18u, 0u,
};
static const int32_t metal_sine[65] = {
    0, 205867, 411609, 617104, 822227, 1026855, 1230864, 1434132, 1636536, 1837954,
    2038265, 2237349, 2435084, 2631353, 2826037, 3019018, 3210181, 3399411, 3586592, 3771613,
    3954362, 4134730, 4312606, 4487885, 4660461, 4830229, 4997088, 5160937, 5321677, 5479211,
    5633445, 5784285, 5931642, 6075425, 6215549, 6351928, 6484482, 6613129, 6737793, 6858399,
    6974873, 7087145, 7195149, 7298819, 7398092, 7492909, 7583212, 7668947, 7750063, 7826511,
    7898244, 7965220, 8027397, 8084740, 8137212, 8184783, 8227423, 8265108, 8297814, 8325522,
    8348215, 8365879, 8378504, 8386082, 8388608,
};

/* for the FM-1's speed: METAL_IN_LOOP, a small function that is a part of the frame loop; METAL_APART, one that stays a function of its
 * own: a frame loop inside drone_play shares the registers with all that is there, and reads its values from memory each frame */
#if defined(__GNUC__)
#define METAL_IN_LOOP __attribute__((always_inline)) inline
#define METAL_APART __attribute__((noinline))
#define METAL_RARE(test) __builtin_expect((test), 0)      /* so the usual frame takes no branch for it */
#else
#define METAL_IN_LOOP
#define METAL_APART
#define METAL_RARE(test) (test)
#endif

/* v * c / 2^22 for a fraction c of 0 .. 2^23, given in two parts which are made once as long as c stays: hi8, its high bits (c / 2^11) times 8,
 * and lo, its low 11 bits. The 8 is the first product's, and the third takes it off again in its shift */
static METAL_IN_LOOP int32_t metal_hi8(int32_t c) { return (c >> 8) & ~7; }
static METAL_IN_LOOP int32_t metal_lo(int32_t c) { return c & 2047; }
static METAL_IN_LOOP int32_t metal_qm(int32_t v, int32_t hi8, int32_t lo)      /* |v| < 2^30: the products are under 2^31 (the first is no more than v * c / 2^22), 2^27 and 2^29 */
{
    int32_t top = v >> 14;
    return top * hi8 + ((top * lo) >> 8) + (((v & 16383) * hi8) >> 14);
}

static METAL_IN_LOOP int32_t metal_bound(int32_t v)      /* one bound, then the other: one instruction each on the FM-1 */
{
    v = v > METAL_STATE_MAX ? METAL_STATE_MAX : v;
    return v < -METAL_STATE_MAX ? -METAL_STATE_MAX : v;
}

static METAL_IN_LOOP int32_t metal_lowpass(int32_t v, int32_t alpha)          /* v * alpha / 2^15 for an alpha of 0 .. 2^15 and |v| < 2^28: each product under 2^29 */
{
    return (((v >> 14) * alpha) >> 1) + (((v & 16383) * alpha) >> 15);
}

static int32_t metal_soft(int32_t v)          /* a bound at 32767: v at 2^16 is the top; v - v|v| / 2^17, with a slope of 1 at 0 and 0 at the top */
{
    int32_t t = v > METAL_SOFT ? METAL_SOFT : v < -METAL_SOFT ? -METAL_SOFT : v, out = t - (((t >> 1) * ((t < 0 ? -t : t) >> 1)) >> 15);
    return out > 32767 ? 32767 : out < -32767 ? -32767 : out;
}

static uint32_t metal_root(uint32_t n)        /* the whole square root of n < 2^30, bit by bit */
{
    uint32_t root = 0u, bit = 1u << 28;
    while (bit > n) bit >>= 2;
    while (bit) {
        if (n >= root + bit) {
            n -= root + bit;
            root = (root >> 1) + bit;
        } else
            root >>= 1;
        bit >>= 2;
    }
    return root;
}

/* a * b in 64 bits, alone in a function of its own (not inlined) with no load beside it: a 64-bit multiply among 16-bit
 * loads now and then leaves a register one bit off on the FM-1 (bsp/docs/CPU.md). Every 64-bit product here goes through these two */
static METAL_APART uint64_t metal_wide(uint32_t a, uint32_t b)
{
    return (uint64_t)a * b;
}

static METAL_APART int64_t metal_wide_signed(int32_t a, int32_t b)
{
    return (int64_t)a * b;
}

static uint32_t metal_knob(uint8_t value) { return value > 127u ? 127u : value; }

/* each mode's multiple for SHAPE: the string at 0, the bar at 64, the bell at 127, a straight line between (truncated, as the page) */
static void metal_mix(uint32_t shape, int32_t *multiple)
{
    uint32_t k;
    for (k = 0u; k < METAL_MODES; k++) {
        if (shape <= 64u) {
            int32_t from = metal_multiples[0][k], to = metal_multiples[1][k];
            multiple[k] = from + (to - from) * (int32_t)shape / 64;
        } else {
            int32_t from = metal_multiples[1][k], to = metal_multiples[2][k];
            multiple[k] = from + (to - from) * ((int32_t)shape - 64) / 63;
        }
    }
}

/* e = 2 sin(pi step / 2^32) in 1/2^22 for a step under 2^31 */
static int32_t metal_turn_of(uint32_t step)
{
    uint32_t at = step >> 25, part = step & 33554431u;
    return metal_sine[at] + (int32_t)(metal_wide((uint32_t)(metal_sine[at + 1u] - metal_sine[at]), part) >> 25);      /* the sine rises: a positive step */
}

static void metal_rest(metal_t *voice)
{
    uint32_t k;
    for (k = 0u; k < METAL_MODES; k++) voice->x[k] = voice->y[k] = voice->turn[k] = 0;
    voice->low1 = voice->low2 = 0;
    voice->seed = METAL_SEED;
    voice->count = METAL_MODES;
    voice->fresh = 1u;
}

#define METAL_MOST_FRAMES 256u
typedef struct {
    int32_t low2, sum;      /* the grain after its two low-passes, which every mode takes; the sum of the modes */
} metal_call_frame_t;
/* a call, frame by frame (metal_render), low2 and the sum side by side so that a mode moves one address. The caller gives the room for it (`call`, METAL_MOST_FRAMES
 * of them): the voices of one core take turns in one, and two cores that render at the same time have one each (drone.h's drone_side_t) */

/* one mode over the call, its two states in registers: e moves by `change` a frame, and the decay is applied on the first of every mask + 1 frames.
 * `gliding` is a constant at each of its two places: with 0 (a change of 0) the parts of e are made once */
static METAL_IN_LOOP void metal_mode_run(int32_t *state_x, int32_t *state_y, int32_t e, int32_t change, int32_t decay, uint32_t mask, uint32_t frames, metal_call_frame_t *at,
                                          int gliding)
{
    int32_t x = *state_x, y = *state_y, hi8 = metal_hi8(e), lo = metal_lo(e), fall_hi8 = metal_hi8(decay), fall_lo = metal_lo(decay);
    uint32_t n;
    for (n = 0u; n < frames; n++, at++) {
        int32_t xi;
        if (gliding) {
            e += change;
            hi8 = metal_hi8(e);
            lo = metal_lo(e);
        }
        xi = x - metal_qm(y, hi8, lo);
        if (METAL_RARE((n & mask) == 0u)) xi -= metal_qm(xi, fall_hi8, fall_lo);
        y = metal_bound(y + metal_qm(xi, hi8, lo) + at->low2);
        x = metal_bound(xi);
        at->sum += xi >> 4;
    }
    *state_x = x;
    *state_y = y;
}

/* `call` last: with it third, the FM-1's compiler keeps the decay's mask on the stack, a load each frame of each mode; here the loops are the ones of a table at a fixed address */
static METAL_APART void metal_mode(int32_t *state_x, int32_t *state_y, int32_t e, int32_t change, int32_t decay, uint32_t mask, uint32_t frames, metal_call_frame_t *call)
{
    if (change)
        metal_mode_run(state_x, state_y, e, change, decay, mask, frames, call, 1);
    else      /* a steady pitch and SHAPE: the usual case */
        metal_mode_run(state_x, state_y, e, 0, decay, mask, frames, call, 0);
}

/* `frames` samples (at most METAL_MOST_FRAMES) of the voice into out, with `call` (METAL_MOST_FRAMES of room) for its work. step: FREQ's phase step (2^32 a cycle), the lowest mode. Over the
 * call each mode's e glides to the one of the new step and SHAPE; RING, DUST and HIT take their new values at the call's
 * start, as the page's block(n) */
static METAL_APART void metal_render(metal_t *voice, metal_call_frame_t *call, uint32_t step, const uint8_t *value, int32_t *out, uint32_t frames)
{
    uint32_t ring = metal_knob(value[METAL_RING]), dust = metal_knob(value[METAL_DUST]), hit = metal_knob(value[METAL_HIT]);
    uint32_t fall = METAL_RING_FALL / metal_ring_ms[ring], threshold = metal_dust_step[dust], count = 0u, k, n, grain;
    int32_t alpha = metal_hit_alpha[hit], multiple[METAL_MODES], turn_to[METAL_MODES], change[METAL_MODES], decay[METAL_MODES];
    int32_t low1 = voice->low1, low2 = voice->low2;
    uint32_t mask[METAL_MODES], seed = voice->seed;
    uint64_t ahead, make_up, grain_wide;
    metal_mix(metal_knob(value[METAL_SHAPE]), multiple);
    for (k = 0u; k < METAL_MODES; k++) {
        uint64_t mode_step = metal_wide(step, (uint32_t)multiple[k]) >> 16;
        uint32_t u, g, shift;
        if (mode_step > METAL_TOP_STEP) break;      /* the multiples rise with k, so the rest are above too */
        count++;
        turn_to[k] = metal_turn_of((uint32_t)mode_step);
        /* a mode rings 1 / sqrt(its multiple) of the lowest mode's time; metal_root(m * 256) is sqrt(m) in 1/4096 */
        u = (uint32_t)(metal_wide(fall, metal_root((uint32_t)multiple[k] * 256u)) >> 12);
        g = u - (uint32_t)(metal_wide(u, u) >> 31);      /* 1 - exp(-u) in 1/2^30: u is at most 0.036, so the u^3 / 6 left out is under 0.03 % */
        for (shift = 0u; shift < 4u && g * (2u << shift) <= METAL_DECAY_ROOM; shift++)
            ;
        g = ((g << shift) + 128u) >> 8;
        decay[k] = g > 8388607u ? 8388607 : (int32_t)g;
        mask[k] = (1u << shift) - 1u;
    }
    if (voice->fresh) {
        for (k = 0u; k < count; k++) voice->turn[k] = turn_to[k];
        voice->fresh = 0u;
    }
    for (k = 0u; k < METAL_MODES; k++) {
        if (k >= count) voice->x[k] = voice->y[k] = 0;
        change[k] = k < count && frames ? (turn_to[k] - voice->turn[k]) / (int32_t)frames : 0;
    }
    voice->count = count;
    /* the grain: 1 / sqrt(rate * ring), times the make-up 1 + (2 pi time f)^2 of the low-passes at the lowest mode. Each
     * part is held where a larger one could not change the grain (it is under METAL_GRAIN_MAX anyway): under 2^53 for any step */
    ahead = metal_wide(metal_hit_ahead[hit], step) >> 24;
    ahead = ahead > 2097152u ? 2097152u : ahead;
    make_up = 65536u + (metal_wide((uint32_t)ahead, (uint32_t)ahead) >> 16);
    make_up = make_up > 33554432u ? 33554432u : make_up;
    grain_wide = metal_wide((uint32_t)(metal_wide(metal_dust_scale[dust], metal_ring_scale[ring]) >> 7), (uint32_t)make_up) >> 16;      /* the first part is under 2^27 */
    grain = grain_wide > METAL_GRAIN_MAX - 1u ? METAL_GRAIN_MAX - 1u : (uint32_t)grain_wide;
    for (n = 0u; n < frames; n++) {      /* the dust through the two low-passes first: every mode takes low2, frame by frame */
        int32_t amp = 0;
        seed = seed * 1664525u + 1013904223u;
        if (METAL_RARE(seed < threshold)) {
            int32_t strength;
            seed = seed * 1664525u + 1013904223u;
            strength = 2048 + (int32_t)((seed >> 18) - (seed >> 21));      /* 1/8 .. 1 in 1/16384 */
            amp = ((int32_t)(grain >> 9) * strength) >> 5;                /* (grain >> 9) < 2^16 and strength <= 2^14 */
        }
        low1 += metal_lowpass(amp - low1, alpha);
        low2 += metal_lowpass(low1 - low2, alpha);
        call[n].low2 = low2;
        call[n].sum = 0;
    }
    voice->seed = seed;
    voice->low1 = low1;
    voice->low2 = low2;
    /* then one mode at a time over the call: a mode takes nothing from another, and the sum of the modes is the
     * same in any order (xi is under 2^30, so each xi >> 4 is under 2^26 and the eight together under 2^29) */
    for (k = 0u; k < count; k++) {
        metal_mode(&voice->x[k], &voice->y[k], voice->turn[k], change[k], decay[k], mask[k], frames, call);
        voice->turn[k] = turn_to[k];
    }
    for (n = 0u; n < frames; n++)
        out[n] = metal_soft(call[n].sum >> 6);
}

/* what the screen shows for a knob's value, as the page's metalShown: SHAPE in percent from the string (0) to the bell
 * (100), the bar at 50; RING in milliseconds to -60 dB; DUST in hits in 1/10 a second (the chance a frame times
 * 10 * 750000 / 17 frames a second, rounded); HIT in percent, 0 soft .. 100 hard */
static int32_t metal_shown(uint32_t which, uint32_t value)
{
    uint32_t v = value > 127u ? 127u : value;
    if (which == METAL_RING) return (int32_t)metal_ring_ms[v];
    if (which == METAL_DUST)      /* floor((c + 17 * 2^31) / (17 * 2^32)) as floor(floor((c + 17 * 2^31) / 2^32) / 17): no 64-bit divide */
        return (int32_t)((uint32_t)((metal_wide(metal_dust_step[v], 7500000u) + (uint64_t)17u * 2147483648u) >> 32) / 17u);
    return (int32_t)((v * 100u + 63u) / 127u);
}

/* each mode's level now for a picture, 0 .. 255, as the page's view().levels times 255: 255 at a size of 2^24 (the size
 * squared is x^2 + y^2 - e x y, what the rotation keeps), 0 at 60 dB below; log2 from the top bit and the next 8 as a line */
static void metal_levels(const metal_t *voice, uint8_t *level)
{
    uint32_t k;
    for (k = 0u; k < METAL_MODES; k++) {
        int32_t x8 = voice->x[k] >> 8, y8 = voice->y[k] >> 8;      /* under 2^20: x8 * y8 >> 11 is under 2^29 */
        int64_t size2 = metal_wide_signed(x8, x8) + metal_wide_signed(y8, y8) - (metal_wide_signed((int32_t)(metal_wide_signed(x8, y8) >> 11), voice->turn[k]) >> 11);
        int32_t top = 0, place;
        if (k >= voice->count || size2 <= 0) {
            level[k] = 0u;
            continue;
        }
        while ((size2 >> (top + 1)) != 0) top++;
        place = (top - 32) * 256 + (int32_t)(top >= 8 ? size2 >> (top - 8) : size2 << (8 - top)) - 256;      /* log2(size2 / 2^32) in 1/256 */
        place = 255 + ((place * 3275) >> 16);      /* 255 / 60 dB is 12.79 a unit of log2 (of the size squared): 3275 / 65536 a 1/256 */
        level[k] = (uint8_t)(place < 0 ? 0 : place > 255 ? 255 : place);
    }
}

#endif

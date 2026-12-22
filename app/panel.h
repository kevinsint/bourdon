/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Kevin Sint */
/* The panel's pages. The LFO key, pressed and let go, opens the bank's page (its twelve LFOs, V0.32; three sets of
 * each one's values, V0.33) from any page, and from there goes back to the page that was open before. Held on the
 * bank's page, it is the amounts of one bank LFO onto the shown one's values and onto the tempo; held on the play
 * page, the amounts of the bank's LFOs onto the selected voice. With OCT- held, a press of it holds the key for us (assign mode, panel_lfo_button) until LFO or HOME is pressed.
 * On the play page SELECT chooses the voice, OP1 to OP5, unless the LFO key is held or latched (then it chooses the bank's LFO).
 * The SEL key, pressed, opens the SEL page: the clock's tempo and the global key (ROOT, SCALE and MODE: the key the FREQ's note names are white in), with the version and the
 * load; pressed again, it goes back to the page that was open before. The LFO key held there: the amounts of a bank LFO onto the tempo.
 * The GLO key opens the end of the chain (EOC), what is after the voices: the delay, the reverb, the DJ filter and
 * the compressor, each a page. SELECT goes from one to the next, the four right encoders are the open one's values, and the GLO key
 * again goes back to the patch.
 * The FX key opens the disruptors (drone.h), each a page: the noise, the pulse (CHOP), the sine (RING), then the
 * play page again.
 * The kick (OP6, drone.h's KICK) has a page of its own (PANEL_KICK): OP6, or SELECT past OP5 on the play page, selects it and opens it. In the end of the chain an OP key, OP6 too, opens the mixer on its channel. While it is
 * selected, HOME, GLO and FX go back to its page, as they go back to the play page for a voice (panel_home_page).
 * The SEQ key opens the kick's sequencer (PANEL_SEQ: twelve knobs on three layers make its loop, kickseq.h); pressed again it goes back to the page before, as SEL does.
 * The ENV key, pressed and let go, opens the ENV page (PANEL_ENV: the twelve envelopes, drone.h) from any page, and from there goes back, as the LFO key does the bank's. Held on the play
 * page: SELECT chooses the envelope and the VCA's knob (white key 10, KNOB4) is its amount onto the selected voice's VCA.
 *
 * A voice is a patch (drone.h) and has its chain on its page: the SELECT encoder moves along the places of the
 * chain (each block, then the empty place for a new one while there is room, then OUT). The ALGORITHM encoder is
 * the block's kind, and the four right ones its values. OCT- is the shift key. While it is held:
 *   SELECT chooses what block the place gets (none: the block is taken away), applied when OCT- is let go
 *   PRESETS moves the block along the chain
 *   a value's encoder moves it in the smallest steps; an oscillator's first one is its fine tuning
 * On a patch's LFO pages SELECT still moves along the chain, ALGORITHM is the LFO's wave, the first right encoder
 * its speed and the second its depth. A patch also has the page of its feedback cable: the four right encoders are
 * the block it comes from, the block it goes back in before, its level and its time.
 * While the LFO key is held, an encoder is a cable from the LFO (the open page's, or the one whose page was open
 * last): its amount, -100 .. 100. On the chain's page: to the value the encoder holds. On an LFO's page: the four
 * right encoders are the cables to the speed and the depth of the two other LFOs. On the feedback's: to its level. */
#pragma once
#include <stdint.h>
#include "drone.h"
#include "style.h"
#include "mixer.h"

/* a patch's pages (between the first two: that LFO of the voice), then the end of the chain's, then the page the
 * instrument is played on, the mixer's, the disruptors' and the bank's (from V0.20 the patch's pages have no key:
 * they wait for the EDIT key) */
enum { PANEL_VOICE, PANEL_FEEDBACK = 1 + DRONE_LFOS, PANEL_NPATCH, PANEL_DUCK = PANEL_NPATCH, PANEL_DELAY, PANEL_REVERB, PANEL_FILTER, PANEL_COMP, PANEL_PLAY, PANEL_MIXER, PANEL_NOISE, PANEL_CHOP, PANEL_RING,
       PANEL_BANK, PANEL_SEL, PANEL_KICK, PANEL_SEQ, PANEL_ENV, PANEL_NPAGE };
_Static_assert(PANEL_RING - PANEL_NOISE + 1 == DRONE_DISRUPTORS, "a page for each disruptor, in the engine's order");
static const char *const panel_page_name[PANEL_NPAGE] = { "VOICE", "LFO 1", "LFO 2", "LFO 3", "FEEDBACK", "DUCK", "DELAY", "REVERB", "FILTER", "COMP", "PLAY", "MIXER", "NOISE", "CHOP", "RING", "BANK", "SEL", "KICK", "SEQ", "ENV" };

static int32_t panel_page_lfo(uint32_t page)    /* the LFO a page is of, or -1 */
{
    return page > PANEL_VOICE && page < PANEL_FEEDBACK ? (int32_t)page - 1 : -1;
}
static const char *const panel_filter_name[DRONE_NFILTER] = {
    [DRONE_LADDER] = "LADDER", [DRONE_MS20] = "MS-20", [DRONE_POLIVOKS] = "POLIVOKS", [DRONE_WASP] = "WASP",
};

typedef struct {
    uint8_t page;
    uint8_t choosing;               /* the choice of a block is going on */
    uint8_t choice;                 /* the block chosen so far */
    uint8_t eoc_page;               /* the end of the chain's page that was open last; 0: none yet, the delay */
    uint8_t before_bank;            /* the page the bank's was opened from: the LFO key goes back to it */
    uint8_t before_sel;             /* the page the SEL page was opened from: the SEL key goes back to it */
    uint8_t before_seq;             /* the page the SEQ page was opened from: the SEQ key goes back to it */
    uint8_t lfo_used;               /* this press of the LFO key has turned a knob: its release opens no page */
    uint8_t lfo_latched;            /* assign mode: the LFO key is held for us (OCT- and a press of LFO) until LFO or HOME is pressed; not saved */
    uint8_t bank_set;               /* the bank's page: the layer in hand, a set of values for the four right encoders (PANEL_BANK_WAVE ..) */
    uint8_t play_layer;             /* the play page's: 0 TONE, SPEED, GRIT, -; 1 FREQ, -, -, -, a BOW's RING and BOUNCE on KNOB2 and KNOB4; ALGORITHM the STYLE in each;
                                     * a BOW's 2 -, -, BRIGHT, -, 3 STRUCTURE, FEEDBACK, -, - and 4 its loop: COMB, COMB FREQ, CUTOFF, RESONANCE; a RUNG's, METAL's or FORM's 3 its four; then the howl's
                                     * two, MIX, PITCH, FEEDBACK, DETUNE and CUTOFF, RESONANCE, FOLD, - (panel_play_loop_layer: 2 and 3, 4 and 5, a BOW's 5 and 6; none on a REED or a GLASS);
                                     * a GLASS's 2 and 3 its feedback cable: TIME, FILTER, CUTOFF, RESONANCE and POLARITY, -, -, -; on every voice 7 the GAIN on KNOB3, 8 the band:
                                     * HP, POSITION, -, LP, 9 the VCA on KNOB4 (panel_play_layers); on a designed voice its design's keys and 7 to 9 (panel_voice_layers) */
    uint8_t edit_open;              /* EDIT's menu is open */
    uint8_t edit_choice;            /* its action chosen, or used last (PANEL_EDIT_...): where it opens */
    uint8_t kick;                   /* the kick is selected (OP6): its page is the one HOME, GLO and FX go back to. The voices' pages still act on the voice
                                     * selected last */
    uint8_t kick_layer;             /* the kick's page's layer: 0 CLICK, BODY, TEXTURE, DRIVE; 1 HP, LP, HPQ, LPQ; 2 TAIL (and three empty places) */
    uint8_t seq_layer;              /* the SEQ page's layer: 0 HITS, BREAK, ROLL, GATE; 1 VARY, PROB, JITTER, SWING; 2 STEPS, SHIFT, CURVE, SPREAD */
    uint8_t seq_which;              /* the SEQ page's sequencer, SELECT's stop: PANEL_SEQ_KICK (the kick's) or 1 .. 12, SEQ n */
    uint8_t before_env;             /* the page the ENV page was opened from: the ENV key goes back to it */
    uint8_t env_used;               /* this press of the ENV key has turned a knob: its release opens no page */
    uint8_t env_set;                /* the ENV page's layer: PANEL_ENV_ADSR .. PANEL_ENV_TRIG */
} panel_t;
static uint32_t panel_home_page(const panel_t *panel)   /* the page of the one selected: the kick's, or the play page */
{
    return panel->kick ? PANEL_KICK : PANEL_PLAY;
}

static int panel_page_eoc(uint32_t page)        /* a page of the end of the chain: the mixer, its first module, then the effects */
{
    return page == PANEL_MIXER || (page >= PANEL_DUCK && page <= PANEL_COMP);
}
static int panel_in_eoc(const panel_t *panel)
{
    return panel_page_eoc(panel->page);
}
/* call every turn of the main loop with the LFO key's edges and `used`: a knob turned in this
 * turn while it is down. Let go with neither since it was pressed, it opens the bank's page, or goes back from it */
static void panel_lfo_key(panel_t *panel, int pressed, int released, int used)
{
    if (pressed)
        panel->lfo_used = 0;
    panel->lfo_used |= used != 0;
    if (!released || panel->lfo_used)
        return;
    if (panel->page == PANEL_BANK) {
        panel->page = panel->before_bank;
    } else {
        panel->before_bank = panel->page;
        panel->page = PANEL_BANK;
    }
}
/* the same for the ENV key (`used`: a knob turned while it is down, an envelope's cable on every page where the LFO key's are an LFO's): let go with neither, it opens the ENV page, or goes
 * back from it */
static void panel_env_key(panel_t *panel, int pressed, int released, int used)
{
    if (pressed)
        panel->env_used = 0;
    panel->env_used |= used != 0;
    if (!released || panel->env_used)
        return;
    if (panel->page == PANEL_ENV) {
        panel->page = panel->before_env;
    } else {
        panel->before_env = panel->page;
        panel->page = PANEL_ENV;
    }
}
/* assign mode: with OCT- held (`shift`) a press of the LFO key holds it for us, so that both hands are free for the knobs; a press of LFO ends it (HOME does too:
 * panel_home_key). The press that latches and the press that ends it open no page, at their release either. The same call has the plain key's work
 * (panel_lfo_key): with no latch, the key is what it was */
static void panel_lfo_button(panel_t *panel, int pressed, int released, int used, int shift)
{
    int latch_press = pressed && (panel->lfo_latched || shift);
    if (latch_press) {
        panel->lfo_latched = !panel->lfo_latched;
        panel->lfo_used = 1;
    }
    panel_lfo_key(panel, pressed && !latch_press, released, used);
}
/* the LFO key counts as held (`key_down`: it is, now) or latched */
static int panel_lfo_on(const panel_t *panel, int key_down)
{
    return key_down || panel->lfo_latched;
}
/* ---- the lights that blink ----
 * One clock and one blink for all of them: a light that blinks is dark for the last quarter of every second beat (panel_blink_dark), as a muted OP's, whatever it says.
 * The clock is 512 a beat, the bank's while the instrument plays (`beats` and `clock_phase`, 2^32 a beat); in STOP (`stopped`) that one stands still, and the lights go on
 * from where they were at the TEMPO, by the milliseconds. Under 60 BPM a blink is on two halves, quarters or eighths of a beat: it never comes less than every two seconds */
typedef struct { uint32_t at_q16, ms; } panel_blink_t;  /* the clock as the last call left it (it goes round after 128 beats), and when that was */
static uint32_t panel_blink_ms(panel_blink_t *blink, uint32_t beats, uint32_t clock_phase, uint32_t tempo, int stopped, uint32_t now_ms)
{
    blink->at_q16 = stopped ? blink->at_q16 + (now_ms - blink->ms) * tempo * 559u       /* 512 * 65536 / 60000 */
                            : (beats << 25) + (clock_phase >> 7);
    blink->ms = now_ms;
    return (blink->at_q16 >> 16) << (tempo >= 60u ? 0 : tempo >= 30u ? 1 : tempo >= 15u ? 2 : 3);
}
static int panel_blink_dark(uint32_t blink_ms)
{
    return blink_ms % 1024u >= 896u;
}
/* the LFO button's light: in assign mode (`latched`) it blinks; lit as the others if not */
static int panel_latch_light(int latched, uint32_t blink_ms)
{
    return !latched || !panel_blink_dark(blink_ms);
}
static void panel_sel_key(panel_t *panel)       /* the SEL key: the SEL page, and from it back to the page before */
{
    if (panel->page == PANEL_SEL) {
        panel->page = panel->before_sel;
    } else {
        panel->before_sel = panel->page;
        panel->page = PANEL_SEL;
    }
}
static void panel_seq_key(panel_t *panel)       /* the SEQ key: the kick's sequencer, and from it back to the page before. The one selected stays as it is */
{
    if (panel->page == PANEL_SEQ) {
        panel->page = panel->before_seq;
    } else {
        panel->before_seq = panel->page;
        panel->page = PANEL_SEQ;
    }
}
static void panel_glo_key(panel_t *panel)       /* the GLO key: the end of the chain, on the module open last (the mixer first), and back to play (or the kick's page) */
{
    if (panel_in_eoc(panel)) {
        panel->eoc_page = panel->page;
        panel->page = (uint8_t)panel_home_page(panel);
    } else {
        panel->page = panel_page_eoc(panel->eoc_page) ? panel->eoc_page : PANEL_MIXER;
    }
}
static void panel_home_key(panel_t *panel)      /* the HOME key: the selected OP's page, the play page or the kick's; GLO comes back to the module open then; it ends assign mode */
{
    panel->lfo_latched = 0;
    if (panel_in_eoc(panel))
        panel->eoc_page = panel->page;
    panel->page = (uint8_t)panel_home_page(panel);
}
static int32_t panel_page_dis(uint32_t page)    /* the disruptor a page is of, or -1 */
{
    return page >= PANEL_NOISE && page <= PANEL_RING ? (int32_t)(page - PANEL_NOISE) : -1;
}
static void panel_fx_key(panel_t *panel)        /* the FX key: the first disruptor from any other page, then the next, then the play page (or the kick's) */
{
    panel->page = (uint8_t)(panel_page_dis(panel->page) < 0 ? PANEL_NOISE : panel->page == PANEL_RING ? panel_home_page(panel) : panel->page + 1u);
}
/* SELECT in the end of the chain: a stop for each module, the mixer, the duck, the delay, the reverb, the DJ filter, the compressor; it stops at the ends. It skips the
 * mixer's channels (`channel`: 0 none, 1 .. the voices', then the kick's, MIXER_KICK + 1: its strip is the sixth), which the OP keys open (panel_select_op): its stop there
 * is the mixer with none, so a click back on a channel is the way to it */
#define PANEL_EOC_STOPS (PANEL_COMP - PANEL_DUCK + 2u)
static void panel_eoc_select(panel_t *panel, uint32_t *channel, int32_t clicks)
{
    int32_t stop;
    if (!panel_in_eoc(panel) || !clicks)
        return;
    stop = param_turned(&(param_spec_t){ PANEL_EOC_STOPS - 1u, 1, 0 }, panel->page == PANEL_MIXER ? 0 : panel->page - PANEL_DUCK + 1, clicks);
    panel->page = (uint8_t)(stop ? PANEL_DUCK + stop - 1 : PANEL_MIXER);
    if (!stop)
        *channel = 0;
}

/* call every turn of the main loop with `held` (the choice goes on: the shift key is down) and the SELECT encoder's
 * clicks; gives what is chosen (`spec` says how many there are): `current` as it is, or the choice in the turn
 * `held` ends */
static uint32_t panel_choice(panel_t *panel, int held, int32_t clicks, const param_spec_t *spec, uint32_t current)
{
    if (held && !panel->choosing)
        panel->choice = (uint8_t)current;
    if (held)
        panel->choice = (uint8_t)param_turned(spec, panel->choice, clicks);
    else if (panel->choosing)
        current = panel->choice;
    panel->choosing = held != 0;
    return current;
}

/* ---- a patch ---- */
/* the encoders' numbers, read from an FM-1 by turning each one (pannel-description.md): SELECT is 0, ALGORITHM 1,
 * KNOB1 to KNOB4 are 2 to 5, PRESETS is 6 */
#define PANEL_ENC_KIND 1u           /* ALGORITHM: the block's kind, an LFO's wave */
#define PANEL_ENC_VALUES 2u         /* KNOB1, the first of the four right encoders: the block's values */
#define PANEL_ENC_MOVE 6u           /* PRESETS, with shift: the block along the chain */
#define PANEL_AMOUNT_STEP 5         /* a cable's amount's own click (panel_knob_steps) */
enum { PANEL_AT_BLOCK, PANEL_AT_NEW, PANEL_AT_OUT };

static uint32_t panel_patch_count(const drone_block_controls_t *block)      /* the blocks of the chain: they have no gap */
{
    uint32_t count = 0;
    while (count < DRONE_SLOTS && block[count].type != DRONE_BLOCK_NONE && block[count].type < DRONE_NBLOCK)
        count++;
    return count;
}
static uint32_t panel_patch_places(uint32_t count)
{
    return count + (count < DRONE_SLOTS) + 1u;
}
static uint32_t panel_patch_at(uint32_t count, uint32_t place)
{
    return place < count ? PANEL_AT_BLOCK : place == count && count < DRONE_SLOTS ? PANEL_AT_NEW : PANEL_AT_OUT;
}

static drone_block_controls_t panel_block_new(uint32_t type)     /* a block as it is when it is put: its values at their start */
{
    drone_block_controls_t block = { .type = (uint8_t)type, .kind = drone_block_kind_spec[type].start };
    uint32_t p;
    for (p = 0; p < DRONE_BLOCK_NPARAM; p++)
        block.param[p] = drone_block_spec[type][p].start;
    return block;
}

/* the place gets a block of that type: a block's place another block in its place, the empty place one more block at
 * the end. DRONE_BLOCK_NONE takes the place's block away, and those after it move down */
static void panel_patch_put(drone_block_controls_t *block, uint32_t place, uint32_t type)
{
    uint32_t count = panel_patch_count(block);
    if (place >= DRONE_SLOTS || place > count || type >= DRONE_NBLOCK)
        return;
    if (type != DRONE_BLOCK_NONE) {
        block[place] = panel_block_new(type);
        return;
    }
    for (; place + 1u < DRONE_SLOTS; place++)
        block[place] = block[place + 1u];
    block[DRONE_SLOTS - 1u] = panel_block_new(DRONE_BLOCK_NONE);
}

/* the place's block changes places with the one before it (direction below 0) or after it; gives its new place */
static uint32_t panel_patch_move(drone_block_controls_t *block, uint32_t place, int32_t direction)
{
    uint32_t count = panel_patch_count(block), to = direction < 0 ? place - 1u : place + 1u;
    drone_block_controls_t moved;
    if (!direction || place >= count || to >= count)        /* place 0 and a direction below 0: `to` is far above count */
        return place;
    moved = block[place];
    block[place] = block[to];
    block[to] = moved;
    return to;
}

/* which of the place's values an encoder holds, or -1: none. A block: its value's number (shift: an oscillator's
 * fine tuning in place of its pitch). OUT: 0 the voice's level, 1 its fade, 2 its send */
enum { PANEL_OUT_LEVEL, PANEL_OUT_FADE, PANEL_OUT_SEND, PANEL_OUT_NVALUE };
static int32_t panel_patch_value(uint32_t at, uint32_t type, uint32_t encoder, int shift)
{
    uint32_t n = encoder - PANEL_ENC_VALUES;
    if (encoder < PANEL_ENC_VALUES)
        return -1;
    if (at == PANEL_AT_OUT)
        return n < PANEL_OUT_NVALUE ? (int32_t)n : -1;
    if (at != PANEL_AT_BLOCK || type >= DRONE_NBLOCK)
        return -1;
    if (type == DRONE_BLOCK_VCO)
        return n ? -1 : shift ? DRONE_VCO_FINE : DRONE_VCO_PITCH;
    return n < DRONE_BLOCK_NPARAM && drone_block_spec[type][n].top ? (int32_t)n : -1;
}

/* the parameter an encoder holds on a patch's page, where the cursor is; 0: none */
static const param_spec_t *panel_patch_spec(uint32_t at, uint32_t type, uint32_t encoder, int shift)
{
    static const param_spec_t *const out[PANEL_OUT_NVALUE] = { &drone_param_spec[DRONE_LEVEL], &drone_param_spec[DRONE_FADE], &drone_send_spec };
    int32_t value = panel_patch_value(at, type, encoder, shift);
    if (encoder == PANEL_ENC_KIND)
        return at == PANEL_AT_BLOCK && type < DRONE_NBLOCK && drone_block_kind_spec[type].top ? &drone_block_kind_spec[type] : 0;
    return value < 0 ? 0 : at == PANEL_AT_OUT ? out[value] : &drone_block_spec[type][value];
}

/* the parameter an encoder holds on a page of the end of the chain, or 0: none. The four right encoders, in the
 * order of the engine's lists; the reverb's first one has none (it was a voice's send: the mixer's now), then the
 * reverb's own three; the DJ filter's three knobs, and its last one has none */
_Static_assert(DRONE_DELAY_NPARAM == 4 && DRONE_REVERB_NPARAM == 3 && DRONE_COMP_NPARAM == 4 && DRONE_DUCK_NPARAM == 4 && DRONE_DJ_NKNOB == 3,
               "an effect's page fits the four right encoders");
static const param_spec_t *panel_eoc_spec(uint32_t page, uint32_t encoder)
{
    uint32_t n = encoder - PANEL_ENC_VALUES;
    if (encoder < PANEL_ENC_VALUES || n >= 4u)
        return 0;
    if (page == PANEL_FILTER)
        return n < DRONE_DJ_NKNOB ? &drone_dj_knob_spec[n] : 0;
    if (page == PANEL_DUCK)
        return &drone_duck_spec[n];
    return page == PANEL_DELAY ? &drone_delay_spec[n] : page == PANEL_COMP ? &drone_comp_spec[n]
         : page != PANEL_REVERB || !n ? 0 : &drone_reverb_spec[n - 1u];
}
/* the DJ filter's FILTER after its knob's `clicks` from `value`. Every click is PANEL_DJ_CLICK steps, however fast
 * the knob turns: 12 clicks, about half a turn, from the middle to a limit. It always stops in its middle, where no
 * cut is there: a turn that gets there or goes over it ends there, and it stays there until the knob has been still
 * for half a second (`rest_ms`: the time since its click before this one); the turn after that leaves. It stops at
 * its limits too, the low-pass at 100 Hz and the high-pass at 4 kHz (DRONE_DJ_LOW_LIMIT, DRONE_DJ_HIGH_LIMIT); from
 * past a limit it comes back, and goes no further out. With `hold` (OCT- held) it is free: it does not snap, it goes
 * past the limits, to 20 Hz and 20 kHz, and through the middle with no stop */
#define PANEL_DJ_CLICK 4
#define PANEL_DJ_REST_MS 500u
/* FILTER is locked in its middle: a click now would not move it (it is in its middle, its last click was less than half a second ago, and OCT- is not held). The screen
 * shows a padlock then, so that the knob that seems to do nothing says why; panel_dj_filter_turned holds the knob by the same rule */
static int panel_dj_locked(uint32_t value, int hold, uint32_t rest_ms)
{
    return !hold && value == DRONE_DJ_MIDDLE && rest_ms < PANEL_DJ_REST_MS;
}
static uint32_t panel_dj_filter_turned(uint32_t value, int32_t clicks, int hold, uint32_t rest_ms)
{
    int32_t from = (int32_t)(value > 2 * DRONE_DJ_MIDDLE ? 2 * DRONE_DJ_MIDDLE : value);
    int32_t low = hold ? 0 : from < DRONE_DJ_LOW_LIMIT ? from : DRONE_DJ_LOW_LIMIT;
    int32_t high = hold ? 2 * DRONE_DJ_MIDDLE : from > DRONE_DJ_HIGH_LIMIT ? from : DRONE_DJ_HIGH_LIMIT;
    int32_t to = from + drone_limited(clicks, 2 * DRONE_DJ_MIDDLE) * PANEL_DJ_CLICK;
    to = to < low ? low : to > high ? high : to;
    if (hold)
        return (uint32_t)to;
    if (panel_dj_locked((uint32_t)from, hold, rest_ms))
        return DRONE_DJ_MIDDLE;
    return (from < DRONE_DJ_MIDDLE && to > DRONE_DJ_MIDDLE) || (from > DRONE_DJ_MIDDLE && to < DRONE_DJ_MIDDLE) ? DRONE_DJ_MIDDLE : (uint32_t)to;
}

/* a voice's level is locked on 0 dB going up (T-032 part 2; Kevin, 2026-12-22: "it gets stuck at zero. I need to stop for a moment and then continue. Same as I did with the filter. That way it
 * avoids going straight through and raising the sound too high"), whatever the speed of the turn: at 0 dB (DRONE_FADER_UNITY) a click up does nothing until the knob has been still for
 * PANEL_DJ_REST_MS (`rest_ms`: the time since that encoder's click before this one, so each click while it is locked starts the wait again, as FILTER's). The kick's level has its top at 0 dB:
 * nothing to lock. panel_level_turned below holds the knob by this rule */
static int panel_level_locked(uint32_t level, uint32_t rest_ms)
{
    return level == DRONE_FADER_UNITY && rest_ms < PANEL_DJ_REST_MS;
}
/* a level of a channel (`strip`: a voice, or MIXER_KICK) after its knob's `steps`, or with `snap` (OCT- held) its clicks to the next of its places (mixer_level_turned). A turn up from 0 dB
 * does nothing while the level is locked; a turn down goes at once, from 0 dB and from above it (it ends on 0 dB when it crosses it: mixer_fader_turned). The snap path, the kick's level and a DUCK
 * are not locked: they have places or a top of their own */
static uint32_t panel_level_turned(uint32_t strip, uint32_t level, int32_t steps, int snap, uint32_t rest_ms)
{
    if (strip != MIXER_KICK && !snap && steps > 0 && panel_level_locked(level, rest_ms))
        return level;
    return mixer_level_turned(strip, level, steps, snap);
}

/* which of an LFO's parameters an encoder holds on a patch's LFO page, or -1: its wave, its speed and its depth,
 * as its cables say what it moves */
static int32_t panel_patch_lfo_param(uint32_t encoder)
{
    return encoder == PANEL_ENC_KIND ? DRONE_LFO_WAVE : encoder == PANEL_ENC_VALUES ? DRONE_LFO_SPEED
         : encoder == PANEL_ENC_VALUES + 1u ? DRONE_LFO_DEPTH : -1;
}

/* the LFO key held on LFO `from`'s page: the right encoders are its cables to the two other LFOs, in their order:
 * the first one's speed and depth, then the second one's. Gives 0 when the encoder has none; else the LFO the
 * cable goes to, and DRONE_LFO_TO_SPEED or DRONE_LFO_TO_DEPTH */
static int panel_lfo_cable(uint32_t encoder, uint32_t from, uint32_t *to, uint32_t *what)
{
    uint32_t n = encoder - PANEL_ENC_VALUES;
    if (encoder < PANEL_ENC_VALUES || n >= 2u * DRONE_LFO_NCABLED)
        return 0;
    *to = n / DRONE_LFO_NCABLED < from ? n / DRONE_LFO_NCABLED : n / DRONE_LFO_NCABLED + 1u;
    *what = n % DRONE_LFO_NCABLED;
    return 1;
}

/* which of the feedback cable's parameters an encoder holds on its page, or -1 */
static int32_t panel_fb_param(uint32_t encoder)
{
    return encoder >= PANEL_ENC_VALUES && encoder < PANEL_ENC_VALUES + DRONE_FB_NPARAM ? (int32_t)(encoder - PANEL_ENC_VALUES) : -1;
}

/* the cable an encoder holds while the LFO key is down: on a block the value's number, on OUT DRONE_OUT_LEVEL or
 * DRONE_OUT_SEND; -1: the LFOs do not move what the encoder holds */
static int32_t panel_patch_cable(uint32_t at, uint32_t type, uint32_t encoder)
{
    int32_t value = panel_patch_value(at, type, encoder, 0);
    if (value < 0)
        return -1;
    if (at == PANEL_AT_OUT)
        return value == PANEL_OUT_LEVEL ? DRONE_OUT_LEVEL : value == PANEL_OUT_SEND ? DRONE_OUT_SEND : -1;
    return drone_block_reach[type][value] ? value : -1;
}

/* a cable's amount after its knob's steps (panel_knob_steps), or with `snap` after its clicks to the next of -100,
 * -50, 0, 50, 100 that way: it stops at -100 and 100 */
static int32_t panel_amount_turned(int32_t amount, int32_t steps, int snap)
{
    steps = steps > 2 * DRONE_AMOUNT_TOP ? 2 * DRONE_AMOUNT_TOP : steps < -2 * DRONE_AMOUNT_TOP ? -2 * DRONE_AMOUNT_TOP : steps;
    amount = snap ? param_snapped_every(amount, steps, DRONE_AMOUNT_TOP / 2) : amount + steps;
    return amount > DRONE_AMOUNT_TOP ? DRONE_AMOUNT_TOP : amount < -DRONE_AMOUNT_TOP ? -DRONE_AMOUNT_TOP : amount;
}

/* ---- a knob's three cables (knob.h) as the panel turns them ----
 * the amount of `from` on the cables of a knob in the controls (the audio interrupt reads them while the main loop writes them) */
static int32_t panel_cable_amount(const volatile knob_mod_t mod[KNOB_MODS], uint32_t from)
{
    knob_mod_t now[KNOB_MODS];
    uint32_t n;
    for (n = 0; n < KNOB_MODS; n++)
        now[n] = (knob_mod_t){ mod[n].from, mod[n].amount };
    return knob_mod_amount(now, from);
}
/* the amount of `from` on them set to `amount` (knob.h's knob_mod_set, on a copy: a fourth source on a full knob is refused, 0 frees its cable). Each cable that changes is written so that the
 * interrupt never reads it half written as one in use: a cable that takes a source gets it before its amount, one that is freed loses its amount first (knob_mod_set never gives a cable in
 * use another source). 1: done; 0: refused, nothing changed */
static int panel_cable_set(volatile knob_mod_t mod[KNOB_MODS], uint32_t from, int32_t amount)
{
    knob_mod_t now[KNOB_MODS];
    uint32_t n;
    for (n = 0; n < KNOB_MODS; n++)
        now[n] = (knob_mod_t){ mod[n].from, mod[n].amount };
    if (!knob_mod_set(now, from, amount))
        return 0;
    for (n = 0; n < KNOB_MODS; n++) {
        if (now[n].amount) {
            mod[n].from = now[n].from;
            mod[n].amount = now[n].amount;
        } else {
            mod[n].amount = 0;
            mod[n].from = now[n].from;
        }
    }
    return 1;
}
/* the amount of `from` on them after a knob's steps (panel_amount_turned) */
static void panel_cable_turned(volatile knob_mod_t mod[KNOB_MODS], uint32_t from, int32_t steps, int snap)
{
    if (!panel_cable_set(mod, from, panel_amount_turned(panel_cable_amount(mod, from), steps, snap)))
        return;                                 /* refused: a fourth source on a full knob. The value line says so (view.h, KNOB_FULL_TEXT) */
}

/* a value's parameter with shift held: the smallest steps */
static param_spec_t panel_fine(const param_spec_t *spec)
{
    param_spec_t fine = *spec;
    fine.per_click = 1;
    return fine;
}

/* ---- the play page ----
 * KNOB1 to KNOB3 are the selected voice's TONE, SPEED and GRIT (KNOB4 holds nothing), and ALGORITHM its STYLE, in every layer (the BOW's SOURCE on OP5). In the second
 * layer KNOB1 is its frequency (with OCT- held: by notes; with OCT+ held: by octaves); KNOB2 is a BOW's RING and KNOB4 its BOUNCE, nothing on another style. Every voice has three more
 * layers, its GAIN, its band and its VCA, and but a REED and a GLASS its howl's two; a GLASS its feedback cable's knobs on white keys 3 and 4 (panel_play_knob). A voice of a designed style has its
 * design's keys and knobs instead (panel_voice_knob). */

/* how SELECT moves the frequency: alone, by steps that the speed of the turn sets; with OCT- held, by notes; with
 * OCT+ held, by octaves */
enum { PANEL_FREQ_FREE, PANEL_FREQ_NOTES, PANEL_FREQ_OCTAVES };

/* the frequency's steps (1/128 of a semitone) for SELECT's clicks, by the time each click took since SELECT's last
 * one (`turned_ms`, which this keeps). A very slow turn is the smallest step, to set a beating; the fastest is 2
 * semitones a click: SELECT has 23 clicks a turn, so a quarter of a turn (6 clicks) is an octave */
static int32_t panel_freq_steps(int32_t clicks, uint32_t now_ms, uint32_t *turned_ms)
{
    uint32_t each;
    if (!clicks)
        return 0;
    each = (now_ms - *turned_ms) / (uint32_t)(clicks < 0 ? -clicks : clicks);
    *turned_ms = now_ms;
    return clicks * (each >= 250u ? 1 : each >= 100u ? 2 : each >= 50u ? 8 : each >= 25u ? 32 : each >= 15u ? 128 : 256);
}

/* a value in 1/128 semitone after an encoder's clicks, from 0 to `top`: the frequency (top PLAY_FREQ_TOP) and the howl's PITCH (top DRONE_HOWL_PITCH_TOP). PANEL_FREQ_FREE: it moves by
 * `steps` (panel_freq_steps). PANEL_FREQ_NOTES: the first click goes to the nearest note that way, then a semitone a click. PANEL_FREQ_OCTAVES: an octave a click; an
 * octave that does not fit is not taken. It stops at the ends */
static uint32_t panel_pitch_turned(uint32_t pitch, uint32_t top_pitch, int32_t clicks, int32_t steps, uint32_t how)
{
    int32_t top = (int32_t)top_pitch, to = (int32_t)pitch, octave;
    clicks = clicks > 100 ? 100 : clicks < -100 ? -100 : clicks;
    steps = steps > 25600 ? 25600 : steps < -25600 ? -25600 : steps;
    if (how == PANEL_FREQ_OCTAVES) {
        for (octave = clicks > 0 ? 12 * 128 : -12 * 128; clicks && to + octave >= 0 && to + octave <= top; clicks -= clicks > 0 ? 1 : -1)
            to += octave;
        return (uint32_t)to;
    }
    if (how == PANEL_FREQ_NOTES)
        to = clicks > 0 ? (to / 128 + clicks) * 128 : clicks < 0 ? ((to + 127) / 128 + clicks) * 128 : to;
    else
        to += steps;
    return (uint32_t)(to < 0 ? 0 : to > top ? top : to);
}
/* the frequency after SELECT's clicks: panel_pitch_turned over 0 .. PLAY_FREQ_TOP */
static uint32_t panel_freq_turned(uint32_t freq, int32_t clicks, int32_t steps, uint32_t how)
{
    return panel_pitch_turned(freq, PLAY_FREQ_TOP, clicks, steps, how);
}
/* the range a voice's FREQ knob turns over: a design's FREQ knob, freq_left .. freq_right, as Macro Craft's knob (Kevin's D19, 2026-12-08); else the whole 0 .. PLAY_FREQ_TOP */
static void panel_freq_range(const design_t *design, uint32_t *low, uint32_t *high)
{
    int has = design && design->freq_slot != DESIGN_NO_SLOT && design->freq_left < design->freq_right;
    *low = has && design->freq_left > 0 ? (uint32_t)design->freq_left : 0u;
    *high = has && (uint32_t)design->freq_right < PLAY_FREQ_TOP ? (uint32_t)design->freq_right : PLAY_FREQ_TOP;
}
/* the frequency after the clicks, within low .. high: a free turn and the notes stop at the ends, an octave that does not fit is not taken. A FREQ outside the range (saved before
 * it, or on a style with another range) is left as it is while nothing turns (Kevin: "Never transform a voice when we are making an ux ui change"); its first turn, either way, takes it
 * to the nearest end, and no further */
static uint32_t panel_freq_turned_within(uint32_t freq, uint32_t low, uint32_t high, int32_t clicks, int32_t steps, uint32_t how)
{
    uint32_t to;
    if (!clicks)
        return freq;
    if (freq < low || freq > high)
        return freq < low ? low : high;
    if (how == PANEL_FREQ_OCTAVES)              /* the octaves from where it is, within the range */
        return low + panel_pitch_turned(freq - low, high - low, clicks, steps, how);
    to = panel_freq_turned(freq, clicks, steps, how);   /* the notes on their own grid, then held to the range */
    return to < low ? low : to > high ? high : to;
}

/* ---- the layers ----
 * The leftmost white keys choose the layer in hand: what the four right encoders hold. Layer n is always on white key n + 1, so a page with more layers, or fewer, has each
 * layer on the same key: the play page has white keys 1 and 2, 3 to 5 on a BOW voice and 4 on a RUNGLER, METAL or FORMULA voice, then the loop's two, and on every voice the same three on white keys 8 to 10
 * (PANEL_PLAY_FIXED); the bank's page four (white keys 1 to 4); a designed voice the keys of its design, any of the sixteen (Macro Craft's buttons 1 to 16 are white keys 1 to 16). A page's
 * layers are a set, bit l for layer l (PANEL_LAYERS_FIRST: the first n). The layers' keys are lit, and the one in hand's blinks */
#define PANEL_LAYER_KEYS 16u
_Static_assert(PANEL_LAYER_KEYS == DESIGN_KEYS, "a white key for each of a design's keys");
/* white keys 1 to 16; the note keys count from 0, the left one (F): B and C, and E and F, are white side by side */
static const uint8_t panel_layer_key[PANEL_LAYER_KEYS] = { 0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26 };
#define PANEL_LAYERS_FIRST(n) ((1u << (n)) - 1u)
static int32_t panel_layer_of_keys(uint32_t notes, uint32_t layers)    /* the layer of a pressed key (two: the left one) of the set `layers`, or -1 */
{
    uint32_t l;
    for (l = 0; l < PANEL_LAYER_KEYS; l++)
        if (layers >> l & 1u && notes >> panel_layer_key[l] & 1u)
            return (int32_t)l;
    return -1;
}
#define PANEL_CHANNELS 6u               /* the mixer's channels: OP1 to OP5's, the voices', and OP6's, the kick's */
_Static_assert(DRONE_VOICES == MIXER_KICK, "a channel for each voice, then the kick's");
_Static_assert(MIXER_KICK == PANEL_CHANNELS - 1u, "the kick's channel is OP6's, the last strip");
/* ---- the OP keys ----
 * Each voice's key, as felucca-bsp numbers the 27 note keys from the left: 0 is F, so these are the first five black
 * keys, the ones the panel labels OP1 to OP5 (F sharp, G sharp, A sharp, C sharp, D sharp; OP4's 8 and OP5's 10 are "assumed": pannel-description.md). A press selects its voice. With OCT- held
 * (the shift key) it changes the voice's mute, on every page, and selects nothing: the one way to mute a voice (until
 * V0.40 the white key at the left of each OP key did it in the end of the chain). Its light is always on; a muted
 * voice's blinks (panel_blink_dark) */
static const uint8_t panel_op_key[] = { 1, 3, 5, 8, 10 };
_Static_assert(sizeof panel_op_key == DRONE_VOICES, "a key for each voice");
/* OP6 (F sharp, key 13, "assumed": pannel-description.md) is the kick's key: it selects it, and with OCT- held changes its mute, as an OP key does a
 * voice's. In the lists of the OP keys and SELECT's stops the kick comes after the voices: PANEL_KICK_OP */
#define PANEL_KICK_KEY 13u
#define PANEL_KICK_OP DRONE_VOICES
static uint32_t panel_op_mutes(uint32_t notes, int shift)      /* bit n: voice n's mute changes; bit MIXER_KICK: the kick's */
{
    uint32_t v, mutes = 0;
    for (v = 0; v < DRONE_VOICES && shift; v++)
        mutes |= (notes >> panel_op_key[v] & 1u) << v;
    return mutes | (shift && notes >> PANEL_KICK_KEY & 1u ? MIXER_KICK_MUTED : 0u);
}
static int32_t panel_op_selects(uint32_t notes, int shift)     /* the voice a press selects (the highest of several), PANEL_KICK_OP the kick, or -1 */
{
    int32_t v, selects = -1;
    for (v = 0; v < (int32_t)DRONE_VOICES && !shift; v++)
        selects = notes >> panel_op_key[v] & 1u ? v : selects;
    return !shift && notes >> PANEL_KICK_KEY & 1u ? (int32_t)PANEL_KICK_OP : selects;
}
static uint32_t panel_op_lights(uint32_t muted, uint32_t blink_ms)       /* `muted`: bit n, voice n is muted; bit MIXER_KICK, the kick */
{
    uint32_t v, lit = 0, off = (uint32_t)panel_blink_dark(blink_ms);
    for (v = 0; v < DRONE_VOICES; v++)
        lit |= (uint32_t)!(off && muted >> v & 1u) << panel_op_key[v];
    return lit | (uint32_t)!(off && muted & MIXER_KICK_MUTED) << PANEL_KICK_KEY;
}
/* an OP key's press, or SELECT's stop on the play page (`op`: a voice, or PANEL_KICK_OP): the one selected is the kick, or the voice that the voices' pages act on
 * (`voice`). In the end of the chain, on any of its modules, the mixer opens on its channel (`channel`, as panel_eoc_select has it). On the other pages the kick opens
 * its page; a voice opens the play page from the kick's page or its sequencer's, and leaves any other as it is */
static void panel_select_op(panel_t *panel, uint32_t *voice, uint32_t *channel, uint32_t op)
{
    panel->kick = op >= PANEL_KICK_OP;
    if (!panel->kick)
        *voice = op;
    if (panel_in_eoc(panel)) {
        panel->page = PANEL_MIXER;
        *channel = op + 1u;             /* the kick's too: PANEL_KICK_OP is MIXER_KICK */
    } else if (panel->kick) {
        panel->page = PANEL_KICK;
    } else if (panel->page == PANEL_KICK || panel->page == PANEL_SEQ) {
        panel->page = PANEL_PLAY;
    }
}

/* SELECT on the play page and the kick's, with the LFO key not held and EDIT's menu closed: OP1 to OP5, then the kick (PANEL_KICK_OP), a click each, as the OP keys
 * choose them; it stops at the ends */
static uint32_t panel_voice_select(uint32_t voice, int32_t clicks)
{
    return (uint32_t)param_turned(&(param_spec_t){ PANEL_KICK_OP, 1, 0 }, (int32_t)(voice < PANEL_KICK_OP ? voice : PANEL_KICK_OP), clicks);
}

/* a value that is a choice from a list or a count with fewer values than the knob has places (top under 127, one a click: a wave, a style, a number of steps): every click is one
 * choice, however fast the knob turns (a fast turn must not skip a choice). With OCT- held it snaps to its places, as any knob */
static int panel_spec_is_list(const param_spec_t *spec)
{
    return spec->per_click <= 1u && spec->top < 127u;
}
/* a knob whose 0 .. 127 value is a choice from `zones` equal parts (formula_zone: FORMULA's four SOURCE knobs, 16 each): every click is one choice, at any speed of the
 * turn. The click lands in the middle of the next zone, so that a small LFO amount (the bank moves the value, not the choice's number) does not flip it. It stops at the
 * ends: a click past the last choice leaves the value as it is. The stored value stays a knob's 0 .. 127 */
static uint32_t panel_zone_turned(uint32_t value, int32_t clicks, uint32_t zones)
{
    int32_t zone = (int32_t)(((value > 127u ? 127u : value) * zones) >> 7), to;
    clicks = clicks > (int32_t)zones ? (int32_t)zones : clicks < -(int32_t)zones ? -(int32_t)zones : clicks;
    to = zone + clicks < 0 ? 0 : zone + clicks >= (int32_t)zones ? (int32_t)zones - 1 : zone + clicks;
    return to == zone ? value : ((2u * (uint32_t)to + 1u) * 128u) / (2u * zones);
}

/* the function buttons that have a use: OCT- and OCT+ as felucca-bsp numbers them; SEL and LFO read from an FM-1
 * with tools/fm1_keys.py; EDIT and SAVE proved in use on an FM-1 (V0.38); FX and GLO not read yet: the top row
 * counts 2 to 7, FX its first and GLO its last; PLAY/STOP is the bottom row's number 12, proved in use on an FM-1; SEQ is its number 11, assumed (not
 * confirmed on an FM-1) */
enum { PANEL_BTN_OCT_DOWN = 0, PANEL_BTN_OCT_UP = 1, PANEL_BTN_FX = 2, PANEL_BTN_SEL = 3, PANEL_BTN_LFO = 5, PANEL_BTN_EDIT = 6, PANEL_BTN_GLO = 7,
       PANEL_BTN_HOME = 8, PANEL_BTN_SAVE = 9, PANEL_BTN_SEQ = 11, PANEL_BTN_PLAY = 12, PANEL_BTN_ENV = 4 };     /* ENV: the top row's third, measured on an FM-1 (2026-12-07: ENV held with the VCA's knob set ENV 1's amount) */
#define PANEL_BTNS_USED (1u << PANEL_BTN_OCT_DOWN | 1u << PANEL_BTN_OCT_UP | 1u << PANEL_BTN_FX | 1u << PANEL_BTN_SEL | 1u << PANEL_BTN_LFO | 1u << PANEL_BTN_GLO \
                         | 1u << PANEL_BTN_EDIT | 1u << PANEL_BTN_HOME | 1u << PANEL_BTN_SAVE | 1u << PANEL_BTN_SEQ | 1u << PANEL_BTN_PLAY | 1u << PANEL_BTN_ENV)
/* a press of a button with no use (ARP, REC: `pressed`, the buttons pressed now) mutes all the voices and the kick */
static int panel_mutes_all(uint32_t pressed)
{
    return (pressed & ~PANEL_BTNS_USED) != 0;
}

/* their lights: the keys of the set `layers` are lit, and the one in hand's blinks (panel_blink_dark); one not in the set: the first's */
static uint32_t panel_layer_lights(uint32_t layers, uint32_t in_hand, uint32_t blink_ms)
{
    uint32_t l, lit = 0;
    in_hand = in_hand < PANEL_LAYER_KEYS && layers >> in_hand & 1u ? in_hand : 0;
    for (l = 0; l < PANEL_LAYER_KEYS; l++)
        if (layers >> l & 1u)
            lit |= (uint32_t)(l != in_hand || !panel_blink_dark(blink_ms)) << panel_layer_key[l];
    return lit;
}
/* the function buttons' lights: each button that has a use is lit, and the one of the open page blinks with the
 * layers' keys: FX on a disruptor's page, LFO on the bank's, SEL on the SEL page, SEQ on the kick's sequencer's, ENV on the ENV page, GLO in the mixer and the end of the chain. EDIT blinks
 * while its menu is open (`edit_open`), on any page: then the page's own stays lit. PLAY/STOP is lit while the
 * instrument plays, and blinks, with the same phase, while it is stopped (`stopped`). The two others
 * stay dark (they only mute all the voices). HOME goes back to the play page */
static uint32_t panel_button_lights(uint32_t page, uint32_t blink_ms, int edit_open, int stopped)
{
    uint32_t lit = PANEL_BTNS_USED;
    int32_t open = edit_open ? PANEL_BTN_EDIT : panel_page_dis(page) >= 0 ? PANEL_BTN_FX : page == PANEL_BANK ? PANEL_BTN_LFO
                 : page == PANEL_SEL ? PANEL_BTN_SEL : page == PANEL_SEQ ? PANEL_BTN_SEQ : page == PANEL_ENV ? PANEL_BTN_ENV : panel_page_eoc(page) ? PANEL_BTN_GLO : -1;
    if (stopped && panel_blink_dark(blink_ms))
        lit &= ~(1u << PANEL_BTN_PLAY);
    return open >= 0 && panel_blink_dark(blink_ms) ? lit & ~(1u << open) : lit;
}

/* ---- EDIT's menu ----
 * EDIT opens it, on the action used last, and does nothing yet. Then SELECT's clicks choose the action, a click each,
 * and EDIT again does it on the selected voice and closes the menu. Another button or an OP key closes it and nothing
 * is done. The actions on a voice are in style.h (play_randomize ... play_set_voice) */
enum { PANEL_EDIT_RANDOM_VOICE, PANEL_EDIT_RANDOM_LFO, PANEL_EDIT_RESET_LFO, PANEL_EDIT_SET_VOICE, PANEL_EDIT_NACTION };
static const char *const panel_edit_name[PANEL_EDIT_NACTION] = {
    [PANEL_EDIT_RANDOM_VOICE] = "RANDOM VOICE", [PANEL_EDIT_RANDOM_LFO] = "RANDOM LFO", [PANEL_EDIT_RESET_LFO] = "RESET LFO", [PANEL_EDIT_SET_VOICE] = "SET VOICE",
};
#define PANEL_EDIT_HINT "SELECT: CHOOSE   EDIT: DO"    /* the menu's last line, for the screen */
/* a press of EDIT (`edit`) and of any other button or OP key (`other`), at once or not: the action to do, or -1: none.
 * `other` wins: the menu closes and nothing is done */
static int32_t panel_edit_press(panel_t *panel, int edit, int other)
{
    if (other) {
        panel->edit_open = 0;
        return -1;
    }
    if (!edit || panel->page == PANEL_KICK || panel->page == PANEL_SEQ)     /* its actions are a voice's: none on the kick's pages */
        return -1;
    if (!panel->edit_open) {
        panel->edit_open = 1;
        return -1;
    }
    panel->edit_open = 0;
    return panel->edit_choice;
}
static void panel_edit_click(panel_t *panel, int32_t clicks)    /* SELECT's clicks: only while the menu is open; it stops at the ends */
{
    if (panel->edit_open)
        panel->edit_choice = (uint8_t)param_turned(&(param_spec_t){ PANEL_EDIT_NACTION - 1u, 1, 0 }, panel->edit_choice, clicks);
}
/* the action on the voice (`seed`: the random numbers', kept between calls). RANDOM VOICE first keeps the values of the style it leaves in that style's memory (`gain`: the voice's
 * level, `memory`: its styles', 0 for OP5), as a turn of STYLE does; the style it draws then has the random values and the others as they were. The other actions work on the values in hand */
static void panel_edit_do(play_voice_t *play, uint32_t gain, style_memory_t *memory, uint32_t action, uint32_t *seed)
{
    if (action == PANEL_EDIT_RANDOM_VOICE) {
        style_memory_keep(play, gain, memory);
        play_randomize(play, seed);
    }
    else if (action == PANEL_EDIT_RANDOM_LFO)
        play_random_lfo(play, seed);
    else if (action == PANEL_EDIT_RESET_LFO)
        play_reset_lfo(play);
    else if (action == PANEL_EDIT_SET_VOICE)
        play_set_voice(play);
}
static int panel_op_pressed(uint32_t notes)     /* an OP key is pressed, OP6 too (`notes`: the keys pressed now, as panel_op_mutes has them) */
{
    uint32_t v, pressed = notes >> PANEL_KICK_KEY & 1u;
    for (v = 0; v < DRONE_VOICES; v++)
        pressed |= notes >> panel_op_key[v] & 1u;
    return (int)pressed;
}
/* SAVE's own light says how the last save went: dark after one that failed (`failed`: the values are not in the
 * flash), it blinks for a moment after a good one (`just_saved`), lit as the others if not */
static int panel_save_light(int failed, int just_saved, uint32_t blink_ms)
{
    return !failed && (!just_saved || !panel_blink_dark(blink_ms));
}

/* the play page's band (white key 9): the band's graph in the sound's place from a turn of HP, POSITION or LP (at
 * `turned_at`; 0: none since the start) to a second after the last one */
#define PANEL_BAND_GRAPH_MS 1000u
static int panel_band_graph(uint32_t turned_at, uint32_t now_ms)
{
    return turned_at && now_ms - turned_at < PANEL_BAND_GRAPH_MS;
}
/* the LFO key held or latched: the chosen LFO's wave on the top line, from SELECT's click (at `chosen_at`; 0: none) to a second after the last one */
#define PANEL_LFO_PREVIEW_MS 1000u
static int panel_lfo_preview(uint32_t chosen_at, uint32_t now_ms)
{
    return chosen_at && now_ms - chosen_at < PANEL_LFO_PREVIEW_MS;
}

/* the band after a turn (Kevin, 2026-12-10). HP and LP stop where they touch, they never cross: HP goes up no farther than LP (LP off at 127:
 * its whole way), LP down no farther than HP (HP off at 0: its whole way). POSITION moves a band-pass alone (drone_band_pass): with no cut or
 * one, it is in its middle, where it does nothing, and its clicks change nothing; on a band-pass it goes no farther than HP at 1 and LP at 126,
 * so that it never turns a cut off (drone_band_shift_of, the engine's same rule) */
static uint32_t panel_band_hp(uint32_t hp, uint32_t lp)
{
    return hp < lp ? hp : lp;
}
static uint32_t panel_band_lp(uint32_t lp, uint32_t hp)
{
    return lp > hp ? lp : hp;
}
static uint32_t panel_band_position(uint32_t position, uint32_t hp, uint32_t lp)
{
    int32_t least = PLAY_KNOB_MIDDLE + 1 - (int32_t)hp, most = PLAY_KNOB_MIDDLE + 126 - (int32_t)lp, at = (int32_t)position;
    if (!drone_band_pass(hp, lp))
        return PLAY_KNOB_MIDDLE;
    least = least < 0 ? 0 : least;
    most = most > 127 ? 127 : most;
    return (uint32_t)(at < least ? least : at > most ? most : at);
}

/* what an encoder holds on the play page, in layer `layer` (0 to 9; past it, nothing): a knob (PLAY_...), the voice's frequency
 * (PANEL_PLAY_FREQ), its level, the same value as its channel's in the mixer (PANEL_PLAY_GAIN), a value of its howl (PANEL_PLAY_HOWL + DRONE_HOWL_...), or -1: none.
 * `kind`: what kind of voice it is, PANEL_PLAY_BOW, PANEL_PLAY_SOURCE or none of them. BOW: the voice's style (now) is BOW, the only style that has RING and BRIGHT, on the second layer's KNOB2 and the
 * third's KNOB3 (BRIGHT alone there: the string's own, Kevin 2026-12-08), and BOUNCE, on the second layer's KNOB4.
 * A BOW has a fourth layer: STRUCTURE on its KNOB1 and FEEDBACK on KNOB2 (how much of a sound goes back into the bow's speed), KNOB3 and KNOB4 empty; its ALGORITHM is its SOURCE
 * (PANEL_PLAY_BOW_SOURCE: whose sound that is, its string's own, which goes back into the bow's speed, or another voice's, which pushes the string; panel_bow_source_turned); and a fifth, the loop that sound goes through: COMB, COMB FREQ, CUTOFF and RESONANCE on KNOB1 to KNOB4. (SYMPA and TUNE, there until the loop came, have no
 * knob: the sympathetic strings are off.) SOURCE: the voice's style (now) is RUNGLER, METAL or FORMULA, a sound engine of its own; it has a fourth layer, the engine's
 * four values on KNOB1 to KNOB4 (SOURCE1 to SOURCE4: the style says what each one is). A voice of another style has two layers (panel_play_layers).
 * A GLASS has no howl (Kevin, 2026-12-21: "remove the howl loop"): white key 3 holds its feedback cable's TIME, FILTER, CUTOFF and RESONANCE on KNOB1 to KNOB4, white key 4 its POLARITY on
 * KNOB1 and three empty knobs (PANEL_PLAY_FB, the voice's own, with cables of their own).
 * The loop, the voice's howl (drone.h: a feedback effect after its GAIN, the voice's seven values `howl`), is a voice's own, on the first two free keys after its style's (Kevin's D15, 2026-12-08:
 * "remove loop as a global feature for all voice, and make it specific so in the first layers"; panel_play_loop_layer): the first MIX, PITCH, FEEDBACK and DETUNE on KNOB1 to KNOB4, the second
 * CUTOFF, RESONANCE and FOLD on KNOB1 to KNOB3, no LFO amount onto them. The three fixed keys, the same on every voice (PANEL_PLAY_FIXED): the GAIN on KNOB3 of white key 8; the band, HP,
 * POSITION and LP on KNOB1, KNOB2 and KNOB4 of white key 9; the VCA on KNOB4 of white key 10 (PANEL_PLAY_VCA: drone.h, after the howl; Kevin's D26).
 * ALGORITHM is one thing on a voice, whatever the layer is: its STYLE, or a BOW's SOURCE (a BOW is OP5's, and OP5 has no STYLE to turn).
 * The first layer is the one to play; the frequency is in the second, away from the hand */
#define PANEL_PLAY_LAYERS 5u            /* the most a style has: a BOW's */
/* the three fixed keys of every voice, the same on all, designed or not (Kevin, 2026-12-08: "loop 6, gain 7, filter 8, vca 9", "the loop, filter, gain and vca are 100% the same across all
 * voices", then D15: the loop left them): the GAIN (white key 8), the band, the filter at the end of the voice (9), and the VCA (10). The loop (the howl) is a voice's own, on the first free keys
 * after its style's (panel_play_loop_layer), and a designed voice's is its design's alone (D16) */
#define PANEL_PLAY_GAIN_LAYER 7         /* white key 8 */
#define PANEL_PLAY_BAND_LAYER 8         /* white key 9: the band, HP, POSITION and LP (a BOW's BRIGHT, the string's own, stays on its key 3) */
#define PANEL_PLAY_VCA_LAYER 9          /* white key 10 */
#define PANEL_PLAY_KEYS ((uint32_t)PANEL_PLAY_VCA_LAYER + 1u)      /* the layers a play page may have */
#define PANEL_PLAY_FIXED (1u << PANEL_PLAY_GAIN_LAYER | 1u << PANEL_PLAY_BAND_LAYER | 1u << PANEL_PLAY_VCA_LAYER)    /* the set of the three */
_Static_assert(PANEL_PLAY_KEYS <= PANEL_LAYER_KEYS, "a key for each layer");
#define PANEL_PLAY_FREQ PLAY_NKNOB
#define PANEL_PLAY_GAIN (PLAY_NKNOB + 1)
#define PANEL_PLAY_BOW_SOURCE (PLAY_NKNOB + 2)  /* a BOW's ALGORITHM: its SOURCE, which is no knob (the voice's `bow_source`) and has no amount */
#define PANEL_PLAY_HOWL (PLAY_NKNOB + 3)        /* the howl's values, PANEL_PLAY_HOWL + DRONE_HOWL_...: no knob (the voice's `howl`), no amount */
static int32_t panel_play_howl(int32_t held)   /* the howl's value (DRONE_HOWL_...) that an encoder holds, or -1: none */
{
    return held >= PANEL_PLAY_HOWL && held < PANEL_PLAY_HOWL + (int32_t)DRONE_HOWL_NPARAM ? held - PANEL_PLAY_HOWL : -1;
}
/* the VCA's level (the voice's `vca_less`): KNOB4 of white key 10 on every voice. It takes the bank's LFOs and the envelopes, by cables of its own (the voice's
 * `vca_mod`), not a PLAY_BANKED_ place: panel_banked gives -1 for it */
#define PANEL_PLAY_VCA (PANEL_PLAY_HOWL + DRONE_HOWL_NPARAM)
#define PANEL_PLAY_VCA_KNOB 3u          /* KNOB4 */
/* a designed knob (design.h): PANEL_PLAY_DESIGN + its slot, the voice's `design_place`; no amount */
#define PANEL_PLAY_DESIGN (PANEL_PLAY_VCA + 1)
static int32_t panel_play_design(int32_t held)  /* the slot (design.h) that an encoder holds, or -1: none */
{
    return held >= PANEL_PLAY_DESIGN && held < PANEL_PLAY_DESIGN + (int32_t)DESIGN_SLOTS ? held - PANEL_PLAY_DESIGN : -1;
}
static const param_spec_t panel_design_spec = { 127, 4, 0 };   /* a designed knob turns as a play knob does (OCT- snaps it), from its start, 0 */
/* GLASS's feedback cable's knobs (Kevin, 2026-12-21; drone.h's DRONE_FB_KNOB_...): PANEL_PLAY_FB + DRONE_FB_KNOB_..., the voice's fb_time, fb_cutoff, fb_resonance, fb_polarity and fb_filter, past every
 * designed knob. They take the bank's LFOs and the envelopes by cables of their own (the voice's `fb_mod`), not a PLAY_BANKED_ place: panel_banked gives -1 for them, as for the VCA */
#define PANEL_PLAY_FB (PANEL_PLAY_DESIGN + (int32_t)DESIGN_SLOTS)
static int32_t panel_play_fb(int32_t held)      /* the cable's knob (DRONE_FB_KNOB_...) that an encoder holds, or -1: none */
{
    return held >= PANEL_PLAY_FB && held < PANEL_PLAY_FB + (int32_t)DRONE_FB_NKNOB ? held - PANEL_PLAY_FB : -1;
}
/* the cable's TIME after an encoder's clicks (his D3: "The cable's delay time, 0.36 to 6.1 ms, in fine steps"), 0 .. DRONE_FB_TIME_TOP in 1/16 frame: as FREQ and the howl's PITCH turn
 * (panel_pitch_turned's free way: `steps` from panel_freq_steps, a fine step a click slow, more fast); `snap` (OCT- held): the first click to the nearest whole frame that way, then a frame a
 * click. It stops at both ends */
static uint32_t panel_fb_time_turned(uint32_t time, int32_t clicks, int32_t steps, int snap)
{
    int32_t to = (int32_t)(time > DRONE_FB_TIME_TOP ? DRONE_FB_TIME_TOP : time), fine = (int32_t)DRONE_FB_FINE;
    if (!snap)
        return panel_pitch_turned((uint32_t)to, DRONE_FB_TIME_TOP, clicks, steps, PANEL_FREQ_FREE);
    clicks = clicks > 300 ? 300 : clicks < -300 ? -300 : clicks;
    to = clicks > 0 ? (to / fine + clicks) * fine : clicks < 0 ? ((to + fine - 1) / fine + clicks) * fine : to;
    return (uint32_t)(to < 0 ? 0 : to > (int32_t)DRONE_FB_TIME_TOP ? (int32_t)DRONE_FB_TIME_TOP : to);
}
/* FILTER after an encoder's clicks (after Macro Craft's Draft 49, Kevin: "let me set the feedback filter form wasp, to latter"): a list, OFF, LADDER, MS-20, POLIVOKS, WASP, a click a stop
 * whatever the click's size, OCT- does not snap it; it stops at both ends */
static uint32_t panel_fb_filter_turned(uint32_t filter, int32_t clicks)
{
    static const param_spec_t list = { DRONE_NFILTER, 1, DRONE_FB_FILTER_OFF };
    return (uint32_t)param_turned(&list, (int32_t)(filter > DRONE_NFILTER ? DRONE_NFILTER : filter), clicks);
}
/* POLARITY after an encoder's clicks: a switch of two values, as a designed switch knob (Kevin, 2026-12-11): a click to the right is - INVERTED (1), to the left + (0), whatever the click's size,
 * and OCT- does not snap it */
static uint32_t panel_fb_polarity_turned(uint32_t polarity, int32_t clicks)
{
    return clicks > 0 ? 1u : clicks < 0 ? 0u : polarity != 0;
}
/* a switch knob's turn (design.h: design_is_switch): a click goes one value, to the left or to the right (two values: its place 0 or 127, whatever the click's size): no acceleration, and OCT- does
 * not snap it (Kevin, 2026-12-11; a value a click for more than two since 2026-12-16). A place saved before it was a switch keeps the value it gave (design_switch_state) until its first click */
static uint8_t panel_switch_turned(const design_t *design, uint32_t slot, uint32_t place, int32_t clicks)
{
    return design_stepped(design, slot, place, clicks);
}
#define PANEL_PLAY_BOW 1
#define PANEL_PLAY_SOURCE 2
#define PANEL_PLAY_NO_LOOP 4            /* a REED or a GLASS: no loop (style_has_howl) */
#define PANEL_PLAY_CABLE 8              /* a GLASS: its feedback cable's knobs (style_has_fb_knobs), on PANEL_PLAY_CABLE_LAYER and the next */
#define PANEL_PLAY_CABLE_LAYER 2        /* white key 3 (and 4), the place of the loop's two keys on a voice of another style (Kevin, 2026-12-21) */
#define PANEL_PLAY_SOURCE_LAYER 3       /* a SOURCE voice's fourth layer: its four values, where a BOW's fourth is its own */
/* the loop's first layer on a voice of this kind (its second is the next): the first free key after the style's own (Kevin's D15, 2026-12-08): white key 3 on a voice of another style, 5 on a
 * RUNGLER, METAL or FORMULA (its own is key 4), 6 on a BOW (its own are keys 3 to 5); on a REED or a GLASS, which have no loop, past every key */
static int panel_play_loop_layer(int kind)
{
    return kind & PANEL_PLAY_NO_LOOP ? (int)PANEL_LAYER_KEYS : kind & PANEL_PLAY_BOW ? (int)PANEL_PLAY_LAYERS : kind & PANEL_PLAY_SOURCE ? PANEL_PLAY_SOURCE_LAYER + 1 : 2;
}
static int32_t panel_play_knob(uint32_t encoder, int layer, int kind)
{
    enum { N = -1, H = PANEL_PLAY_HOWL };
    static const int16_t knob[PANEL_PLAY_KEYS][4] = { { PLAY_TONE, PLAY_SPEED, PLAY_GRIT, N }, { PANEL_PLAY_FREQ, PLAY_RING, N, PLAY_BOUNCE }, { N, N, PLAY_BRIGHT, N },
                                                      { PLAY_STRUCTURE, PLAY_FEEDBACK, N, N }, { PLAY_COMB, PLAY_COMB_FREQ, PLAY_CUTOFF, PLAY_RESONANCE }, { N, N, N, N }, { N, N, N, N },
                                                      { N, N, PANEL_PLAY_GAIN, N }, { PLAY_HP, PLAY_POS, N, PLAY_LP }, { N, N, N, PANEL_PLAY_VCA } };
    static const int16_t loop_knob[2][4] = { { H + DRONE_HOWL_MIX, H + DRONE_HOWL_PITCH, H + DRONE_HOWL_FEEDBACK, H + DRONE_HOWL_DETUNE },
                                             { H + DRONE_HOWL_CUTOFF, H + DRONE_HOWL_RESONANCE, H + DRONE_HOWL_FOLD, N } };
    static const int8_t source_knob[4] = { PLAY_SOURCE1, PLAY_SOURCE2, PLAY_SOURCE3, PLAY_SOURCE4 };
    enum { F = PANEL_PLAY_FB };                 /* a GLASS's cable: white key 3 TIME, FILTER, CUTOFF, RESONANCE; white key 4 POLARITY, three empty knobs */
    static const int16_t cable_knob[2][4] = { { F + DRONE_FB_KNOB_TIME, F + DRONE_FB_KNOB_FILTER, F + DRONE_FB_KNOB_CUTOFF, F + DRONE_FB_KNOB_RESONANCE }, { F + DRONE_FB_KNOB_POLARITY, N, N, N } };
    int values = encoder >= PANEL_ENC_VALUES && encoder < PANEL_ENC_VALUES + 4u, loop = layer - panel_play_loop_layer(kind), cable = layer - PANEL_PLAY_CABLE_LAYER;
    int32_t held = encoder == PANEL_ENC_KIND ? (kind & PANEL_PLAY_BOW ? PANEL_PLAY_BOW_SOURCE : PLAY_STYLE)
                 : !values || layer < 0 || layer >= (int)PANEL_PLAY_KEYS ? -1
                 : kind & PANEL_PLAY_CABLE && (cable == 0 || cable == 1) ? cable_knob[cable][encoder - PANEL_ENC_VALUES]
                 : loop == 0 || loop == 1 ? loop_knob[loop][encoder - PANEL_ENC_VALUES]
                 : kind & PANEL_PLAY_SOURCE && layer == PANEL_PLAY_SOURCE_LAYER ? source_knob[encoder - PANEL_ENC_VALUES]
                 : knob[layer][encoder - PANEL_ENC_VALUES];
    return held >= PLAY_RING && held <= PLAY_RESONANCE && !(kind & PANEL_PLAY_BOW) ? -1 : held;      /* a BOW's: RING, BRIGHT, BOUNCE, STRUCTURE and its loop's five */
}
/* the kind of a voice, for panel_play_knob and panel_banked: its style (now) */
static int panel_play_kind(uint32_t style)
{
    return (style == STYLE_BOW ? PANEL_PLAY_BOW : 0) | (style_source(style) ? PANEL_PLAY_SOURCE : 0) | (style_has_howl(style) ? 0 : PANEL_PLAY_NO_LOOP)
           | (style_has_fb_knobs(style) ? PANEL_PLAY_CABLE : 0);
}
/* a BOW's SOURCE after SELECT-less clicks of ALGORITHM: the choices are SELF, then the other four voices (OP1 to OP5 without `voice`'s own, 0 to 4; on OP5, the BOW: OP1 to OP4), a click a stop, and it stops at
 * both ends. A source that is the voice's own number, or past OP5, is SELF, as the engine takes it */
static uint32_t panel_bow_source_turned(uint32_t voice, uint32_t source, int32_t clicks)
{
    static const param_spec_t spec = { DRONE_VOICES - 1u, 1, 0 };
    uint32_t stop = source == voice + 1u || source > DRONE_VOICES ? 0u : source < voice + 1u ? source : source - 1u;      /* its place in the list of choices */
    stop = (uint32_t)param_turned(&spec, (int32_t)stop, clicks);
    return stop ? (stop <= voice ? stop : stop + 1u) : DRONE_LOOP_SELF;
}
/* the layers a voice of this kind has, as a set: white keys 1 and 2 on every voice, 3 to 5 for a BOW (3: its BRIGHT alone), 4 for a RUNGLER, METAL or FORMULA, then the loop's two (on the first
 * free keys after them; none on a REED or a GLASS), a GLASS's cable on 3, and the three fixed keys on every voice; the keys between them do nothing there */
static uint32_t panel_play_layers(int kind)
{
    uint32_t own = kind & PANEL_PLAY_BOW ? PANEL_LAYERS_FIRST(PANEL_PLAY_LAYERS) : kind & PANEL_PLAY_SOURCE ? 1u << 0 | 1u << 1 | 1u << PANEL_PLAY_SOURCE_LAYER : PANEL_LAYERS_FIRST(2u);
    return own | (kind & PANEL_PLAY_NO_LOOP ? 0u : 3u << panel_play_loop_layer(kind)) | (kind & PANEL_PLAY_CABLE ? 3u << PANEL_PLAY_CABLE_LAYER : 0u) | PANEL_PLAY_FIXED;
}
/* the layer in hand for a voice of this kind: the first, when it has no such layer (its style changed while the fourth or fifth was open) */
static uint32_t panel_play_layer_in(uint32_t layer, int kind)
{
    return layer < PANEL_LAYER_KEYS && panel_play_layers(kind) >> layer & 1u ? layer : 0u;
}

/* ---- a designed voice (design.h): its style has a design, Kevin's knobs from Macro Craft ----
 * Its play page has its design's keys and knobs and no others (Kevin, 2026-12-07: "there is no usual control, if not done in craft, it's not showing in the fm1 app"): white key n is a layer
 * when its design has a knob on key n, and each such layer holds its designed knobs alone; a knob it does not design is empty. Its loop is its design's alone, as Macro Craft plays it: no raw loop
 * layer (Kevin's D16, 2026-12-08). The exceptions are the three fixed keys of every voice (Kevin, 2026-12-08: "the loop, filter, gain and vca are 100% the same across all voices", then D15):
 * white key 8 the GAIN, 9 the band (HP, POSITION, LP and the LFOs' amounts onto them), 10 the VCA (PANEL_PLAY_FIXED): no design takes them (tools/design_to_c.js refuses a design with a knob on
 * Macro Craft's buttons 8 to 10, and a knob there would be left out). ALGORITHM is its STYLE, PRESETS takes the LFOs' amounts onto its FREQ, as on every voice. The design's FREQ knob (`freq_slot`) is the voice's
 * FREQ (PANEL_PLAY_FREQ), turned as FREQ is; the other designed knobs PANEL_PLAY_DESIGN + their slot, turned as a 0 .. 127 knob. A designed knob takes the bank's LFOs and the envelopes, three
 * cables a knob (knob.h; Kevin, 2026-12-17: "A knob is a global function to any parameters ... the lfo and the envelope"): the LFO key held, the LFO's amount on it (panel_voice_banked); the ENV
 * key held, the envelope's; its FREQ knob the FREQ's amounts with the LFO key (as PRESETS), nothing with the ENV key yet. `design` 0: a voice with no design, as before (panel_play_layers, panel_play_knob, panel_banked) */
static uint32_t panel_design_keys(const design_t *design)      /* the keys with a designed knob: bit n, white key n + 1 */
{
    uint32_t key, keys = 0;
    for (key = 0; key < DESIGN_KEYS; key++)
        keys |= (uint32_t)((design->designed >> (key * DESIGN_KNOBS) & 0xFu) != 0) << key;
    return keys;
}
static uint32_t panel_voice_layers(int kind, const design_t *design)
{
    return !design ? panel_play_layers(kind) : panel_design_keys(design) | PANEL_PLAY_FIXED;
}
static uint32_t panel_voice_layer_in(uint32_t layer, int kind, const design_t *design)     /* the layer in hand: the first of the set, when the voice has no such layer */
{
    uint32_t layers = panel_voice_layers(kind, design), first = 0;
    while (first < PANEL_LAYER_KEYS - 1u && !(layers >> first & 1u))
        first++;
    return layer < PANEL_LAYER_KEYS && layers >> layer & 1u ? layer : first;
}
static int32_t panel_voice_knob(uint32_t encoder, int layer, int kind, const design_t *design)
{
    uint32_t n = encoder - PANEL_ENC_VALUES, slot = (uint32_t)layer * DESIGN_KNOBS + n;
    if (!design || encoder == PANEL_ENC_KIND)
        return panel_play_knob(encoder, layer, kind);
    if (encoder < PANEL_ENC_VALUES || n >= DESIGN_KNOBS || layer < 0 || layer >= (int)DESIGN_KEYS)
        return -1;
    if (PANEL_PLAY_FIXED >> layer & 1u)         /* the same on every voice: no design takes it (tools/design_to_c.js refuses one) */
        return panel_play_knob(encoder, layer, kind);
    return !(design->designed >> slot & 1u) ? -1 : slot == design->freq_slot ? PANEL_PLAY_FREQ : PANEL_PLAY_DESIGN + (int32_t)slot;
}

/* ---- the mixer: the end of the chain's first module ----
 * Its channels: 0 none (SELECT's stop, panel_eoc_select), then 1 .. for each voice, and the kick's (OP6's strip), which the OP keys open (panel_select_op). With none, KNOB1 to KNOB4 are the levels of
 * the selection, four of the six strips (mixer.h's MIXER_PICK_START: at a start OP1, OP2, OP3 and the kick; a voice's DUCK with OCT- held). With a channel, the four right encoders
 * are its level, its send 1, its send 2 and its pan, and OCT+ changes its sends from PRE to POST. */

/* the value (MIXER_...) each of the four right encoders holds, not in the order of mixer_channel_t's values: that is
 * the saved record's. The panel, main.c and the screen all go by this table */
static const uint8_t panel_mixer_knob[4] = { MIXER_LEVEL, MIXER_SEND_DELAY, MIXER_SEND_REVERB, MIXER_PAN };
_Static_assert(sizeof panel_mixer_knob == MIXER_NVALUE && MIXER_PICK_KNOBS == 4u, "a knob for each value of a channel, and for each strip of the selection");

/* the mixer's channel when its page opens or is open: none stays none, and a channel is the selected OP's, also when it was selected on another page */
static uint32_t panel_mixer_channel(const panel_t *panel, uint32_t voice, uint32_t channel)
{
    return channel ? (panel->kick ? PANEL_KICK_OP : voice) + 1u : 0u;
}

/* the value an encoder holds on the mixer's page: whose channel (`strip`: a voice, 0 .., or MIXER_KICK) and which of its values; 0: the encoder has none.
 * With no channel, the four are the levels of the strips of the selection `pick` (mixer.h), left to right; a knob with no strip (a selection of fewer than four) holds nothing. With `duck_held`
 * (OCT- held in the mixer) the levels are the voices' DUCKs (MIXER_DUCK) in their place: a channel OP1 to OP5's KNOB1, or with no channel the selected voices' knobs; the kick has no DUCK, its
 * knob is its level still. The other knobs are as ever */
static int panel_mixer_value(uint32_t channel, uint32_t pick, uint32_t encoder, int duck_held, uint32_t *strip, uint32_t *value)
{
    uint32_t n = encoder - PANEL_ENC_VALUES;
    if (encoder < PANEL_ENC_VALUES || n >= MIXER_NVALUE || (channel > DRONE_VOICES && channel != MIXER_KICK + 1u))
        return 0;
    *strip = channel ? channel - 1u : mixer_pick_strip(pick, n);
    if (*strip >= MIXER_PICK_NONE)
        return 0;
    *value = channel ? panel_mixer_knob[n] : MIXER_LEVEL;
    if (duck_held && *value == MIXER_LEVEL && *strip != MIXER_KICK)
        *value = MIXER_DUCK;
    return 1;
}

/* the selection is set on the mixer's page with no channel open, with OCT+ held (Kevin, 2026-12-22: "I press the four pads I want"): then an OP key does not open a channel, and does not select a
 * voice. With a channel open OCT+ and the OP keys do what they did (PRE and POST; open the channel); OCT- with an OP key is the mute, as on every page, also while OCT+ is held */
static int panel_mix_picking(const panel_t *panel, uint32_t channel, int oct_up, int shift)
{
    return panel->page == PANEL_MIXER && !channel && oct_up && !shift;
}
/* the selection after the OP keys pressed in this turn of the main loop (`notes`: their bits, as panel_op_key and PANEL_KICK_KEY have them; `started`: a key was pressed in this hold of OCT+
 * already, which main.c clears when the hold is over). The first press of a hold empties the selection and takes its channel; the next ones add theirs, left to right, up to four: a key already
 * taken or a fifth does nothing. Keys of one turn are taken in the order of the strips, so none is lost. A hold with no OP key pressed changes nothing */
static uint32_t panel_mix_pick(uint32_t pick, uint8_t *started, uint32_t notes)
{
    uint32_t strip, count;
    for (strip = 0; strip < MIXER_PICK_NONE; strip++) {
        if (!(notes >> (strip < DRONE_VOICES ? panel_op_key[strip] : PANEL_KICK_KEY) & 1u))
            continue;
        if (!*started) {
            pick = 0;
            *started = 1;
        }
        for (count = 0; count < MIXER_PICK_KNOBS && mixer_pick_strip(pick, count) < MIXER_PICK_NONE; count++)
            ;
        if (count < MIXER_PICK_KNOBS)           /* room left; a strip already in the mask stays one bit */
            pick |= 1u << strip;
    }
    return pick;
}

/* ---- the disruptors' pages ----
 * SELECT is still the selected voice's frequency. KNOB1 to KNOB3 are the disruptor's own values, the same for all the
 * voices; KNOB4 is how much of it the selected voice takes, and ALGORITHM where that voice takes it. */
static const char *const panel_dis_name[DRONE_DISRUPTORS] = { [DRONE_DIS_NOISE] = "NOISE", [DRONE_DIS_CHOP] = "CHOP", [DRONE_DIS_RING] = "RING" };
static const char *const panel_dis_knob_name[DRONE_DISRUPTORS][DRONE_DIS_NPARAM] = {
    [DRONE_DIS_NOISE] = { "RATE", "BITS", "DUST" }, [DRONE_DIS_CHOP] = { "RATE", "WIDTH", "SKIP" }, [DRONE_DIS_RING] = { "FREQ", "FOLD", "DRIFT" },
};
/* where a voice takes a disruptor, as the screen says it: the noise is added to its sound; the pulse and the sine
 * change how loud it is */
static const char *panel_to_name(uint32_t dis, uint32_t to)
{
    return to == DRONE_TO_PITCH ? "PITCH" : to == DRONE_TO_CUTOFF ? "CUTOFF" : dis == DRONE_DIS_NOISE ? "SOUND" : "LEVEL";
}
_Static_assert(DRONE_DIS_NPARAM == 3, "a disruptor's values and a voice's amount fit the four right encoders");
static const param_spec_t *panel_dis_spec(uint32_t dis, uint32_t encoder)       /* the parameter an encoder holds there, or 0: none */
{
    uint32_t n = encoder - PANEL_ENC_VALUES;
    return dis >= DRONE_DISRUPTORS ? 0 : encoder == PANEL_ENC_KIND ? &drone_to_spec : encoder < PANEL_ENC_VALUES || n > DRONE_DIS_NPARAM ? 0
         : n < DRONE_DIS_NPARAM ? &drone_dis_spec[dis][n] : &drone_dis_send_spec;
}

/* ---- a knob's turn ----
 * The one rule for a knob that holds a value: how far its clicks move the value, in the value's smallest steps, by
 * the time each click took since the knob's last one (`turned_ms`, which this keeps). Notch by notch (120 ms a click
 * or more), a click is 1. Faster, it is half of the value's own click (`per_click`, param_spec_t's), then all of it,
 * then 2 and 4 times that. The value then takes the steps with param_turned and a click of 1 (panel_fine).
 * With OCT- held a knob does not go by steps: it snaps (param_snapped) */
static int32_t panel_knob_steps(uint32_t per_click, int32_t clicks, uint32_t now_ms, uint32_t *turned_ms)
{
    uint32_t each;
    if (!clicks)
        return 0;
    each = (now_ms - *turned_ms) / (uint32_t)(clicks < 0 ? -clicks : clicks);
    *turned_ms = now_ms;
    return clicks * (int32_t)(each >= 120u ? 1u : each >= 60u ? (per_click + 1u) / 2u : each >= 30u ? per_click
                              : each >= 15u ? 2u * per_click : 4u * per_click);
}

/* ---- the bank's page (V0.33) ----
 * SELECT shows one of the bank's twelve LFOs (the keys do not choose an LFO: SELECT alone). White keys 1 to 4
 * (lit; the one in hand blinks) choose the layer: what the four right encoders hold, a set of the shown LFO's values:
 *   WAVE   KNOB1 RATE (synced: RATIO), KNOB2 WIDTH, KNOB3 LEVEL, KNOB4 OFFSET
 *   STEPS  KNOB1 PROB, KNOB2 STEPS, KNOB3 TRIGS, KNOB4 SHIFT
 *   LOOP   KNOB1 LOOP, KNOB2 NAP, KNOB3 WAKE, KNOB4 LSHIFT
 *   MORE   KNOB1 PHASE, KNOB2 SLEW, KNOB3 PAD, KNOB4 RAND
 *   TRIG   KNOB1 TRIGGER, KNOB2 THRESH, KNOB3 SLOPE, KNOB4 nothing (white key 5, Kevin 2026-12-18: what trigs the LFO's cycle again at its PHASE)
 * ALGORITHM is the SHAPE, and a new SHAPE sets the RANGE it fits (in MORE: the RANGE). OCT+ turns
 * its SYNC on or off; PRESETS holds nothing (the clock's tempo is on the SEL page). The LFO key held there: SELECT chooses a source
 * LFO, the four right encoders are its amounts onto the values they hold, of the shown LFO (MORE's have none);
 * the shown LFO's own values do not move. The LFO key held on the play page:
 * SELECT chooses the LFO (the shown one), and the right encoders and PRESETS are its amounts onto the
 * selected voice. */
enum { PANEL_BANK_WAVE, PANEL_BANK_STEPS, PANEL_BANK_LOOP, PANEL_BANK_MORE, PANEL_BANK_TRIG, PANEL_BANK_NSET };
_Static_assert(PANEL_BANK_NSET <= PANEL_LAYER_KEYS, "a key for each layer");
static const param_spec_t panel_bank_lfo_spec = { DRONE_BANK_LFOS - 1u, 1, 0 };
/* each set's four values, KNOB1 to KNOB4, in the order of the bank's cables onto an LFO (DRONE_BANK_TO_...): set s, knob n is cable 4 s + n. An empty place (TRIG's fourth) is
 * DRONE_BANK_NPARAM: it holds no value and no cable */
static const uint8_t panel_bank_knob[PANEL_BANK_NSET][4] = {
    [PANEL_BANK_WAVE] = { DRONE_BANK_RATE, DRONE_BANK_WIDTH, DRONE_BANK_LEVEL, DRONE_BANK_OFFSET },
    [PANEL_BANK_STEPS] = { DRONE_BANK_PROB, DRONE_BANK_STEPS, DRONE_BANK_TRIGS, DRONE_BANK_SHIFT },
    [PANEL_BANK_LOOP] = { DRONE_BANK_LOOP, DRONE_BANK_NAP, DRONE_BANK_WAKE, DRONE_BANK_LSHIFT },
    [PANEL_BANK_MORE] = { DRONE_BANK_PHASE, DRONE_BANK_SLEW, DRONE_BANK_PAD, DRONE_BANK_RAND },
    [PANEL_BANK_TRIG] = { DRONE_BANK_TRIGGER, DRONE_BANK_THRESH, DRONE_BANK_SLOPE, DRONE_BANK_NPARAM },
};
_Static_assert(DRONE_BANK_TO_TRIGGER == 4 * PANEL_BANK_TRIG && DRONE_BANK_NCABLED == 4 * PANEL_BANK_TRIG + 3 && DRONE_BANK_TO_PROB == 4 && DRONE_BANK_TO_LOOP == 8 && DRONE_BANK_TO_PHASE == 12,
               "a cable onto each value the sets' knobs hold, in the sets' order: each value of the knobs takes an LFO (the last layer's three, its fourth place none)");
/* the cable (DRONE_BANK_TO_...) onto the value KNOB n + 1 holds in a set, or DRONE_BANK_NCABLED: none */
static uint32_t panel_bank_cable(uint32_t set, uint32_t n)
{
    return set < PANEL_BANK_NSET && n < 4u && 4u * set + n < DRONE_BANK_NCABLED ? 4u * set + n : DRONE_BANK_NCABLED;
}

static uint32_t panel_bank_select(uint32_t lfo, int32_t clicks)        /* SELECT: the LFO, 1 to 12 */
{
    return (uint32_t)param_turned(&panel_bank_lfo_spec, (int32_t)(lfo < DRONE_BANK_LFOS ? lfo : DRONE_BANK_LFOS - 1u), clicks);
}
/* the bank's page: SELECT's clicks choose the LFO shown, or with the LFO key held (`held`) the source of the
 * amounts; the other one stays */
static void panel_bank_choose(uint32_t *shown, uint32_t *source, int held, int32_t clicks)
{
    uint32_t *chosen = held ? source : shown;
    *chosen = panel_bank_select(*chosen, clicks);
}

/* what an encoder holds on the bank's page: one of the shown LFO's values (`which`: DRONE_BANK_...) or the
 * cable of the source (an LFO, the LFO key held; an envelope, the ENV key held) onto one of its values (`which`: DRONE_BANK_TO_...); the SEL page's tempo and its cable are the other two kinds */
enum { PANEL_HOLDS_NOTHING, PANEL_HOLDS_VALUE, PANEL_HOLDS_TEMPO, PANEL_HOLDS_AMOUNT, PANEL_HOLDS_TEMPO_AMOUNT };      /* TEMPO and TEMPO_AMOUNT are the SEL page's */
typedef struct { uint8_t kind, which; } panel_bank_holds_t;
/* `set`: the layer in hand; `held`: the LFO key or the ENV key is down; `sync`: the shown LFO is synced. SELECT and PRESETS hold none of these */
static panel_bank_holds_t panel_bank_holds(uint32_t set, uint32_t encoder, int held, int sync)
{
    panel_bank_holds_t holds = { PANEL_HOLDS_NOTHING, 0 };
    uint32_t n = encoder - PANEL_ENC_VALUES;
    set = set < PANEL_BANK_NSET ? set : PANEL_BANK_WAVE;
    if (encoder == PANEL_ENC_KIND && !held) {
        holds.kind = PANEL_HOLDS_VALUE;
        holds.which = set == PANEL_BANK_MORE ? DRONE_BANK_RANGE : DRONE_BANK_SHAPE;
    } else if (encoder >= PANEL_ENC_VALUES && n < 4u && held) {
        if (panel_bank_cable(set, n) < DRONE_BANK_NCABLED) {
            holds.kind = PANEL_HOLDS_AMOUNT;
            holds.which = (uint8_t)panel_bank_cable(set, n);
        }
    } else if (encoder >= PANEL_ENC_VALUES && n < 4u && panel_bank_knob[set][n] < DRONE_BANK_NPARAM) {
        holds.kind = PANEL_HOLDS_VALUE;
        holds.which = panel_bank_knob[set][n];
        holds.which = holds.which == DRONE_BANK_RATE && sync ? DRONE_BANK_RATIO : holds.which;
    }
    return holds;
}
/* a phase, 0 .. 127 (1/128 of a turn: an LFO's PHASE, a sequencer's), after its knob's steps: it goes round the turn at both ends (a byte above 127 is
 * held at 127 first, as the sequencer's law holds it) */
static uint32_t panel_phase_round(uint32_t phase, int32_t steps)
{
    int32_t turned = ((int32_t)(phase > 127u ? 127u : phase) + steps % 128) % 128;
    return (uint32_t)(turned < 0 ? turned + 128 : turned);
}
/* a bank LFO's value after its knob's steps (its smallest ones: panel_knob_steps, or the clicks as they are for a
 * value of one step a click), or with `snap` after its clicks to the next of its places (param_snapped). The PHASE
 * goes round the cycle, as a phase does. TRIGS and WAKE never go below 1: the engine takes 0 as 1 */
static uint32_t panel_bank_turned(uint32_t param, uint32_t value, int32_t steps, int snap)
{
    const param_spec_t *spec = &drone_bank_spec[param < DRONE_BANK_NPARAM ? param : DRONE_BANK_RATE];
    param_spec_t by_one = panel_fine(spec);
    uint32_t turned;
    snap = snap && param != DRONE_BANK_TRIGGER && param != DRONE_BANK_SLOPE;     /* a switch goes one stop a click with `snap` too: its places are not its stops */
    if (param == DRONE_BANK_PHASE && !snap)
        return panel_phase_round(value & 127u, steps);
    turned = (uint32_t)(snap ? param_snapped(spec, (int32_t)value, steps) : param_turned(&by_one, (int32_t)value, steps));
    return !turned && (param == DRONE_BANK_TRIGS || param == DRONE_BANK_WAKE) ? 1u : turned;
}
/* the same in an LFO's values (`knob`, DRONE_BANK_NPARAM of them); a SHAPE that changes sets the RANGE it fits */
static void panel_bank_turn(volatile uint8_t *knob, uint32_t param, int32_t steps, int snap)
{
    uint32_t was = knob[param];
    knob[param] = (uint8_t)panel_bank_turned(param, was, steps, snap);
    if (param == DRONE_BANK_SHAPE && knob[param] != was)
        knob[DRONE_BANK_RANGE] = (uint8_t)!drone_bank_both_ways[knob[param]];
}
/* the SEL page's TEMPO: 10 .. 300 BPM, after its steps of 1 BPM, or with `snap` after its clicks to the next ten */
static uint32_t panel_tempo_turned(uint32_t tempo, int32_t steps, int snap)
{
    int32_t to = (int32_t)(tempo > DRONE_TEMPO_HIGH ? DRONE_TEMPO_HIGH : tempo);
    steps = steps > (int32_t)DRONE_TEMPO_HIGH ? (int32_t)DRONE_TEMPO_HIGH : steps < -(int32_t)DRONE_TEMPO_HIGH ? -(int32_t)DRONE_TEMPO_HIGH : steps;
    to = snap ? param_snapped_every(to, steps, 10) : to + steps;
    return to < (int32_t)DRONE_TEMPO_LOW ? DRONE_TEMPO_LOW : to > (int32_t)DRONE_TEMPO_HIGH ? DRONE_TEMPO_HIGH : (uint32_t)to;
}

/* an encoder's clicks on the bank's page, onto what it holds (`holds`, panel_bank_holds): LFO `lfo`'s value, or the cable of `from` (knob.h: KNOB_FROM_LFO + an LFO, KNOB_FROM_ENV + an
 * envelope) onto LFO `lfo`'s value (the SEL page's TEMPO, and its cable, come through here too: panel_sel_apply). The audio interrupt reads them while
 * this writes them: a value read half written is one value, a byte (a cable: panel_cable_set). `steps`: the knob's steps (panel_knob_steps),
 * or with `snap` its clicks */
static void panel_bank_apply(volatile drone_controls_t *c, uint32_t lfo, uint32_t from, panel_bank_holds_t holds, int32_t steps, int snap)
{
    if (holds.kind == PANEL_HOLDS_VALUE)
        panel_bank_turn(c->bank[lfo % DRONE_BANK_LFOS], holds.which, steps, snap);
    else if (holds.kind == PANEL_HOLDS_TEMPO)
        c->tempo = (uint16_t)panel_tempo_turned(c->tempo, steps, snap);
    else if (holds.kind == PANEL_HOLDS_AMOUNT)
        panel_cable_turned(c->bank_mod[lfo % DRONE_BANK_LFOS][holds.which % DRONE_BANK_NCABLED], from, steps, snap);
    else if (holds.kind == PANEL_HOLDS_TEMPO_AMOUNT)
        panel_cable_turned(c->tempo_mod, from, steps, snap);
}

/* ---- the ENV page (Kevin's D27, D28, 2026-12-07; its sequencer gone, 2026-12-18: the TRIGGER takes its place) ----
 * SELECT shows one of the twelve envelopes (ENV 1 .. 12). White keys 1 to 3 (lit; the one in hand blinks) choose the layer, a set of the shown envelope's values on the four right encoders:
 *   ADSR    KNOB1 ATTACK, KNOB2 DECAY, KNOB3 SUSTAIN, KNOB4 RELEASE
 *   CURVES  KNOB1 ATK CURVE, KNOB2 DCY CURVE, KNOB3 REL CURVE
 *   TRIG    KNOB1 TRIGGER, KNOB2 THRESH, KNOB3 SLOPE, KNOB4 GATE
 * ALGORITHM, OCT+ and PRESETS hold nothing; OCT- snaps a knob. The LFO key held (or assign mode): SELECT chooses a source LFO, and the right encoders are its cables onto the values they
 * hold (Kevin's rule: every knob takes an LFO); the ENV key held: the same with a source envelope (an envelope onto its own knobs takes its level of the call before: drone.h's drone_env_run) */
enum { PANEL_ENV_ADSR, PANEL_ENV_CURVES, PANEL_ENV_TRIG, PANEL_ENV_NSET };
static const uint8_t panel_env_knob[PANEL_ENV_NSET][4] = {     /* each set's four values, KNOB1 to KNOB4; DRONE_ENV_NPARAM: none */
    [PANEL_ENV_ADSR] = { DRONE_ENV_ATTACK, DRONE_ENV_DECAY, DRONE_ENV_SUSTAIN, DRONE_ENV_RELEASE },
    [PANEL_ENV_CURVES] = { DRONE_ENV_ATTACK_CURVE, DRONE_ENV_DECAY_CURVE, DRONE_ENV_RELEASE_CURVE, DRONE_ENV_NPARAM },
    [PANEL_ENV_TRIG] = { DRONE_ENV_TRIGGER, DRONE_ENV_THRESH, DRONE_ENV_SLOPE, DRONE_ENV_GATE },
};
_Static_assert(PANEL_ENV_NSET <= PANEL_LAYER_KEYS && DRONE_ENV_NCABLED == DRONE_ENV_NPARAM, "a key for each layer, and a cable onto each value: cable k onto value k");
static uint32_t panel_env_cable(uint32_t set, uint32_t n)       /* the value (and its cable) KNOB n + 1 holds in a set, or DRONE_ENV_NCABLED: none */
{
    return set < PANEL_ENV_NSET && n < 4u ? panel_env_knob[set][n] : DRONE_ENV_NCABLED;
}
/* what an encoder holds on the ENV page (as panel_bank_holds): a value of the shown envelope (`which`: DRONE_ENV_...), or the source's cable onto one (`which`: the same). `held`: the
 * LFO key or the ENV key is down */
static panel_bank_holds_t panel_env_holds(uint32_t set, uint32_t encoder, int held)
{
    panel_bank_holds_t holds = { PANEL_HOLDS_NOTHING, 0 };
    uint32_t n = encoder - PANEL_ENC_VALUES;
    set = set < PANEL_ENV_NSET ? set : PANEL_ENV_ADSR;
    if (encoder >= PANEL_ENC_VALUES && n < 4u && panel_env_cable(set, n) < DRONE_ENV_NCABLED) {
        holds.kind = held ? PANEL_HOLDS_AMOUNT : PANEL_HOLDS_VALUE;
        holds.which = (uint8_t)panel_env_cable(set, n);
    }
    return holds;
}
/* an envelope's value after its knob's steps (its smallest ones, or the clicks as they are for a value of one step a click), or with `snap` after its clicks to the next of its places
 * (param_snapped). A switch (TRIGGER, SLOPE, GATE) goes one stop a click with `snap` too: its places are not its stops */
static uint32_t panel_env_turned(uint32_t param, uint32_t value, int32_t steps, int snap)
{
    const param_spec_t *spec = &drone_env_spec[param < DRONE_ENV_NPARAM ? param : DRONE_ENV_ATTACK];
    param_spec_t by_one = panel_fine(spec);
    snap = snap && param != DRONE_ENV_TRIGGER && param != DRONE_ENV_SLOPE && param != DRONE_ENV_GATE;
    return (uint32_t)(snap ? param_snapped(spec, (int32_t)value, steps) : param_turned(&by_one, (int32_t)value, steps));
}
/* an encoder's clicks on the ENV page onto what it holds (panel_env_holds): envelope `env`'s value, or the cable of `from` (knob.h) onto it. `steps`: the knob's steps, or with `snap` its clicks */
static void panel_env_apply(volatile drone_controls_t *c, uint32_t env, uint32_t from, panel_bank_holds_t holds, int32_t steps, int snap)
{
    env %= DRONE_ENVS;
    if (holds.kind == PANEL_HOLDS_VALUE && holds.which < DRONE_ENV_NPARAM)
        c->env[env][holds.which] = (uint8_t)panel_env_turned(holds.which, c->env[env][holds.which], steps, snap);
    else if (holds.kind == PANEL_HOLDS_AMOUNT && holds.which < DRONE_ENV_NCABLED)
        panel_cable_turned(c->env_mod[env][holds.which], from, steps, snap);
}

/* THRESH and SLOPE are for an LFO as the TRIGGER: with OFF, a SEQ or the kick's sequencer they do nothing, and their dials go dim (VIEW_DIM, as a dead knob's). `trigger`: the TRIGGER the engine
 * has now (DRONE_TRIG_...), with its cables */
static int panel_trigger_is_lfo(uint32_t trigger)
{
    return trigger >= DRONE_TRIG_LFO && trigger < DRONE_TRIG_SEQ;
}
static int panel_env_dim(uint32_t param, uint32_t trigger)     /* an envelope's value `param` (DRONE_ENV_...) does nothing with that TRIGGER */
{
    return (param == DRONE_ENV_THRESH || param == DRONE_ENV_SLOPE) && !panel_trigger_is_lfo(trigger);
}
static int panel_bank_dim(uint32_t param, uint32_t trigger)    /* the same of a bank LFO's value (DRONE_BANK_...) */
{
    return (param == DRONE_BANK_THRESH || param == DRONE_BANK_SLOPE) && !panel_trigger_is_lfo(trigger);
}

/* ---- the SEL page ----
 * KNOB1 is the clock's TEMPO (what PRESETS held on the bank's page until now: 10 .. 300 BPM, 1 BPM a click, with the snap key to the next ten), KNOB2 the global key's ROOT (C to B),
 * KNOB3 its SCALE (OFF: no key, all the note names are white and the ROOT and the MODE do nothing; MAJOR, HARMONIC MINOR, MELODIC MINOR) and KNOB4 its MODE (1 to 7: the step of the scale that the way up from the ROOT starts at; ROOT C, MAJOR, MODE 2 is C dorian). The lists go a click at a time and stop at their ends,
 * with the snap key or not. The LFO key held (`held`): SELECT chooses the source LFO and KNOB1 is its cable onto the tempo; the ENV key held: the same with a source envelope; the key takes
 * none. SELECT, ALGORITHM and PRESETS hold nothing there. The page also shows the version and the processor's load (view.h) */
enum { PANEL_SEL_TEMPO, PANEL_SEL_ROOT, PANEL_SEL_SCALE, PANEL_SEL_MODE, PANEL_SEL_NKNOB };
static const param_spec_t panel_sel_spec[PANEL_SEL_NKNOB] = {       /* the lists' (the MODE counts from 0 here: its value less 1) */
    [PANEL_SEL_ROOT] = { 11, 1, 0 }, [PANEL_SEL_SCALE] = { DRONE_NSCALE, 1, 1 }, [PANEL_SEL_MODE] = { 6, 1, 0 },
};
/* the SCALE's place in its list: OFF, then the scales (DRONE_SCALE_...) */
static uint32_t panel_scale_place(uint32_t scale)
{
    return scale < DRONE_NSCALE ? scale + 1u : 0u;
}
static int32_t panel_sel_knob(uint32_t encoder, int held)       /* PANEL_SEL_...: what an encoder holds on the SEL page, or -1 */
{
    uint32_t n = encoder - PANEL_ENC_VALUES;
    return encoder < PANEL_ENC_VALUES || n >= PANEL_SEL_NKNOB || (held && n != PANEL_SEL_TEMPO) ? -1 : (int32_t)n;
}
/* the clicks of the encoder that holds `knob` (panel_sel_knob), onto the controls: the tempo (`steps`: the knob's steps, or with `snap` its clicks; held: the cable of `from`, knob.h,
 * onto it), or the key's value by clicks. A value that is out of its range comes back into it */
static void panel_sel_apply(volatile drone_controls_t *c, uint32_t from, uint32_t knob, int held, int32_t steps, int snap)
{
    if (knob == PANEL_SEL_TEMPO)
        panel_bank_apply(c, 0, from, (panel_bank_holds_t){ (uint8_t)(held ? PANEL_HOLDS_TEMPO_AMOUNT : PANEL_HOLDS_TEMPO), 0 }, steps, snap);
    else if (knob == PANEL_SEL_ROOT)
        c->key.root = (uint8_t)param_turned(&panel_sel_spec[PANEL_SEL_ROOT], c->key.root, steps);
    else if (knob == PANEL_SEL_SCALE) {
        uint32_t place = (uint32_t)param_turned(&panel_sel_spec[PANEL_SEL_SCALE], (int32_t)panel_scale_place(c->key.scale), steps);
        c->key.scale = (uint8_t)(place ? place - 1u : DRONE_SCALE_OFF);
    } else if (knob == PANEL_SEL_MODE)
        c->key.mode = (uint8_t)(1 + param_turned(&panel_sel_spec[PANEL_SEL_MODE], (c->key.mode ? c->key.mode : 1) - 1, steps));
}

/* the LFO key held on the play page: what of the selected voice an encoder's amount is onto (PLAY_BANKED_...), or -1.
 * The rule: each value that one of the four right encoders holds, in each layer, takes an LFO, on the same encoder.
 * So TONE, SPEED, GRIT and, on ALGORITHM in every layer, the STYLE (not on a BOW, OP5's: it has no amount onto its STYLE); in the second layer the FREQ and, on a BOW, the RING and the BOUNCE; on key 8
 * the GAIN; on key 9 the band's HP, POSITION and LP, and on a BOW the BRIGHT; in the BOW's fourth the STRUCTURE and the FEEDBACK, in its fifth the COMB, the COMB FREQ, the CUTOFF and the RESONANCE;
 * in a RUNGLER's, METAL's or FORMULA's fourth its four SOURCE values; PRESETS the FREQ in all. A BOW's SOURCE (a choice of a voice) takes none, and the howl's values none; a GLASS's cable's five
 * have cables of their own, as the VCA (-1 here) */
static int32_t panel_banked(uint32_t encoder, int layer, int kind)
{
    enum { N = -1 };
    static const int8_t banked[PANEL_PLAY_KEYS][4] = { { PLAY_BANKED_TONE, PLAY_BANKED_SPEED, PLAY_BANKED_GRIT, N }, { PLAY_BANKED_FREQ, PLAY_BANKED_RING, N, PLAY_BANKED_BOUNCE },
                                                       { N, N, PLAY_BANKED_BRIGHT, N }, { PLAY_BANKED_STRUCTURE, PLAY_BANKED_FEEDBACK, N, N },
                                                       { PLAY_BANKED_COMB, PLAY_BANKED_COMB_FREQ, PLAY_BANKED_CUTOFF, PLAY_BANKED_RESONANCE },
                                                       { N, N, N, N }, { N, N, N, N }, { N, N, PLAY_BANKED_GAIN, N },      /* the loop: no amount; the GAIN on key 8 */
                                                       { PLAY_BANKED_HP, PLAY_BANKED_POS, N, PLAY_BANKED_LP }, { N, N, N, N } };     /* the band on key 9; the VCA's are its own */
    static const int8_t source_banked[4] = { PLAY_BANKED_SOURCE1, PLAY_BANKED_SOURCE2, PLAY_BANKED_SOURCE3, PLAY_BANKED_SOURCE4 };
    uint32_t n = encoder - PANEL_ENC_VALUES;
    int32_t onto = encoder == PANEL_ENC_MOVE ? PLAY_BANKED_FREQ : encoder == PANEL_ENC_KIND ? (kind & PANEL_PLAY_BOW ? -1 : PLAY_BANKED_STYLE)
                 : !(encoder >= PANEL_ENC_VALUES && n < 4u) || layer < 0 || layer >= (int)PANEL_PLAY_KEYS
                   || layer == panel_play_loop_layer(kind) || layer == panel_play_loop_layer(kind) + 1 ? -1         /* the loop takes no amount */
                 : kind & PANEL_PLAY_CABLE && (layer == PANEL_PLAY_CABLE_LAYER || layer == PANEL_PLAY_CABLE_LAYER + 1) ? -1      /* a GLASS's cable: its cables are its own (fb_mod) */
                 : kind & PANEL_PLAY_SOURCE && layer == PANEL_PLAY_SOURCE_LAYER ? source_banked[n]
                 : banked[layer][n];
    return onto >= PLAY_BANKED_RING && onto <= PLAY_BANKED_RESONANCE && !(kind & PANEL_PLAY_BOW) ? -1 : onto;
}
/* a designed knob's cables (knob.h), the LFO key or the ENV key held: PANEL_BANKED_DESIGN + its slot, past every PLAY_BANKED_ place and the VCA's. Its cables are play_voice_t's
 * design_mod, not its banked_mod (main.c's voice_cables) */
#define PANEL_BANKED_DESIGN (PLAY_NBANKED + 1)
static int32_t panel_banked_design(int32_t banked)     /* the slot a designed knob's code is of, or -1 */
{
    return banked >= PANEL_BANKED_DESIGN && banked < PANEL_BANKED_DESIGN + (int32_t)DESIGN_SLOTS ? banked - PANEL_BANKED_DESIGN : -1;
}
/* the same on a designed voice (panel_voice_knob): ALGORITHM and PRESETS as on every voice, the defaults' keys as on every voice (the GAIN's and the band's amounts); the four right encoders
 * else what they hold: a designed knob its cables (PANEL_BANKED_DESIGN + its slot); the design's FREQ knob the FREQ's amounts, the ones PRESETS sets, as KNOB1 of the second layer on a voice
 * with no design (Kevin, 2026-12-17: "every knob the same"); an empty knob none (the VCA's are its own) */
static int32_t panel_voice_banked(uint32_t encoder, int layer, int kind, const design_t *design)
{
    int usual = layer >= 0 && layer < (int)PANEL_LAYER_KEYS && PANEL_PLAY_FIXED >> layer & 1u;
    int32_t knob = panel_voice_knob(encoder, layer, kind, design);
    if (!design || encoder < PANEL_ENC_VALUES || encoder >= PANEL_ENC_VALUES + 4u || usual)
        return panel_banked(encoder, layer, kind);
    return knob == PANEL_PLAY_FREQ ? PLAY_BANKED_FREQ : panel_play_design(knob) >= 0 ? PANEL_BANKED_DESIGN + panel_play_design(knob) : -1;
}
/* the sources a cable takes (knob.h's knob_sources): the voices' (play_voice_sources: their knobs, their VCAs, their designed knobs that they are heard with), the kick's, its sequencer's, SEQ 1 to
 * SEQ 12's and the envelopes' knobs'. `c`: the controls (the kick, the sequencers, the envelopes) */
static uint32_t panel_knob_sources(const volatile knob_mod_t mod[KNOB_MODS])     /* knob_sources of a knob in the controls */
{
    knob_mod_t now[KNOB_MODS];
    uint32_t n;
    for (n = 0; n < KNOB_MODS; n++)
        now[n] = (knob_mod_t){ mod[n].from, mod[n].amount };
    return knob_sources(now);
}
static uint32_t panel_sources_used(const play_voice_t voice[DRONE_VOICES], const volatile drone_controls_t *c)
{
    uint32_t v, k, used = 0;
    for (v = 0; v < DRONE_VOICES; v++)
        used |= play_voice_sources(&voice[v]);
    for (k = 0; k < DRONE_KICK_NKNOB; k++)
        used |= panel_knob_sources(c->kick.knob_mod[k]);
    for (k = 0; k < KICKSEQ_NKNOB; k++)
        used |= panel_knob_sources(c->kick.seq_mod[k]);
    for (k = 0; k < DRONE_SEQS * KICKSEQ_NKNOB; k++)
        used |= panel_knob_sources(c->seq_mod[k / KICKSEQ_NKNOB][k % KICKSEQ_NKNOB]);
    for (k = 0; k < DRONE_ENVS * DRONE_ENV_NCABLED; k++)
        used |= panel_knob_sources(c->env_mod[k / DRONE_ENV_NCABLED][k % DRONE_ENV_NCABLED]);
    return used;
}
/* bit l: a cable of the bank's LFO l onto anything of a voice, the kick, its sequencer or an envelope (panel_sources_used) */
static uint32_t panel_bank_used(const play_voice_t voice[DRONE_VOICES], const volatile drone_controls_t *c)
{
    return panel_sources_used(voice, c) >> KNOB_FROM_LFO & ((1u << DRONE_BANK_LFOS) - 1u);
}
/* bit e: the same of envelope e */
static uint32_t panel_env_used(const play_voice_t voice[DRONE_VOICES], const volatile drone_controls_t *c)
{
    return panel_sources_used(voice, c) >> KNOB_FROM_ENV & ((1u << DRONE_ENVS) - 1u);
}

/* ---- the kick's page (OP6) ----
 * Three layers, on white keys 1 to 3: the first KNOB1 to KNOB4 the three parts' MOD LEVELs, CLICK, BODY, TEXTURE, and DRIVE; the second HP (a high-pass, 0 none, 127 at 20 kHz), LP (a low-pass, 127 none, 0 at 20 Hz), HPQ and LPQ (their resonances); the third TAIL (how much of a hit's gate lengthens the body's DECAY: 0 to 200 %; Kevin, 2026-12-21, his D2: "Third layer, white key 3") on KNOB1, and nothing on KNOB2 to KNOB4: the knobs are in the order of the DRONE_KICK_ enum, a layer's four after the other's. ALGORITHM holds nothing (it held the TRIG, the bank's LFO that hit it, until the SEQ page). The
 * other white keys hit it by hand. The LFO key held (or assign mode): SELECT chooses the bank's LFO and the knobs that hold a value are its amounts onto it, in the three
 * layers. EDIT does nothing there, PRESETS holds nothing */
#define PANEL_KICK_LAYERS 3u
_Static_assert(DRONE_KICK_NKNOB > 4u * (PANEL_KICK_LAYERS - 1u) && DRONE_KICK_NKNOB <= 4u * PANEL_KICK_LAYERS && DRONE_KICK_TAIL == 4u * (PANEL_KICK_LAYERS - 1u),
               "four knobs a layer, in the order of the enum, the last layer holding what is left (TAIL, first on it)");
static int32_t panel_kick_knob(uint32_t encoder, int layer)    /* DRONE_KICK_..., or -1: none (ALGORITHM, PRESETS, the empty places of the last layer) */
{
    uint32_t n = encoder - PANEL_ENC_VALUES, knob = (layer > 0 ? (uint32_t)layer : 0u) * 4u + n;
    return encoder < PANEL_ENC_VALUES || n >= 4u || knob >= DRONE_KICK_NKNOB ? -1 : (int32_t)knob;
}
static int32_t panel_kick_banked(uint32_t encoder, int layer)  /* the LFO key held: the value an encoder's amount is onto (DRONE_KICK_...), or -1 */
{
    return panel_kick_knob(encoder, layer);
}
/* the white keys that hit the kick by hand, on its page and its sequencer's: all but the keys of the set `layers` (F, G, A, B, C, D, E from key 0: 0, 2, 4, 6, 7, 9, 11 of
 * each twelve) */
static int panel_kick_hit(uint32_t notes, uint32_t layers)
{
    uint32_t key, hit = 0;
    for (key = 0; key < 27u; key++)
        hit |= (notes >> key & 1u) && (0xAD5u >> (key % 12u) & 1u) && panel_layer_of_keys(1u << key, layers) < 0;
    return (int)hit;
}

/* ---- the kick's sequencer's page (the SEQ key), and SEQ 1 to SEQ 12's ----
 * SELECT (the LFO key not held) chooses the sequencer the page is of: the kick's (PANEL_SEQ_KICK), then SEQ 1 to SEQ 12, thirteen stops that end at both ends. SEQ n is a copy of the kick's:
 * the same three layers, the same knobs and cables on its own values (drone_controls_t's seq, seq_mod); the white keys that are not a layer's hit the kick on both.
 * Three layers, on white keys 1 to 3 (Kevin's D5 and D6, 2026-12-19: local/specs/seq_branches_mapping.md); KNOB1 to KNOB4 hold: the first STEPS, HITS, ROT, REST, the second
 * CURVE, GRID, BRANCHES and PHASE (the gate curve's turn: Kevin, 2026-12-20, "add phase to seq gate length waveform"), the third SHAPE, CYCLES, GATE, DEPTH; ALGORITHM LENGTH and PRESETS the DICE in all. The other white keys hit the kick by hand, as on its
 * page. The LFO key held (or assign mode): SELECT chooses the bank's LFO and the four knobs are its amounts onto what they hold, in the three layers; nothing else
 * moves. EDIT does nothing there; OCT+ switches PER on the third layer (panel_seq_oct_up) */
#define PANEL_SEQ_LAYERS 3u
_Static_assert(PANEL_SEQ_LAYERS <= PANEL_LAYER_KEYS, "a key for each layer");
#define PANEL_SEQ_KICK 0u
#define PANEL_SEQ_STOPS (DRONE_SEQS + 1u)
static const param_spec_t panel_seq_which_spec = { DRONE_SEQS, 1, PANEL_SEQ_KICK };
static uint32_t panel_seq_select(uint32_t which, int32_t clicks)       /* SELECT's clicks on the SEQ page: KICK, SEQ 1 .. SEQ 12 */
{
    return (uint32_t)param_turned(&panel_seq_which_spec, (int32_t)(which > DRONE_SEQS ? DRONE_SEQS : which), clicks);
}
static int32_t panel_seq_knob(uint32_t encoder, int layer)     /* KICKSEQ_..., or -1: none */
{
    static const int8_t knob[PANEL_SEQ_LAYERS][4] = { { KICKSEQ_STEPS, KICKSEQ_HITS, KICKSEQ_ROT, KICKSEQ_REST }, { KICKSEQ_CURVE, KICKSEQ_GRID, KICKSEQ_BRANCHES, KICKSEQ_PHASE },
                                                     { KICKSEQ_SHAPE, KICKSEQ_CYCLES, KICKSEQ_GATE, KICKSEQ_DEPTH } };
    uint32_t n = encoder - PANEL_ENC_VALUES;
    layer = layer > 0 && layer < (int)PANEL_SEQ_LAYERS ? layer : 0;
    if (encoder == PANEL_ENC_KIND)
        return KICKSEQ_LENGTH;
    if (encoder == PANEL_ENC_MOVE)
        return KICKSEQ_DICE;
    return encoder < PANEL_ENC_VALUES || n >= 4u ? -1 : knob[layer][n];
}
static int32_t panel_seq_banked(uint32_t encoder, int layer)   /* the LFO key held: the knob an encoder's amount is onto (KICKSEQ_STEPS .. KICKSEQ_DEPTH), or -1 */
{
    int32_t knob = panel_seq_knob(encoder, layer);
    return knob < KICKSEQ_NKNOB ? knob : -1;
}
/* a value that goes one a click, however fast the knob turns, and stops at its ends: the counts (STEPS, HITS, ROT, REST, BRANCHES) and the choices (GRID, CYCLES, LENGTH, PER,
 * the DICE). CURVE, SHAPE, GATE and DEPTH turn as a play knob does */
static int panel_seq_by_click(uint32_t which)
{
    return which == KICKSEQ_STEPS || which == KICKSEQ_HITS || which == KICKSEQ_ROT || which == KICKSEQ_REST || which == KICKSEQ_GRID || which == KICKSEQ_BRANCHES
           || which == KICKSEQ_CYCLES || which >= KICKSEQ_NKNOB;
}
/* such a value after its clicks, from where it is kept in its range. STEPS stays 1 or more: the engine takes 0 as 1 */
static uint32_t panel_seq_clicked(uint32_t which, uint32_t value, int32_t clicks)
{
    const param_spec_t *spec = &kickseq_spec[which < KICKSEQ_NVALUE ? which : KICKSEQ_HITS];
    uint32_t to = (uint32_t)param_turned(spec, (int32_t)(value > spec->top ? spec->top : value), clicks);
    return which == KICKSEQ_STEPS && !to ? 1u : to;
}
/* STEPS with OCT- held (`snap`; Kevin, 2026-12-20: "Shift (oct-) + step = increment by 16"): each click goes to the next multiple of 16, both ways, as the SEL page's TEMPO goes to the next ten:
 * 1, 16, 32, 48, 64 (param_snapped_every). It stays in 1 .. 64, and a value above 64 (a saved one) is 64 first. Only STEPS snaps: the other counts keep going one a click */
static uint32_t panel_seq_steps_snapped(uint32_t steps, int32_t clicks)
{
    int32_t to = (int32_t)(steps > KICKSEQ_STEPS_TOP ? KICKSEQ_STEPS_TOP : steps);
    clicks = clicks > (int32_t)KICKSEQ_STEPS_TOP ? (int32_t)KICKSEQ_STEPS_TOP : clicks < -(int32_t)KICKSEQ_STEPS_TOP ? -(int32_t)KICKSEQ_STEPS_TOP : clicks;
    to = param_snapped_every(to, clicks, 16);
    return to < 1 ? 1u : to > (int32_t)KICKSEQ_STEPS_TOP ? KICKSEQ_STEPS_TOP : (uint32_t)to;
}
/* OCT+ on the third layer switches PER, BAR or LOOP, as it switches a mixer channel's sends PRE or POST; on the first two layers it does nothing, nor with the LFO or ENV key held
 * (`held`: the knobs are cables then). Gives the encoder whose value line then says it (CYCLES' words end A BAR or A LOOP), or -1: nothing was done */
#define PANEL_SEQ_PER_LAYER 2
static int32_t panel_seq_oct_up(int layer, int held, volatile uint8_t *seq)
{
    uint32_t n;
    if (held || layer != PANEL_SEQ_PER_LAYER)
        return -1;
    seq[KICKSEQ_PER] = seq[KICKSEQ_PER] ? 0u : 1u;       /* a byte out of its range (above 1) is taken as 1: it goes to BAR */
    for (n = 0; n < 4u; n++)
        if (panel_seq_knob(PANEL_ENC_VALUES + n, layer) == KICKSEQ_CYCLES)
            return (int32_t)(PANEL_ENC_VALUES + n);
    return -1;
}
/* the buttons' lights (`lights`: panel_button_lights') on the SEQ page: OCT+ is lit on the third layer only, where it has a use; every other page keeps them as they are */
static uint32_t panel_seq_lights(uint32_t lights, uint32_t page, int layer)
{
    return page == PANEL_SEQ && layer != PANEL_SEQ_PER_LAYER ? lights & ~(1u << PANEL_BTN_OCT_UP) : lights;
}

/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Kevin Sint */
/* SINT_BOURDON (was SINT_FM1_DR1): the empty firmware. It has only what keeps the FM-1 replaceable:
 *   - the boot guard: two starts in a row that do not stay up 2 s end in the chip's update mode
 *   - the update entry: the installer (bsp/tools/fm1_install.py) replaces this firmware over USB-MIDI
 *   - update mode on request: the USB-MIDI command, or 'u' on the serial port; 'r' restarts, 'c' prints the last crash's record, any other character prints the status line
 *   - test commands on the serial port, each answered with the status line (serial_cmd.h): S<voice 1-4><style 0-9 but 6> sets a voice's style as
 *     the play page's STYLE knob does (OP5 is the BOW always, and no other voice is: it does nothing for voice 5 and for style 6, BOW), M<hex><hex> sets the mutes (bit 0 to 4 OP1 to OP5, bit 5 the kick), H hits the kick once, D<0-5><hh> sets a voice's DUCK
 *     (1 to 5) or the duck's DEPTH (0), hh from 00 to 7F, as OCT- with the level's knob and KNOB4 of the DUCK page do (a DUCK is 0.39 dB a place, not on the mixer's SQUARE curve), Q<0-E><hh> sets a value of the kick's sequencer
 *     (0 STEPS .. E the DICE, kickseq.h's places, kept in its range; hh to 7F), W<0-C><0-E><hh> a value of any sequencer (0 the kick's, 1 to C SEQ 1 to SEQ 12; hh to FF: a byte above a value's top is kept at it, STEPS and HITS at 64), P is a press of PLAY/STOP, K puts the render on one core, or again on two (the same sound: a measure). V<hh> changes nothing: it gives part hh of the values as SAVE would keep them
 *   - the watchdog and the hardware guards; a crash shows a red screen, then restarts
 * and the sound engine (drone.h), five voices, OP1 to OP5, on the first five black keys:
 *   - a press of the voice's key selects it, on every page (in the end of the chain the mixer opens on its channel); a muted voice rests, except while the BOW (OP5) that is heard takes it as its SOURCE
 *   - at a start the voices muted are the ones SAVE kept, all of them too (mixer_muted_at_start); with nothing saved, voice 1 is heard (MIXER_MUTED_FRESH)
 *   - an OP key with OCT- held mutes its voice, or not, on every page; an OP key's light is on, and blinks while its voice is muted
 *   - ARP and REC mute all the voices and the kick (panel_mutes_all); the other buttons have a use; the MASTER knob is the level
 *   - the ENV key, pressed and let go, opens the ENV page, the twelve envelopes (drone.h: ATK DCY SUS REL, a curve for each stage, and the TRIGGER that trigs them, an LFO or a sequencer), and
 *     again goes back; held on the play page, SELECT chooses the envelope and the VCA's knob
 *     (white key 10, KNOB4) is its amount onto the selected voice's VCA
 *   - the KICK (drone.h, kick.h), a drum on OP6: the key, or SELECT past OP5 on the play page, selects it and opens its page (in the end of the chain the mixer on its channel); its white keys hit it, or its
 *     sequencer (kickseq.h): the SEQ key opens its page, twelve knobs on three layers that make its loop, and again goes back; there SELECT chooses the kick's sequencer or SEQ 1 to SEQ 12,
 *     twelve copies of it that trig the envelopes and the LFOs; OCT- and OP6 mute it; its channel is the mixer's sixth strip
 *   - SAVE writes all the values the player sets into the flash, and a start reads them back (store.h); EDIT opens a menu
 *     of four actions on the selected voice: random voice, random LFO amounts, reset LFO amounts, set the knobs (panel.h, style.h)
 * Each voice is a patch (drone.h): a chain of blocks that the player makes, on its own page (panel.h):
 *   - the SELECT encoder moves the cursor along the chain; the four right encoders are the values of the block
 *     under it, or on OUT the voice's level, fade and send; the ALGORITHM encoder is the block's kind
 *   - OCT- was the shift key until V0.35 (SELECT chose a block, PRESETS moved it, the encoders had their second
 *     values). It is the snap key now: held, a knob's click takes its value to the next of its places (its bottom,
 *     middle, value at power-on, top). The second sets are layers, on the leftmost white keys: the play page's three
 *     (white keys 1 to 3; OP5, the BOW, has a fourth and a fifth, keys 4 and 5, and its ALGORITHM is its SOURCE, what its loop takes: its string's own sound (SELF), which goes back into the bow's speed, or another voice's, OP1 to OP4, which pushes the string; a RUNGLER, METAL or FORMULA voice a fourth), the bank's page's four (white keys 1 to 4). No key opens a patch's page, so its second set has none
 *   - OCT+ moves the pitch of the oscillator under the cursor an octave up; with OCT- held, an octave down
 *   - the LFO key, pressed and let go, opens the bank's page (V0.32): the twelve LFOs for the whole instrument and
 *     the clock's tempo, white keys 1 to 5 the layer, the set of an LFO's values the right encoders hold (the fifth: its TRIGGER, THRESH and SLOPE); again, it
 *     goes back. Held there: a source LFO's amounts onto the shown one's values and the tempo. Held on the play
 *     page: the bank's amounts onto the selected voice. With OCT- held, a press of it holds it for us (assign mode) until LFO or HOME is pressed
 *   - on the play page SELECT chooses the voice (OP1 to OP5), a click each; with the LFO key held or latched, the bank's LFO
 *     (The patch's LFO and feedback pages have no key from V0.20.) On an LFO's page ALGORITHM is its wave, the first
 *     right encoder its speed and the second its depth. On the feedback's page the four right encoders are its two
 *     blocks, its level and its time
 *   - the GLO key opens the end of the chain (EOC), what all the voices go through: the delay, then the reverb,
 *     then the DJ filter, then the compressor. SELECT goes from one to the next and the four right encoders are its values (the
 *     reverb's first one is the selected voice's send); OCT- held: they snap. GLO again: back to the patch
 *   - the LFO key held: an encoder is the amount of a cable from the LFO (the open page's, or the last one open).
 *     On the chain's page: to the encoder's value. On an LFO's page: to the speed and the depth of the two other
 *     LFOs. On the feedback's page: to its level
 *   - an FX block is a small reverb of the voice's own in the chain: its mix, decay and tone on the first three right
 *     encoders. The first FX block of a patch has it; a second one lets the sound through. The reverb at the end
 *     of the chain is the shared one, whatever the patches have
 *   - the SEL key, pressed, opens the SEL page and again goes back: the clock's tempo, the global key's ROOT, SCALE and MODE (the key the FREQ's note names are white in), the
 *     version and how much of its time the processor spends on the sound
 * The screen (view.h) shows the selected voice as its chain, each block a picture, and below it what the open page
 * is for. The load is also a thin line at the bottom, red above 80 %.
 * The render runs from RAM (audio.c: no flash cache in its way) and on the FM-1's two cores, a side of the voices on each at the same time (sides_on_two_cores; drone.h's
 * sides): the same samples as one core from the flash. On an FM-1 whose second core does not run right, the first one renders all.
 * The chip and board code is felucca-bsp's (bsp/, MPL-2.0), included unchanged. */
#include <stdint.h>
#include "app_id.h"
/* felucca-bsp's build settings */
#define FELUCCA_CDC 1                           /* the serial port */
#define FELUCCA_OTA 1                           /* the update entry */
#define FELUCCA_ID APP_PACKAGE_ID
#define FELUCCA_USB_MANUFACTURER "KevinSint"
#define FELUCCA_USB_PRODUCT APP_NAME
#define RING_PUBLISH() __asm__ volatile("" ::: "memory")
/* the second core (fm1_cpu1.h), which renders half of the voices: on an FM-1 that cannot run it (some read memory wrong on it), one core again until power-off, no restart */
#define FM1_CPU1 1
#define FM1_CPU1_FALLBACK 1
#define FM1_CPU1_USTACK_BYTES 8192              /* its stack, for a side of the voices (2.1 KB measured, a METAL voice); scripts/compile.sh gives fm1_cpu1.S the same */
#include "fm1_time.h"
#include "fm1_sys.h"
#include "fm1_irq.h"
#include "fm1_guard.h"
#include "fm1_timer.h"
#include "fm1_input.h"
#include "fm1_adc.h"
#include "fm1_audio.h"
#include "fm1_lcd.h"
#include "fm1_flash.h"
#include "fm1_cpu1.h"
#include "libc.c"
#include "usb.c"
#include "ota.c"
#define FONT_RECT(x, y, w, h, colour) fm1_lcd_fill_rect(x, y, w, h, colour)
#include "font.h"
#include "params.h"
#define DRONE_STAGE_NOW() fm1_ticks()           /* the engine times its stages (DRONE_NSTAGE) in the processor's ticks */
#include "drone.h"
#include "audio.h"
#include "panel.h"
#include "store.h"
#include "serial_cmd.h"
#define VIEW_BLIT(x, y, w, h, pixels) fm1_lcd_blit(x, y, w, h, pixels, (w) * (h))
#include "view.h"

enum { BLACK = 0x0000, WHITE = 0xFFFF, GREY = 0x8410, DIM = 0x2104, FAINT = 0x0841, RED = 0xF800, GREEN = 0x07E0, AMBER = 0xFD20 };
#define TICKS_PER_MS (FM1_INPUT_HZ / 1000u)
#define TICKS_PER_USB_POLL (FM1_INPUT_HZ / 2000u)   /* usb_poll wants 2 kHz */
#define HEALTHY_AFTER_MS 2000u

static volatile uint32_t uptime_ms_count;
static uint32_t uptime_ms(void) { return uptime_ms_count; }

void fm1_timer5_irq(void)                       /* the tick, FM1_INPUT_HZ: one column of the key scan each time */
{
    static uint32_t ticks_in_ms, ticks_in_usb_poll;
    fm1_timer5_ack();
    fm1_input_tick();
    if (++ticks_in_ms == TICKS_PER_MS) {
        ticks_in_ms = 0;
        uptime_ms_count++;
    }
    if (++ticks_in_usb_poll == TICKS_PER_USB_POLL) {
        ticks_in_usb_poll = 0;
        usb_poll();
    }
}
extern void isr_timer5(void);

/* ---- the sound ----
 * The audio hardware plays two halves of audio_buffer in turn, and asks for the half it has just left. */
#define AUDIO_HALF_WORDS (DRONE_BLOCK_FRAMES * FM1_AUDIO_CHANNELS)
#define AUDIO_HALF_TICKS (DRONE_BLOCK_FRAMES * FM1_AUDIO_RATE_DEN)     /* the time of one half, in fm1_ticks */
static int32_t audio_buffer[2u * AUDIO_HALF_WORDS] __attribute__((aligned(4)));
static drone_t drone_engine;
static volatile drone_controls_t drone_controls;        /* the main loop writes, the audio interrupt reads */
static volatile uint32_t render_ticks_peak;             /* the longest render since the main loop took it */
static volatile uint32_t stage_ticks_sum[DRONE_NSTAGE]; /* the ticks of each stage of every render since the main loop took them, and the longest, and how many renders */
static volatile uint32_t stage_ticks_peak[DRONE_NSTAGE];
static volatile uint32_t part_ticks_sum[DRONE_NPART];   /* the same for the parts of the BANK and the KICK (DRONE_NPART) */
static volatile uint32_t part_ticks_peak[DRONE_NPART];
static volatile uint32_t stage_calls;
static volatile uint32_t voices_sounding;               /* the voices that ran in the last render */
static volatile uint32_t voices_resting;                /* a bit for each voice on that rested in it: muted, and the BOW does not take it as its SOURCE */
static volatile uint32_t kick_resting;                  /* the kick rested in it: muted, or silent (drone_kick_run) */
static volatile uint32_t ends_resting;                  /* the delay (bit 0) and the reverb (bit 1) rested in it: nothing in, all they hold 0 */
static int audio_start_error;                           /* not 0: the audio did not start (FM1_AUDIO_ERR_*, AUDIO_ERR_ENGINE) */
#define AUDIO_ERR_ENGINE (-100)                         /* the engine in RAM (audio.c) was built with another drone_t or drone_controls_t than this file's: it must not run on them */
extern void isr_alnk0(void);

/* The two sides of a call (drone.h's sides_run), each on a core at the same time: side 1 is the second core's job, side 0 runs here, then this waits for the job. With the
 * second core off (an FM-1 that cannot run it, or held after a failure: fm1_cpu1.h) the two run here, one then the other: the same samples, the time of one core.
 * The frames are DRONE_BLOCK_FRAMES always (audio.h). A job that fails in its side leaves what it had done of it in this call (a click, one time); fm1_cpu1_wait has held
 * the second core by then, for good, and the calls after it run on one core.
 * The first core runs the engine in RAM (audio.c). The second core runs this file's copy of it, in the flash (side_one), as felucca-bsp's jobs do: the two cores must not run
 * the same code in RAM at the same time. Measured on Kevin's FM-1 (2026-12-17) with four METAL voices, a METAL on each core in the same loop in RAM: a fault of one core
 * or the other in 6 to 15 s, four times of four (a wrong instruction: no cause in the code, and the same code is clean on two threads of a computer); with the second
 * core's copy in the flash, none in the 10 minutes of the same test, and the same load (Kevin's patch 47 %) */
typedef struct { drone_t *engine; const drone_controls_t *controls; } side_job_t;
static side_job_t side_job;                     /* the job's values: not on this interrupt's stack, the second core reads them */
static volatile uint32_t side_jobs_failed;      /* the jobs that did not come back done */
static void side_one(uint32_t job)              /* the second core's job: side 1 of the call, from the flash */
{
    const side_job_t *in = (const side_job_t *)(uintptr_t)job;
    drone_play_side(in->engine, in->controls, 1u, DRONE_BLOCK_FRAMES);
}
static void sides_on_two_cores(drone_t *d, const drone_controls_t *c, uint32_t frames)
{
    int handed;
    (void)frames;
    side_job.engine = d;
    side_job.controls = c;
    handed = fm1_cpu1_run(side_one, (uint32_t)(uintptr_t)&side_job);
    FL_FAR(audio_side)(d, c, 0u);
    if (!handed)
        FL_FAR(audio_side)(d, c, 1u);
    else if (fm1_cpu1_wait())
        side_jobs_failed++;
}

void fm1_alnk0_irq(void)
{
    uint8_t pending = fm1_audio_pending();
    fm1_audio_ack_aux(pending);
    if (pending & FM1_AUDIO_HALF) {
        uint32_t started = fm1_ticks(), took, stage;
        static drone_controls_t controls_now;   /* not on the interrupt's stack: 8.8 KB. This interrupt does not come inside itself */
        controls_now = drone_controls;
        /* the engine in RAM (audio.c); the flash to RAM is out of a call's range: through a pointer */
        FL_FAR(audio_render)(&drone_engine, &controls_now, audio_buffer + fm1_audio_free_half() * AUDIO_HALF_WORDS);
        fm1_audio_ack_half();
        voices_sounding = drone_voices_sounding(&drone_engine);
        voices_resting = drone_voices_resting(&drone_engine, &controls_now);
        kick_resting = (uint32_t)drone_kick_resting(&drone_engine);
        ends_resting = drone_ends_resting(&drone_engine);
        took = fm1_ticks() - started;           /* with the key scan's interrupts in it: the time really gone */
        if (took > render_ticks_peak)
            render_ticks_peak = took;
        for (stage = 0; stage < DRONE_NSTAGE; stage++) {        /* sums and compares only: the divisions are the main loop's */
            stage_ticks_sum[stage] += drone_engine.stage_ticks[stage];
            if (drone_engine.stage_ticks[stage] > stage_ticks_peak[stage])
                stage_ticks_peak[stage] = drone_engine.stage_ticks[stage];
        }
        for (stage = 0; stage < DRONE_NPART; stage++) {         /* the parts: the same, and the same count of calls */
            part_ticks_sum[stage] += drone_engine.part_ticks[stage];
            if (drone_engine.part_ticks[stage] > part_ticks_peak[stage])
                part_ticks_peak[stage] = drone_engine.part_ticks[stage];
        }
        stage_calls++;
    }
}

/* ---- the boot guard ----
 * In RAM that a reset keeps. volatile: without it the compiler takes the record as zero at start and drops the
 * compare with the magic (felucca-bsp#17), and what the firmware before left in RAM passes for a record. */
#define BOOT_RECORD_MAGIC 0x44523147u
static volatile struct { uint32_t magic, start_pending, failed_starts; } boot_record __attribute__((section(".noinit")));

static void boot_guard_check(void)              /* at the very start, before anything can fail */
{
    if (boot_record.magic != BOOT_RECORD_MAGIC || boot_record.start_pending > 1u || boot_record.failed_starts > 1u) {
        boot_record.magic = BOOT_RECORD_MAGIC;
        boot_record.start_pending = 0;
        boot_record.failed_starts = 0;
    }
    if (boot_record.start_pending)              /* the start before this one did not reach the healthy point */
        boot_record.failed_starts++;
    boot_record.start_pending = 1;
    if (boot_record.failed_starts >= 2u) {
        boot_record.start_pending = 0;
        boot_record.failed_starts = 0;
        fm1_enter_uboot();
    }
}

static void boot_guard_pass(void)               /* this start is good, or the reset that follows is wanted */
{
    boot_record.start_pending = 0;
    boot_record.failed_starts = 0;
}

/* ---- the screen and the controls ---- */
#define PROGRESS_Y 216u
#define PROGRESS_H 24u
#define NBUTTON 14u
#define NNOTE 27u

static play_voice_t play_voice[DRONE_VOICES];   /* what each voice is played with: its style, its frequency, its knobs */
static mixer_channel_t mixer_channels[DRONE_VOICES];    /* and its channel in the mixer */
static uint8_t mixer_duck[DRONE_VOICES];        /* and its DUCK, 0 OFF at a start: how far a hit of the kick pulls it down (mixer_apply); the kick's channel has none */
/* and each style's memory of OP1 to OP4, a voice's (OP5 is the BOW: none): the values a style keeps while the voice has another (play_style_set). All zeros at a start: no style has values of its own yet, and a first turn to one keeps the values in hand. SAVE keeps them */
static style_memory_t style_memory[DRONE_STRING_VOICE][STYLE_NSTYLE];
static uint32_t mixer_selected;                 /* the channel selected on the mixer's page: 0 none, 1 .. the voices', MIXER_KICK + 1 the kick's */
static uint8_t mixer_pick = MIXER_PICK_START;   /* the strips the four knobs hold with no channel open (mixer.h): at a start OP1, OP2, OP3 and the kick; SAVE keeps it (store_pick_save) */
static uint8_t mixer_picking;                   /* OCT+ is held on the mixer's page with no channel and an OP key was pressed in this hold: the next one adds (panel_mix_pick) */
static uint8_t level_encoder[DRONE_VOICES];     /* the encoder that turned each voice's level last, 1 + its number; 0: none since the start. Its click is the lock's rest (panel_level_locked) */
static uint32_t mixer_muted = MIXER_MUTED_FRESH;        /* bit n: voice n's channel is muted, bit MIXER_KICK the kick's. SAVE keeps it, and a start takes it as saved (mixer_muted_at_start); with nothing saved, voice 1 heard */
static mixer_channel_t kick_channel;            /* the kick's channel in the mixer, its sixth strip (MIXER_KICK); its knobs, its sequencer and their amounts are drone_controls.kick's */
static uint8_t transport_stopped;               /* PLAY/STOP: not 0 is STOP. A start always plays, and SAVE does not keep it. The mutes are not its: they stay as they were */
static uint32_t enc_turned_ms[FM1_NENC];        /* when each encoder gave its last click: a fast turn moves a value further */
static uint32_t loop_ms;                        /* the time of this turn of the main loop */
/* a press of PLAY/STOP, of the button or of the serial port's P: it turns the switch over, and the engine does the rest from drone_controls.stopped
 * (STOP cuts the sound and stops all; PLAY starts all again from the first beat) */
static void transport_press(void)
{
    transport_stopped = (uint8_t)!transport_stopped;
    drone_controls.stopped = transport_stopped;
}

/* a knob's clicks as the steps its value moves, the value's smallest ones (panel_knob_steps): 1 a click notch by
 * notch, further when it is turned fast; `per_click`: the value's own click */
static int32_t enc_steps(uint32_t encoder, int32_t clicks, uint32_t per_click)
{
    return panel_knob_steps(per_click, clicks, loop_ms, &enc_turned_ms[encoder]);
}
/* the time since encoder `encoder`'s last click, for the lock of a voice's level on 0 dB (panel_level_locked): a rest when there has been none since the start. Read before enc_steps,
 * which sets the click that is being made now */
static uint32_t enc_rest_ms(uint32_t encoder)
{
    return enc_turned_ms[encoder] ? loop_ms - enc_turned_ms[encoder] : PANEL_DJ_REST_MS;
}
/* a level of a channel (`strip`: a voice, or MIXER_KICK) after the clicks of encoder `i` (the play page's GAIN, the mixer's LEVEL): its knob's steps, or with `snap` its places; a voice's goes
 * by panel_level_turned, locked on 0 dB going up. enc_steps runs on every click, locked or not: it is what starts the wait again */
static uint32_t level_turned(uint32_t strip, uint32_t i, uint32_t level, int32_t clicks, int snap)
{
    uint32_t rest = enc_rest_ms(i);
    int32_t steps = snap ? clicks : enc_steps(i, clicks, mixer_spec[MIXER_LEVEL].per_click);
    if (strip < DRONE_VOICES)
        level_encoder[strip] = (uint8_t)(i + 1u);
    return panel_level_turned(strip, level, steps, snap, rest);
}
/* a value after its knob's clicks: the one way every knob turns. By its steps (enc_steps); with OCT- held (`snap`),
 * each click to the next of the value's places: its bottom, its middle, its value at power-on, its top */
static uint8_t knob_turned(uint32_t encoder, const param_spec_t *spec, uint32_t value, int32_t clicks, int snap)
{
    param_spec_t by_one = panel_fine(spec);
    return (uint8_t)(snap ? param_snapped(spec, (int32_t)value, clicks)
                          : param_turned(&by_one, (int32_t)value, enc_steps(encoder, clicks, spec->per_click)));
}
/* the same on a patch's page, where a value of one step a click (a choice, a count, a pitch in semitones) takes its
 * clicks as they are */
static uint8_t value_turned(uint32_t encoder, const param_spec_t *spec, uint32_t value, int32_t clicks, int snap)
{
    return spec->per_click > 1u || snap ? knob_turned(encoder, spec, value, clicks, snap) : (uint8_t)param_turned(spec, (int32_t)value, clicks);
}
/* a cable's amount after its knob's clicks, as any knob's: its own click is 5; with `snap`, to the next of -100, -50,
 * 0, 50, 100 */
static int8_t amount_turned(uint32_t encoder, int32_t amount, int32_t clicks, int snap)
{
    return (int8_t)panel_amount_turned(amount, snap ? clicks : enc_steps(encoder, clicks, PANEL_AMOUNT_STEP), snap);
}
_Static_assert(VIEW_ENCODERS == FM1_NENC, "the screen knows each encoder");
static uint32_t selected_voice;                 /* the encoders are this voice's parameters */
static uint8_t patch_place[DRONE_VOICES];       /* where the cursor is in each patch's chain */
static uint8_t patch_lfo;                       /* the LFO the cables turned are of: the one whose page was open last */
#define PICTURE_EVERY_MS 100u
static uint32_t bank_lfo;                       /* the bank's LFO on its page, and the one the LFO key's amounts are of on the play page */
static uint32_t bank_source;                    /* the LFO key held on the bank's page: the LFO whose amounts the knobs are */
static uint8_t amount_touched = PANEL_ENC_VALUES;       /* the encoder turned last for an amount, with the LFO key held */
static uint32_t lfo_chosen_at;                  /* ms: SELECT's last click with the LFO key held (panel_lfo_preview); 0: none since the key went down */
static drone_bank_view_t bank_now, bank_shown;  /* the bank as the engine gave it last: the key lights follow it, the screen
                                                 * takes it ten times a second */
static uint32_t bank_shown_at;                  /* ms */
static uint32_t env_shown;                      /* the envelope on the ENV page, and the one the ENV key's cables are of on the play page, the kick's and the sequencer's */
static uint32_t env_source;                     /* the ENV key held on the bank's page, the ENV page and the SEL page: the envelope whose cables the knobs are */
static drone_env_view_t env_now, env_seen;      /* the envelopes as the engine gave them last, and as the screen takes them, ten times a second with the bank */
static uint8_t dj_knob[DRONE_DJ_NKNOB];         /* the DJ filter's knobs (drone_dj_knob_spec); drone_dj_of_knobs puts them into the engine's controls */
static uint32_t dj_turned_ms;                   /* FILTER's last click; 0: none since the start. It leaves its middle after a rest */
/* FILTER's time since its last click, for panel_dj_filter_turned and the padlock: a rest when there has been none since the start */
static uint32_t dj_rest_ms(uint32_t now_ms)
{
    return dj_turned_ms ? now_ms - dj_turned_ms : PANEL_DJ_REST_MS;
}
static uint8_t seq_value[KICKSEQ_NVALUE];       /* the SEQ page: the kick's sequencer's values as the engine gave them last, with the bank's LFOs, */
static uint32_t seq_count;                      /* and the step it was in */
static drone_seqs_view_t seqs_now, seqs_seen;   /* SEQ 1 .. 12 the same way: as the engine gave them last, and as the screen takes them, ten times a second with the bank */
static uint32_t held_at;                        /* ms: the engine's out_held seen last; 0: not since the start */
#define MIX_LIGHT_MS 300u                       /* the end of the chain's LIM light stays on this long after it */
static uint32_t band_turned_at;                 /* ms: a band knob's last click (panel_band_graph); 0: none since the start */
_Static_assert(PANEL_ENC_VALUES + 4u <= FM1_NENC && 0u < PANEL_ENC_KIND && PANEL_ENC_KIND < PANEL_ENC_VALUES,
               "a patch's page fits the encoders");
static panel_t panel = { .page = PANEL_PLAY, .before_bank = PANEL_PLAY, .before_sel = PANEL_PLAY };     /* the open page, and the choice of a block while OCT- is down */
static uint8_t touched[PANEL_NPAGE] = { [PANEL_VOICE] = PANEL_ENC_VALUES + 1u, [PANEL_DUCK] = PANEL_ENC_VALUES, [PANEL_DELAY] = PANEL_ENC_VALUES + 3u, [PANEL_FILTER] = PANEL_ENC_VALUES, [PANEL_PLAY] = PANEL_ENC_VALUES,
                                        [PANEL_NOISE] = PANEL_ENC_VALUES + 3u, [PANEL_CHOP] = PANEL_ENC_VALUES + 3u, [PANEL_RING] = PANEL_ENC_VALUES + 3u,
                                        [PANEL_BANK] = DRONE_BANK_RATE, [PANEL_SEL] = PANEL_ENC_VALUES, [PANEL_KICK] = PANEL_ENC_VALUES,
                                        [PANEL_SEQ] = PANEL_ENC_VALUES, [PANEL_ENV] = DRONE_ENV_ATTACK };     /* the encoder turned last on each page; the bank's and the ENV page's: its value */
static uint32_t load_percent;                   /* the processor's time on the sound; 100: it breaks up */
static uint32_t stage_mean_tenths[DRONE_NSTAGE];        /* each stage's mean and longest time in the last quarter second, in tenths of a percent of a half's time */
static uint32_t stage_peak_tenths[DRONE_NSTAGE];
static uint32_t part_mean_tenths[DRONE_NPART];          /* and each part's */
static uint32_t part_peak_tenths[DRONE_NPART];
/* the stages' ticks of the last quarter second into tenths of a percent of a half's time: a mean (the sum over the renders, 32-bit: it divides first, then scales)
 * and a peak. The interrupt is off while they are copied and cleared, so that the sums, the peaks and the count belong together */
static void stage_take(void)
{
    uint32_t sum[DRONE_NSTAGE], peak[DRONE_NSTAGE], part_sum[DRONE_NPART], part_peak[DRONE_NPART], calls, stage;
    fm1_irq_off();
    calls = stage_calls;
    stage_calls = 0;
    for (stage = 0; stage < DRONE_NSTAGE; stage++) {
        sum[stage] = stage_ticks_sum[stage];
        peak[stage] = stage_ticks_peak[stage];
        stage_ticks_sum[stage] = stage_ticks_peak[stage] = 0;
    }
    for (stage = 0; stage < DRONE_NPART; stage++) {
        part_sum[stage] = part_ticks_sum[stage];
        part_peak[stage] = part_ticks_peak[stage];
        part_ticks_sum[stage] = part_ticks_peak[stage] = 0;
    }
    fm1_irq_on();
    for (stage = 0; stage < DRONE_NSTAGE; stage++) {
        stage_mean_tenths[stage] = calls ? (sum[stage] / calls * 1000u + AUDIO_HALF_TICKS / 2u) / AUDIO_HALF_TICKS : 0;
        stage_peak_tenths[stage] = (peak[stage] * 1000u + AUDIO_HALF_TICKS / 2u) / AUDIO_HALF_TICKS;
    }
    for (stage = 0; stage < DRONE_NPART; stage++) {
        part_mean_tenths[stage] = calls ? (part_sum[stage] / calls * 1000u + AUDIO_HALF_TICKS / 2u) / AUDIO_HALF_TICKS : 0;
        part_peak_tenths[stage] = (part_peak[stage] * 1000u + AUDIO_HALF_TICKS / 2u) / AUDIO_HALF_TICKS;
    }
}
enum { BTN_SEL = PANEL_BTN_SEL, BTN_LFO = PANEL_BTN_LFO, BTN_FX = PANEL_BTN_FX, BTN_GLO = PANEL_BTN_GLO, BTN_EDIT = PANEL_BTN_EDIT,
       BTN_HOME = PANEL_BTN_HOME, BTN_SAVE = PANEL_BTN_SAVE, BTN_SEQ = PANEL_BTN_SEQ, BTN_PLAY = PANEL_BTN_PLAY };   /* panel.h has where they come from */
_Static_assert(FM1_BTN_OCT_DOWN == PANEL_BTN_OCT_DOWN && FM1_BTN_OCT_UP == PANEL_BTN_OCT_UP, "the octave buttons as felucca-bsp numbers them");
#define ENC_SELECT 0u                           /* the SELECT encoder */
_Static_assert(DRONE_VOICES <= 9, "OP and one digit");

static struct { uint32_t buttons, keys_on; } lit;       /* the LEDs as they are */

/* a patch's chain and LFO pages: the cursor, the choice of a block, the encoders of the place under the cursor or
 * of the open LFO, and the cables. The audio interrupt reads the chain while this writes it; a chain read half
 * written sounds wrong for one block of sound at most, as the engine takes any values */
static void patch_controls(volatile drone_voice_controls_t *voice, uint8_t *place_of_voice, int snap, int lfo_down, int32_t octaves,
                           view_model_t *model)
{
    const int shift = 0;                        /* the second set these pages had with OCT- held: no key gives it now */
    drone_block_controls_t chain[DRONE_SLOTS];
    uint32_t i, count, at, place = *place_of_voice, type, chosen;
    int32_t select = fm1_enc_take(ENC_SELECT), moves = fm1_enc_take(PANEL_ENC_MOVE);
    for (i = 0; i < DRONE_SLOTS; i++)
        chain[i] = voice->block[i];
    count = panel_patch_count(chain);
    place = place < panel_patch_places(count) ? place : panel_patch_places(count) - 1u;
    at = panel_patch_at(count, place);
    type = at == PANEL_AT_BLOCK ? chain[place].type : DRONE_BLOCK_NONE;

    /* the choice of a block starts with the first click of SELECT while shift is down, and ends when shift is let go */
    chosen = panel_choice(&panel, shift && at != PANEL_AT_OUT && (panel.choosing || select), shift ? select : 0,
                          &drone_block_type_spec, type);
    if (chosen != type)
        panel_patch_put(chain, place, chosen);
    else if (shift)
        place = panel_patch_move(chain, place, moves);
    else
        place = (uint32_t)param_turned(&(param_spec_t){ (uint8_t)(panel_patch_places(count) - 1u), 1, 0 }, (int32_t)place, select);
    count = panel_patch_count(chain);
    place = place < panel_patch_places(count) ? place : panel_patch_places(count) - 1u;
    at = panel_patch_at(count, place);
    type = at == PANEL_AT_BLOCK ? chain[place].type : DRONE_BLOCK_NONE;

    if (octaves && type == DRONE_BLOCK_VCO) {   /* the octave button: this oscillator's pitch */
        int32_t pitch = chain[place].param[DRONE_VCO_PITCH] + 12 * octaves;
        if (pitch >= 0 && pitch <= drone_block_spec[DRONE_BLOCK_VCO][DRONE_VCO_PITCH].top)
            chain[place].param[DRONE_VCO_PITCH] = (uint8_t)pitch;
    }
    for (i = PANEL_ENC_KIND; i < FM1_NENC; i++) {      /* all but SELECT; PRESETS is taken above, so it has no clicks here */
        int32_t clicks = fm1_enc_take(i), value = panel_patch_value(at, type, i, shift), cable = panel_patch_cable(at, type, i);
        int32_t lfo_param = panel_patch_lfo_param(i);
        const param_spec_t *spec = panel_patch_spec(at, type, i, shift);
        volatile uint8_t *const of_out[PANEL_OUT_NVALUE] = { &voice->param[DRONE_LEVEL], &voice->param[DRONE_FADE], &voice->send };
        volatile uint8_t *turned;
        if (!clicks)
            continue;
        if (panel.page == PANEL_FEEDBACK) {     /* the feedback cable's values; with the LFO key, the cable to its level */
            int32_t fb_param = panel_fb_param(i);
            if (lfo_down && fb_param == DRONE_FB_LEVEL) {
                voice->fb_amount[patch_lfo] = amount_turned(i, voice->fb_amount[patch_lfo], clicks, snap);
            } else if (!lfo_down && fb_param >= 0) {
                voice->fb[fb_param] = value_turned(i, &drone_fb_spec[fb_param], voice->fb[fb_param], clicks, snap);
                touched[panel.page] = (uint8_t)i;
            }
            continue;
        }
        if (panel.page != PANEL_VOICE) {        /* an LFO's page: its wave, speed and depth; with the LFO key, its cables to the other LFOs */
            uint32_t to, what;
            if (lfo_down && panel_lfo_cable(i, patch_lfo, &to, &what)) {
                voice->lfo_amount[to][what][patch_lfo] = amount_turned(i, voice->lfo_amount[to][what][patch_lfo], clicks, snap);
            } else if (!lfo_down && lfo_param >= 0) {
                voice->lfo[patch_lfo][lfo_param] = value_turned(i, &drone_lfo_spec[lfo_param], voice->lfo[patch_lfo][lfo_param], clicks, snap);
                touched[panel.page] = (uint8_t)i;
            }
            continue;
        }
        if (lfo_down) {                         /* the chain's page: the cable from the LFO to this encoder's value */
            volatile int8_t *amount = at == PANEL_AT_OUT ? &voice->out_amount[cable < 0 ? 0 : cable][patch_lfo]
                                                         : (volatile int8_t *)&chain[place % DRONE_SLOTS].amount[cable < 0 ? 0 : cable][patch_lfo];
            if (cable >= 0)
                *amount = amount_turned(i, *amount, clicks, snap);
            continue;
        }
        if (!spec)
            continue;
        turned = i == PANEL_ENC_KIND ? &chain[place % DRONE_SLOTS].kind : at == PANEL_AT_OUT ? of_out[value]
               : &chain[place % DRONE_SLOTS].param[value];
        *turned = value_turned(i, spec, *turned, clicks, snap);
        /* the screen has the fine tuning in the row below the pitch */
        touched[PANEL_VOICE] = (uint8_t)(type == DRONE_BLOCK_VCO && value == DRONE_VCO_FINE ? PANEL_ENC_VALUES + 1u : i);
    }
    for (i = 0; i < DRONE_SLOTS; i++)
        voice->block[i] = chain[i];
    *place_of_voice = (uint8_t)place;
    model->place = (uint8_t)place;
    model->choice = panel.choice;
}

/* a voice's style, frequency and knobs, and its channel of the mixer with its mute, into the engine's controls, and on a designed style its design's moves after them (design.h: the GAIN is the
 * mixer's first); the voice is on (the engine rests a muted one that no BOW hears as its SOURCE). A designed voice with a cable on a knob goes with its knobs, which the engine moves each
 * call, and its controls before its design (`play_unmoved`), from which it applies again the values they reach (style.h's play_voice_controls). They go in with the interrupts off (once
 * the start has them on): a call that took some and not the others would apply a value again from another patch's bytes */
static uint8_t interrupts_on;                   /* the start has turned the interrupts on (fm1_irq_enable_all): play_apply must not turn them on before */
static drone_voice_controls_t play_unmoved[DRONE_VOICES];       /* each voice's controls before its design, which the engine reads through drone_controls.knobs (drone_knobs_t) */
static void play_apply(uint32_t v)
{
    drone_voice_controls_t patch, unmoved;
    drone_knobs_t knobs;
    play_voice_controls(&play_voice[v], &mixer_channels[v], mixer_duck[v], (int)(mixer_muted >> v & 1u), &patch, &unmoved, &knobs);
    if (knobs.design)                           /* where the engine finds them */
        knobs.unmoved = &play_unmoved[v];
    if (interrupts_on)
        fm1_irq_off();
    if (knobs.design)
        play_unmoved[v] = unmoved;
    drone_controls.voice[v] = patch;
    drone_controls.knobs[v] = knobs;
    if (interrupts_on)
        fm1_irq_on();
}

/* the kick's channel and its mute into the engine's controls */
static void kick_apply(void)
{
    mixer_apply_kick(&kick_channel, (int)(mixer_muted >> MIXER_KICK & 1u), &drone_controls.kick);
}

/* the mutes of the voices and of the kick set to `muted` (bit n: voice n, MIXER_KICK the kick), each change into the engine */
static void mutes_set(uint32_t muted)
{
    uint32_t v;
    for (v = 0; v < DRONE_VOICES; v++)
        if ((muted ^ mixer_muted) >> v & 1u) {
            mixer_muted ^= 1u << v;
            play_apply(v);
        }
    if ((muted ^ mixer_muted) & MIXER_KICK_MUTED) {
        mixer_muted ^= MIXER_KICK_MUTED;
        kick_apply();
    }
}

/* a strip of the mixer (panel_mixer_value): a voice's channel, or the kick's; and the same into the engine */
static mixer_channel_t *strip_channel(uint32_t strip)
{
    return strip == MIXER_KICK ? &kick_channel : &mixer_channels[strip % DRONE_VOICES];
}
static void strip_apply(uint32_t strip)
{
    if (strip == MIXER_KICK)
        kick_apply();
    else
        play_apply(strip % DRONE_VOICES);
}

/* a voice's frequency after the clicks of the encoder that holds it (KNOB1 in the play page's second layer; SELECT
 * held it until V0.35; a design's FREQ knob): slow is fine, fast goes far; with OCT- held (`snap`) it goes by notes, with OCT+ held by octaves; on a designed voice within the design's
 * range (panel_freq_turned_within) */
static uint32_t freq_turned(uint32_t freq, uint32_t encoder, int snap, int oct_up, const design_t *design)
{
    int32_t freq_clicks = fm1_enc_take(encoder), steps = panel_freq_steps(freq_clicks, loop_ms, &enc_turned_ms[encoder]);
    uint32_t how = oct_up ? PANEL_FREQ_OCTAVES : snap ? PANEL_FREQ_NOTES : PANEL_FREQ_FREE, low, high;
    if (!design)                                /* a voice with no design: as ever */
        return panel_freq_turned(freq, freq_clicks, steps, how);
    panel_freq_range(design, &low, &high);      /* a design's FREQ knob: within its range, as Macro Craft's (Kevin's D19) */
    return panel_freq_turned_within(freq, low, high, freq_clicks, steps, how);
}

/* a value of the voice's own whatever the style, after the clicks of the encoder `i` that holds it (`knob`, panel_voice_knob's): a value of its howl (PITCH turned as the voice's FREQ is, over
 * its whole 6145 places of 1/128 semitone: fast up to 2 a click, OCT- held whole semitones, OCT+ held octaves; the others as knobs), its VCA's level, or one of its feedback cable's knobs (Kevin,
 * 2026-12-21, GLASS's): TIME as FREQ turns, 1/16 frame a click slow, more fast, OCT- held a whole frame a click (panel_fb_time_turned); FILTER a list, a stop a click (panel_fb_filter_turned);
 * CUTOFF and RESONANCE as the howl's; POLARITY a switch (panel_fb_polarity_turned). 1: it held one of them (and turned it); 0: none of them */
static int play_own_turned(play_voice_t *play, uint32_t i, int32_t knob, int32_t clicks, int snap, int oct_up)
{
    int32_t howl = panel_play_howl(knob), fb = panel_play_fb(knob);
    if (howl == DRONE_HOWL_PITCH)
        play_howl_pitch_set(play, panel_pitch_turned(play_howl_pitch(play), DRONE_HOWL_PITCH_TOP, clicks, panel_freq_steps(clicks, loop_ms, &enc_turned_ms[i]),
                                                     oct_up ? PANEL_FREQ_OCTAVES : snap ? PANEL_FREQ_NOTES : PANEL_FREQ_FREE));
    else if (howl >= 0)
        play->howl[howl] = value_turned(i, &drone_howl_spec[howl], play->howl[howl], clicks, snap);
    else if (knob == PANEL_PLAY_VCA)
        play->vca_less = (uint8_t)(DRONE_VCA_TOP - value_turned(i, &drone_vca_spec, play_vca(play), clicks, snap));
    else if (fb == DRONE_FB_KNOB_TIME)
        play->fb_time = (uint16_t)panel_fb_time_turned(play->fb_time, clicks, panel_freq_steps(clicks, loop_ms, &enc_turned_ms[i]), snap);
    else if (fb == DRONE_FB_KNOB_CUTOFF)
        play->fb_cutoff = value_turned(i, &drone_fb_knob_spec[DRONE_FB_KNOB_CUTOFF], play->fb_cutoff, clicks, snap);
    else if (fb == DRONE_FB_KNOB_RESONANCE)
        play->fb_resonance = value_turned(i, &drone_fb_knob_spec[DRONE_FB_KNOB_RESONANCE], play->fb_resonance, clicks, snap);
    else if (fb == DRONE_FB_KNOB_POLARITY)
        play->fb_polarity = (uint8_t)panel_fb_polarity_turned(play->fb_polarity, clicks);
    else if (fb == DRONE_FB_KNOB_FILTER)
        play->fb_filter = (uint8_t)panel_fb_filter_turned(play->fb_filter, clicks);
    else
        return 0;
    return 1;
}
/* encoder `i`'s clicks on what it holds (`knob`, panel_voice_knob's; not the FREQ) for voice `v` (play_controls): the value it holds, and it is the one turned last */
static void play_knob_turned(uint32_t v, uint32_t i, int32_t knob, int32_t clicks, int snap, int oct_up)
{
    play_voice_t *play = &play_voice[v];
    uint32_t zones;
    touched[PANEL_PLAY] = (uint8_t)i;
    if (knob == PANEL_PLAY_BOW_SOURCE) {        /* a choice of a voice: one stop a click, and OCT- does not snap it */
        play->bow_source = (uint8_t)panel_bow_source_turned(v, play->bow_source, clicks);
        return;
    }
    if (panel_play_design(knob) >= 0) {         /* a designed knob: the voice's place, turned as a 0 .. 127 knob */
        uint8_t *place = &play->design_place[panel_play_design(knob)];
        *place = design_is_switch(style_design(style_now(play)), (uint32_t)panel_play_design(knob))
                     ? panel_switch_turned(style_design(style_now(play)), (uint32_t)panel_play_design(knob), *place, clicks) : value_turned(i, &panel_design_spec, *place, clicks, snap);
        return;
    }
    if (play_own_turned(play, i, knob, clicks, snap, oct_up))  /* its howl, its VCA, its feedback cable's knobs: the voice's, whatever the style */
        return;
    if (knob == PANEL_PLAY_GAIN) {              /* the voice's level: its channel's in the mixer, the same value */
        uint8_t *level = &mixer_channels[v].value[MIXER_LEVEL];
        *level = (uint8_t)level_turned(v, i, *level, clicks, snap);
        return;
    }
    if (knob == PLAY_STYLE) {                   /* a choice among the nine styles that are not BOW: one stop a click, and OCT- does not snap it (a snap could land on BOW) */
        play_style_set(play, &mixer_channels[v].value[MIXER_LEVEL], v < DRONE_STRING_VOICE ? style_memory[v] : 0, style_turned(play->knob[PLAY_STYLE], clicks));
        return;
    }
    zones = style_knob_zones(style_now(play), (uint32_t)knob);
    play->knob[knob] = zones ? (uint8_t)panel_zone_turned(play->knob[knob], clicks, zones)       /* a list: a choice a click, at any speed, OCT- or not */
                             : value_turned(i, &play_knob_spec[knob], play->knob[knob], clicks, snap);
    if (knob == PLAY_HP)                        /* HP and LP stop where they touch */
        play->knob[PLAY_HP] = (uint8_t)panel_band_hp(play->knob[PLAY_HP], play->knob[PLAY_LP]);
    if (knob == PLAY_LP)
        play->knob[PLAY_LP] = (uint8_t)panel_band_lp(play->knob[PLAY_LP], play->knob[PLAY_HP]);
    if (knob >= PLAY_HP && knob <= PLAY_LP)
        band_turned_at = loop_ms ? loop_ms : 1u;
}
/* the play page: the right encoders are the voice's knobs: TONE, SPEED, GRIT (KNOB4 holds nothing); ALGORITHM is, in every layer, its STYLE on OP1 to OP4, one of nine (no BOW), a
 * style a click, and OCT- does not snap it; each style keeps its knobs, its GAIN and the LFO amounts onto them, and gives them back when the knob comes to it again (play_style_set); on OP5, the BOW, its SOURCE: SELF or one of OP1 to OP4, a click a stop (panel_bow_source_turned), with no snap. In the second layer (`layer`), KNOB1 is its frequency (OCT- held: by notes; OCT+ held: by octaves);
 * KNOB2 holds a BOW's RING and KNOB4 its BOUNCE, nothing on another style. A BOW's third holds its BRIGHT on KNOB3. A BOW has a fourth layer: KNOB1 is its STRUCTURE, KNOB2 its FEEDBACK (how much of its SOURCE comes back: SELF goes into the bow's speed, another voice pushes the string); and a fifth,
 * the loop: KNOB1 to KNOB4 its COMB, COMB FREQ, CUTOFF and RESONANCE. A RUNGLER, METAL or FORMULA has a fourth: KNOB1 to KNOB4 its engine's four (SOURCE1 to SOURCE4); a FORMULA's four are lists of 16 choices, a choice a click.
 * A voice with no design, but a REED or a GLASS, has its howl on the two keys after its own (panel_play_loop_layer): MIX, PITCH (turned as FREQ is: 1/128 semitone a click, fast up to 2; OCT- held: whole semitones; OCT+ held: octaves), FEEDBACK, DETUNE, then CUTOFF, RESONANCE, FOLD;
 * a GLASS has its feedback cable's knobs on the third and the fourth: TIME, FILTER, CUTOFF, RESONANCE, then POLARITY (play_own_turned);
 * every voice the eighth KNOB3 its GAIN (its level, the mixer's); the ninth its band: HP, POSITION, LP on KNOB1, KNOB2, KNOB4; the tenth KNOB4 its VCA. OCT- held (`snap`): a knob snaps.
 * A voice of a designed style has its design's keys and knobs instead (its loop is its design's), and the same three fixed keys (panel_voice_knob): a designed knob turns its place 0 .. 127 as a knob does, its design's FREQ knob the voice's FREQ as KNOB1 of the second layer does.
 * SELECT has been taken before this (controls_show: it chooses the voice here). HP and LP stop where they touch; POSITION moves a band-pass alone (panel_band_position) */
static void play_controls(uint32_t v, int layer, int snap, int oct_up)
{
    play_voice_t *play = &play_voice[v];
    uint32_t i, freq = play->freq;
    int changed = 0;
    for (i = PANEL_ENC_KIND; i < FM1_NENC; i++) {       /* from ALGORITHM on. PRESETS too: it has no knob, its clicks are dropped */
        int32_t knob = panel_voice_knob(i, layer, panel_play_kind(style_now(play)), style_design(style_now(play))), clicks;
        if (knob == PANEL_PLAY_FREQ) {
            uint32_t to = freq_turned(freq, i, snap, oct_up, style_design(style_now(play)));
            if (to != freq)
                touched[PANEL_PLAY] = (uint8_t)i;
            freq = to;
            continue;
        }
        clicks = fm1_enc_take(i);
        if (!clicks || knob < 0)
            continue;
        play_knob_turned(v, i, knob, clicks, snap, oct_up);
        changed = 1;
    }
    /* POSITION moves a band-pass alone, and no cut to its end: in its middle with no band-pass */
    play->knob[PLAY_POS] = (uint8_t)panel_band_position(play->knob[PLAY_POS], play->knob[PLAY_HP], play->knob[PLAY_LP]);
    changed |= freq != play->freq;
    play->freq = (uint16_t)freq;
    if (changed)
        play_apply(v);
}

/* a knob's cable of `from` (knob.h) after the clicks of encoder `i`, turned as any amount (1 a click notch by notch, further fast; OCT- held: to the next of -100, -50, 0, 50, 100).
 * A new source on a knob that has its three cables is refused: nothing changes, and the value line says so (view.h, KNOB_FULL_TEXT). The encoder is the one turned last either way.
 * 1: a cable changed */
static int cable_turned(uint32_t i, knob_mod_t mod[KNOB_MODS], uint32_t from, int32_t clicks, int snap)
{
    int32_t was = knob_mod_amount(mod, from), now = amount_turned(i, was, clicks, snap);
    amount_touched = (uint8_t)i;
    return now != was && knob_mod_set(mod, from, now);
}
/* the same on a knob of the engine's controls, which the audio interrupt reads while this writes them (panel.h's panel_cable_set) */
static void controls_cable_turned(uint32_t i, volatile knob_mod_t mod[KNOB_MODS], uint32_t from, int32_t clicks, int snap)
{
    amount_touched = (uint8_t)i;
    if (!panel_cable_set(mod, from, amount_turned(i, panel_cable_amount(mod, from), clicks, snap)))
        return;                                 /* refused: a fourth source on a full knob, which the value line says */
}

/* SELECT's clicks with the LFO key held: they choose an LFO, and the top line shows its wave for a second */
static int32_t lfo_select_take(void)
{
    int32_t clicks = fm1_enc_take(ENC_SELECT);
    if (clicks)
        lfo_chosen_at = loop_ms ? loop_ms : 1u;
    return clicks;
}

/* the cables of the play page's encoder `i` in a layer of a voice: what it holds takes a source (panel_voice_banked: TONE, SPEED, GRIT, the STYLE on ALGORITHM but on a BOW, the FREQ on PRESETS
 * and in the second layer, the GAIN, the band, a BOW's and a source's own, a designed knob), or the VCA's own, or a GLASS's feedback cable's knobs' own; 0: it takes none (the BOW's SOURCE, the
 * howl's values) */
static knob_mod_t *voice_cables(play_voice_t *play, uint32_t i, int layer)
{
    const design_t *design = style_design(style_now(play));
    int32_t banked = panel_voice_banked(i, layer, panel_play_kind(style_now(play)), design), knob = panel_voice_knob(i, layer, panel_play_kind(style_now(play)), design);
    if (knob == PANEL_PLAY_VCA)
        return play->vca_mod;
    if (panel_play_fb(knob) >= 0)
        return play->fb_mod[panel_play_fb(knob)];
    if (panel_banked_design(banked) >= 0)
        return play->design_mod[panel_banked_design(banked)];
    return banked >= 0 && banked < PLAY_NBANKED ? play->banked_mod[banked] : 0;
}
/* the LFO key or the ENV key held on the play page (Kevin, 2026-12-17: "A knob is a global function to any parameters, that function accept the knob value and other feature like the lfo and
 * the envelope"): SELECT chooses the source, the bank's LFO (`from` KNOB_FROM_LFO, `source` bank_lfo) or the envelope (KNOB_FROM_ENV, env_shown), and the encoders are its cables onto what they hold
 * in the layer in hand (voice_cables), three a knob at most: a fourth source on a knob that has three is refused, and the value line says so. As any amount: 1 a click notch by notch; OCT- held:
 * to the next of -100, -50, 0, 50, 100. An encoder that holds none (the BOW's SOURCE): its clicks are dropped, or they would come after the key is let go */
static void cable_controls(uint32_t v, int layer, int snap, uint32_t from, uint32_t *source, int32_t select)
{
    play_voice_t *play = &play_voice[v];
    uint32_t i;
    int changed = 0;
    *source = panel_bank_select(*source, select);
    for (i = PANEL_ENC_KIND; i < FM1_NENC; i++) {
        int32_t clicks = fm1_enc_take(i), banked = panel_voice_banked(i, layer, panel_play_kind(style_now(play)), style_design(style_now(play)));
        knob_mod_t *mod = voice_cables(play, i, layer);
        if (!clicks || !mod)
            continue;
        changed |= cable_turned(i, mod, from + *source, clicks, snap);
        if (banked >= PLAY_BANKED_HP && banked <= PLAY_BANKED_LP)    /* a cable onto the band: its graph too */
            band_turned_at = loop_ms ? loop_ms : 1u;
    }
    if (changed)
        play_apply(v);
}

/* the source of the cables that a page's knobs are, the LFO key or the ENV key held (`env`: the ENV key's) on the bank's page, the ENV page and the SEL page: its cable's `from` (knob.h) */
static uint32_t source_from(int env)
{
    return env ? KNOB_FROM_ENV + env_source : KNOB_FROM_LFO + bank_source;
}
/* SELECT's clicks there: the shown LFO or envelope's (`shown`), or with a key held (`held`) the source's: the LFO key's (bank_source, its wave on the top line) or the ENV key's (env_source) */
static void source_choose(uint32_t *shown, int held, int env)
{
    panel_bank_choose(shown, env ? &env_source : &bank_source, held, held && !env ? lfo_select_take() : fm1_enc_take(ENC_SELECT));
}

/* the ENV page: SELECT shows an envelope, white keys 1 to 3 choose the layer (panel_env_holds), ALGORITHM, OCT+ and PRESETS hold nothing; OCT- held (`snap`): a knob snaps.
 * The LFO key held or latched, or the ENV key held (`held`; `env`: the ENV key): SELECT chooses the source, an LFO or an envelope, and the encoders are its cables
 * onto the shown envelope's values. The white keys do not choose a layer while the LFO key or the ENV key itself is down (`key_held`), and do in assign
 * mode, as on the bank's page */
static void env_controls(int snap, int held, int env, int key_held, int32_t key_set)
{
    uint32_t i;
    source_choose(&env_shown, held, env);
    if (!key_held && key_set >= 0) {            /* a new layer: its first value is the one on the value line */
        panel.env_set = (uint8_t)key_set;
        touched[PANEL_ENV] = (uint8_t)panel_env_cable((uint32_t)key_set, 0);
    }
    for (i = PANEL_ENC_KIND; i < FM1_NENC; i++) {
        panel_bank_holds_t holds = panel_env_holds(panel.env_set, i, held);
        uint32_t per_click = holds.kind == PANEL_HOLDS_VALUE ? drone_env_spec[holds.which].per_click : PANEL_AMOUNT_STEP;
        int32_t clicks = fm1_enc_take(i);
        if (!clicks || holds.kind == PANEL_HOLDS_NOTHING)
            continue;
        panel_env_apply(&drone_controls, env_shown, source_from(env), holds, snap || per_click <= 1u ? clicks : enc_steps(i, clicks, per_click), snap && i != PANEL_ENC_KIND);
        if (held)
            amount_touched = (uint8_t)i;
        else
            touched[PANEL_ENV] = holds.which;
    }
}

/* the bank's page: SELECT shows an LFO, white keys 1 to 4 choose the layer, the set of its values the right
 * encoders hold (panel_bank_holds), ALGORITHM is its shape (in MORE: its range), OCT+ its sync; PRESETS holds nothing (the tempo is on the SEL page);
 * OCT- held (`snap`): a knob snaps. The
 * LFO key held or latched, or the ENV key held (`held`; `env`: the ENV key): SELECT chooses the source, an LFO or an envelope, and the encoders are its cables; ALGORITHM's
 * clicks and OCT+ are dropped, or they would come after the key is let go. The white keys do not choose a layer while the key itself is down (`key_held`), and do in assign mode. A value of one step a click takes its
 * clicks as they are, as a choice does; the others as any knob (panel_knob_steps): 1 notch by notch, further fast */
static void bank_controls(int snap, int held, int env, int key_held, int oct_up_pressed, int32_t key_set)
{
    volatile uint8_t *knob;
    uint32_t i;
    source_choose(&bank_lfo, held, env);
    knob = drone_controls.bank[bank_lfo];
    if (!key_held && key_set >= 0) {            /* a new set: its first value is the one on the value line; the physical key held keeps them off, assign mode does not */
        panel.bank_set = (uint8_t)key_set;
        touched[PANEL_BANK] = panel_bank_knob[key_set][0];
    }
    if (!held && oct_up_pressed) {
        knob[DRONE_BANK_SYNC] ^= 1u;
        touched[PANEL_BANK] = DRONE_BANK_SYNC;
    }
    for (i = PANEL_ENC_KIND; i < FM1_NENC; i++) {
        panel_bank_holds_t holds = panel_bank_holds(panel.bank_set, i, held, knob[DRONE_BANK_SYNC] != 0);
        /* the knob's own click: an amount's 5 or a value's own; a value of one step a click (a choice, a count) takes its clicks as
         * they are, and so does a snap */
        uint32_t per_click = holds.kind == PANEL_HOLDS_VALUE ? drone_bank_spec[holds.which].per_click : PANEL_AMOUNT_STEP;
        int32_t clicks = fm1_enc_take(i);
        if (!clicks || holds.kind == PANEL_HOLDS_NOTHING)
            continue;
        panel_bank_apply(&drone_controls, bank_lfo, source_from(env), holds, snap || per_click <= 1u ? clicks : enc_steps(i, clicks, per_click),
                         snap && i != PANEL_ENC_KIND);
        if (held)
            amount_touched = (uint8_t)i;
        else
            touched[PANEL_BANK] = holds.which;
    }
}

/* the SEL page: KNOB1 is the clock's tempo, KNOB2 the global key's ROOT, KNOB3 its SCALE, KNOB4 its MODE (panel_sel_knob); OCT- held (`snap`): the tempo snaps to the next ten.
 * The lists go a click at a time. The LFO key held or the ENV key held (`held`; `env`: the ENV key): SELECT chooses the source, an LFO or an envelope, and KNOB1 is its cable onto the tempo
 * (a click is 5, as any amount's; OCT- held: to the next of -100, -50, 0, 50, 100). SELECT, ALGORITHM and PRESETS hold nothing there: their clicks are dropped, or they would come after the
 * page is left */
static void sel_controls(int snap, int held, int env)
{
    uint32_t i;
    int32_t select = held && !env ? lfo_select_take() : fm1_enc_take(ENC_SELECT);
    if (held)
        *(env ? &env_source : &bank_source) = panel_bank_select(env ? env_source : bank_source, select);
    for (i = PANEL_ENC_KIND; i < FM1_NENC; i++) {
        int32_t knob = panel_sel_knob(i, held), clicks = fm1_enc_take(i);
        int tempo = knob == PANEL_SEL_TEMPO;
        if (!clicks || knob < 0)
            continue;
        panel_sel_apply(&drone_controls, source_from(env), (uint32_t)knob, held, tempo && !snap ? enc_steps(i, clicks, held ? PANEL_AMOUNT_STEP : 2u) : clicks, snap && tempo);
        if (!held)
            touched[PANEL_SEL] = (uint8_t)i;
    }
}

/* the bank's picture: take the one the engine has made, and ask for the next. The key lights follow
 * it at once; the screen takes it ten times a second, so that it draws no more often. The cables onto a voice's STYLE (the bank's LFOs, the envelopes) move it
 * here, not in the engine, as a style is a whole patch: a voice that they take to another style gets that style's patch */
static void bank_take(uint32_t now_ms)
{
    drone_bank_view_t *view = &drone_engine.bank.view;
    int32_t sources_now[KNOB_FROM_END];
    uint32_t v;
    if (!view->wanted) {
        __asm__ volatile("" ::: "memory");      /* read the picture after `wanted`: the render wrote it before it cleared that */
        bank_now = *view;
        drone_bank_ask(view);
    }
    {   /* the envelopes' picture, the same way */
        drone_env_view_t *env_view = &drone_engine.bank.env_view;
        if (!env_view->wanted) {
            __asm__ volatile("" ::: "memory");
            env_now = *env_view;
            drone_env_ask(env_view);
        }
    }
    {   /* and SEQ 1 .. 12's */
        drone_seqs_view_t *seqs_view = &drone_engine.bank.seq_view;
        if (!seqs_view->wanted) {
            __asm__ volatile("" ::: "memory");
            seqs_now = *seqs_view;
            drone_seqs_ask(seqs_view);
        }
    }
    for (v = 0; v < KNOB_FROM_END; v++)         /* the sources' outputs by a cable's `from` (knob.h), for the cables onto the STYLE: the pictures' (an envelope's top is 32767 there) */
        sources_now[v] = v >= KNOB_FROM_ENV ? env_now.level[v - KNOB_FROM_ENV] : v >= KNOB_FROM_LFO ? bank_now.out[v - KNOB_FROM_LFO] : 0;
    for (v = 0; v < DRONE_VOICES; v++) {
        uint32_t style = style_now(&play_voice[v]);
        play_voice[v].style_push = (int8_t)style_pushed(&play_voice[v], sources_now);
        if (style_now(&play_voice[v]) != style)
            play_apply(v);
    }
    if (now_ms - bank_shown_at >= PICTURE_EVERY_MS) {
        bank_shown = bank_now;
        env_seen = env_now;
        seqs_seen = seqs_now;
        bank_shown_at = now_ms;
    }
}

/* a disruptor's page: KNOB1 to KNOB3 are the disruptor's values, KNOB4 the voice's amount of it, ALGORITHM where the
 * voice takes it; OCT- held (`snap`): a knob snaps. SELECT holds nothing here: its clicks are dropped */
static void dis_controls(uint32_t v, uint32_t dis, int snap)
{
    play_voice_t *play = &play_voice[v];
    uint32_t i;
    int changed = 0;
    fm1_enc_take(ENC_SELECT);
    for (i = PANEL_ENC_KIND; i < FM1_NENC; i++) {       /* PRESETS too: it holds nothing, its clicks are dropped */
        const param_spec_t *spec = panel_dis_spec(dis, i);
        int32_t clicks = fm1_enc_take(i);
        if (!clicks || !spec)
            continue;
        if (i == PANEL_ENC_KIND) {
            play->dis_to[dis] = (uint8_t)param_turned(spec, play->dis_to[dis] < DRONE_NTO ? play->dis_to[dis] : 0, clicks);
        } else if (spec == &drone_dis_send_spec) {
            play->dis[dis] = knob_turned(i, spec, play->dis[dis], clicks, snap);
            touched[panel.page] = (uint8_t)i;
        } else {
            volatile uint8_t *value = &drone_controls.dis[dis][i - PANEL_ENC_VALUES];
            *value = panel_spec_is_list(spec) ? value_turned(i, spec, *value, clicks, snap)       /* the noise's BITS: a choice a click, at any speed */
                                              : knob_turned(i, spec, *value, clicks, snap);
            touched[panel.page] = (uint8_t)i;
            continue;                           /* the disruptor's own: no voice's patch has it */
        }
        changed = 1;
    }
    if (changed)
        play_apply(v);
}

/* the kick's page: in its first layer KNOB1 to KNOB4 its three parts' MOD LEVELs and DRIVE; in its second HP, LP, HPQ and LPQ; in its third TAIL on KNOB1 and nothing on the other three; OCT- held (`snap`):
 * a knob snaps. The LFO key held or latched, or the ENV key held (`held`; `env`: the ENV key): SELECT chooses the bank's LFO or the envelope, the four knobs are
 * its cables onto what they hold (as any amount, 5 a click). ALGORITHM and PRESETS hold nothing, nor do KNOB2 to KNOB4 of the third layer: their clicks are taken and dropped (they do not change the knob turned last). SELECT not held has been taken before
 * this (controls_show: it chooses the voice or the kick here) */
static void kick_controls(int snap, int held, int env)
{
    volatile drone_kick_controls_t *kick = &drone_controls.kick;
    uint32_t i, *source = env ? &env_shown : &bank_lfo;
    if (held)
        *source = panel_bank_select(*source, env ? fm1_enc_take(ENC_SELECT) : lfo_select_take());
    for (i = PANEL_ENC_KIND; i < FM1_NENC; i++) {
        int32_t clicks = fm1_enc_take(i), knob = held ? panel_kick_banked(i, panel.kick_layer) : panel_kick_knob(i, panel.kick_layer);
        if (!clicks || knob < 0)
            continue;
        if (held) {
            controls_cable_turned(i, kick->knob_mod[knob], (env ? KNOB_FROM_ENV : KNOB_FROM_LFO) + *source, clicks, snap);
            continue;
        }
        kick->knob[knob] = knob_turned(i, &drone_kick_spec[knob], kick->knob[knob], clicks, snap);
        touched[PANEL_KICK] = (uint8_t)i;
    }
}

/* the kick's sequencer's page, or SEQ 1 to SEQ 12's (SELECT with the LFO key not held chooses: KICK, SEQ 1 .. SEQ 12, panel_seq_select; the same knobs, on their own values and cables):
 * KNOB1 to KNOB4 hold the layer in hand's values (panel_seq_knob), ALGORITHM LENGTH (every layer), PRESETS
 * the DICE, OCT+ (`oct_up_pressed`) PER on the third layer (panel_seq_oct_up). The counts and the choices go one a click and stop at their ends (panel_seq_by_click, panel_seq_clicked); STEPS with OCT- held (`snap`)
 * goes to the next multiple of 16 (panel_seq_steps_snapped), the other counts do not snap; CURVE,
 * SHAPE, GATE and DEPTH turn as a play knob does, OCT- held
 * (`snap`): they snap; PHASE turns the same and goes round the turn at its ends, as an LFO's PHASE (panel_phase_round). The LFO key held or latched, or the ENV key held (`held`; `env`: the ENV key): SELECT chooses the bank's LFO or the envelope and the four knobs are its cables onto
 * what they hold; ALGORITHM's, PRESETS' and OCT+'s presses are dropped */
static void seq_controls(int snap, int held, int env, int oct_up_pressed)
{
    volatile uint8_t *seq;
    volatile knob_mod_t (*seq_mod)[KNOB_MODS];
    uint32_t i, *source = env ? &env_shown : &bank_lfo;
    int32_t select = held && !env ? lfo_select_take() : fm1_enc_take(ENC_SELECT);
    if (held)
        *source = panel_bank_select(*source, select);
    else
        panel.seq_which = (uint8_t)panel_seq_select(panel.seq_which, select);
    seq = panel.seq_which ? drone_controls.seq[panel.seq_which - 1u] : drone_controls.kick.seq;      /* after SELECT: the sequencer now on the page */
    seq_mod = panel.seq_which ? drone_controls.seq_mod[panel.seq_which - 1u] : drone_controls.kick.seq_mod;
    if (oct_up_pressed) {
        int32_t shown = panel_seq_oct_up(panel.seq_layer, held, seq);
        if (shown >= 0)
            touched[PANEL_SEQ] = (uint8_t)shown;
    }
    for (i = PANEL_ENC_KIND; i < FM1_NENC; i++) {
        int32_t clicks = fm1_enc_take(i), which = held ? panel_seq_banked(i, panel.seq_layer) : panel_seq_knob(i, panel.seq_layer);
        if (!clicks || which < 0)
            continue;
        if (held) {
            controls_cable_turned(i, seq_mod[which], (env ? KNOB_FROM_ENV : KNOB_FROM_LFO) + *source, clicks, snap);
            continue;
        }
        seq[which] = which == KICKSEQ_STEPS && snap ? (uint8_t)panel_seq_steps_snapped(seq[which], clicks)
                   : panel_seq_by_click((uint32_t)which) ? (uint8_t)panel_seq_clicked((uint32_t)which, seq[which], clicks)
                   : which == KICKSEQ_PHASE && !snap ? (uint8_t)panel_phase_round(seq[which], enc_steps(i, clicks, kickseq_spec[which].per_click))
                                                     : knob_turned(i, &kickseq_spec[which], seq[which], clicks, snap);
        touched[PANEL_SEQ] = (uint8_t)i;
    }
}

/* the mixer, the end of the chain's first module: the OP keys open a channel (panel_select_op; it is the
 * selected voice then, or the kick), SELECT's stop is the one with none (panel_eoc_select), the right encoders are the channel's
 * values or, with none selected, the levels of the selection (mixer_pick: four of the six strips, set with OCT+ held and the OP keys, in the main loop); OCT+ changes the selected channel's sends from PRE to POST.
 * OCT- held (`snap`) is the DUCK's key (T-007): the levels of the voices are their DUCKs then, turned by the level's steps and never snapped (panel_mixer_value);
 * the kick's level and the other knobs snap as ever. A voice's level is locked on 0 dB going up (level_turned) */
static void mixer_controls(int snap, int oct_up)
{
    uint32_t i;
    mixer_selected = panel_mixer_channel(&panel, selected_voice, mixer_selected);
    if (oct_up && mixer_selected) {
        strip_channel(mixer_selected - 1u)->post ^= 1u;
        strip_apply(mixer_selected - 1u);
    }
    for (i = PANEL_ENC_KIND; i < FM1_NENC; i++) {       /* ALGORITHM and PRESETS too: they hold nothing, their clicks are dropped */
        uint32_t strip, value;
        int held = panel_mixer_value(mixer_selected, mixer_pick, i, snap, &strip, &value);
        int32_t clicks = fm1_enc_take(i), steps;
        mixer_channel_t *channel;
        if (!clicks || !held)
            continue;
        if (value == MIXER_DUCK) {
            mixer_duck[strip] = (uint8_t)mixer_duck_turned(mixer_duck[strip], enc_steps(i, clicks, mixer_spec[MIXER_LEVEL].per_click));
            play_apply(strip);
            continue;
        }
        channel = strip_channel(strip);
        if (value == MIXER_LEVEL) {             /* a voice's level is locked on 0 dB going up; the kick's is not */
            channel->value[value] = (uint8_t)level_turned(strip, i, channel->value[value], clicks, snap);
        } else {
            steps = snap ? clicks : enc_steps(i, clicks, mixer_spec[value % MIXER_NVALUE].per_click);
            channel->value[value] = (uint8_t)mixer_turned(value, channel->value[value], steps, snap);
        }
        strip_apply(strip);
    }
}

/* ---- the saved values (store.h) ----
 * The flash driver stops every interrupt while it erases the slot and while it writes each page: no new sound is
 * made for that long, so a save can be heard. */
#define STORE_ERR_VERIFY (-7)                   /* after the flash driver's own errors (FL_ERR_...): what was read back is not what was written */
#define STORE_ERR_FULL (-8)                     /* the values do not pack into a slot (store_seal): nothing is written */
#define SAVED_LIGHT_MS 2000u                    /* two beats at 60 BPM: SAVE's light has one blink in it at the least, at any tempo (panel_blink_ms) */
static uint8_t update_allowed;                  /* the flash part is one the flash driver is known to work with */
static store_record_t store_record[STORE_SLOTS];        /* in RAM, as the flash driver wants: at a start the two slots; at a save
                                                         * the record to write, and what is read back */
static store_room_t store_room;                 /* the values, not packed: taken out of the newest record at a start, put into one at a save (13.5 KB, 7 KB of them the styles' memories;
                                                 * 23 KB at a start, when a record of layout 27 or older is taken: store.h's store_values_take) */
static int32_t store_slot = -1;                 /* the slot of the newest record in the flash; -1: none */
static uint32_t store_count;                    /* that record's count */
static int store_error;                         /* not 0: the last save failed (FL_ERR_..., STORE_ERR_VERIFY) */
static uint32_t store_erase_us;                 /* how long the last save's erase took */
static uint32_t saved_at;                       /* ms; 0: no save since the start */

static void bytes_copy(volatile void *to, const volatile void *from, uint32_t count)
{
    volatile uint8_t *t = to;
    const volatile uint8_t *f = from;
    while (count--)
        *t++ = *f++;
}

/* all the values the player sets, out of the instrument (`give` 0) or into it; the audio interrupt reads the
 * controls while this writes them: as for patch_controls, one block of sound at most is wrong */
#define STORE_BOTH_WAYS(saved, live) (give ? bytes_copy(live, saved, sizeof(saved)) : bytes_copy(saved, live, sizeof(saved)))
_Static_assert(sizeof ((store_values_t *)0)->reverb == sizeof drone_controls.reverb && sizeof ((store_values_t *)0)->delay == sizeof drone_controls.delay
               && sizeof ((store_values_t *)0)->comp == sizeof drone_controls.comp && sizeof ((store_values_t *)0)->dis == sizeof drone_controls.dis
               && sizeof ((store_values_t *)0)->bank_trig[0] + sizeof ((store_values_t *)0)->bank[0] == sizeof drone_controls.bank[0]
               && sizeof ((store_values_t *)0)->bank_trig_mod[0] + sizeof ((store_values_t *)0)->bank_mod[0] == sizeof drone_controls.bank_mod[0]
               && sizeof ((store_values_t *)0)->seq == sizeof drone_controls.seq && sizeof ((store_values_t *)0)->seq_mod == sizeof drone_controls.seq_mod
               && sizeof ((store_values_t *)0)->tempo_mod == sizeof drone_controls.tempo_mod && sizeof ((store_values_t *)0)->play[0] == offsetof(play_voice_t, howl)
               && sizeof ((store_values_t *)0)->play / sizeof ((store_values_t *)0)->play[0] == DRONE_VOICES && sizeof ((store_values_t *)0)->howl[0] == sizeof play_voice[0].howl
               && sizeof ((store_values_t *)0)->howl_fine[0] == sizeof play_voice[0].howl_fine && sizeof ((store_values_t *)0)->design_place[0] == sizeof play_voice[0].design_place
               && sizeof ((store_values_t *)0)->design_mod[0] == sizeof play_voice[0].design_mod
               && sizeof ((store_values_t *)0)->mixer == sizeof mixer_channels && sizeof ((store_values_t *)0)->duck_amount == sizeof mixer_duck && sizeof ((store_values_t *)0)->duck == sizeof drone_controls.duck && sizeof ((store_values_t *)0)->dj == sizeof dj_knob && sizeof ((store_values_t *)0)->muted * 8u > MIXER_KICK
               && sizeof ((store_values_t *)0)->kick == STORE_KICK_KNOBS && sizeof drone_controls.kick.knob == STORE_KICK_KNOBS + sizeof ((store_values_t *)0)->kick_tail
               && sizeof drone_controls.kick.knob_mod == sizeof ((store_values_t *)0)->kick_mod + sizeof ((store_values_t *)0)->kick_tail_mod
               && sizeof ((store_values_t *)0)->kick_seq == sizeof drone_controls.kick.seq && sizeof ((store_values_t *)0)->kick_seq_mod == sizeof drone_controls.kick.seq_mod
               && sizeof ((store_values_t *)0)->style_memory == sizeof style_memory && sizeof ((store_values_t *)0)->env == sizeof drone_controls.env && sizeof ((store_values_t *)0)->env_mod == sizeof drone_controls.env_mod
               && sizeof ((store_values_t *)0)->vca_less[0] == sizeof play_voice[0].vca_less && sizeof ((store_values_t *)0)->vca_mod[0] == sizeof play_voice[0].vca_mod
               && sizeof ((store_values_t *)0)->fb_time[0] == sizeof play_voice[0].fb_time && sizeof ((store_values_t *)0)->fb_cutoff[0] == sizeof play_voice[0].fb_cutoff
               && sizeof ((store_values_t *)0)->fb_resonance[0] == sizeof play_voice[0].fb_resonance && sizeof ((store_values_t *)0)->fb_polarity[0] == sizeof play_voice[0].fb_polarity
               && sizeof ((store_values_t *)0)->fb_filter[0] == sizeof play_voice[0].fb_filter
               && sizeof ((store_values_t *)0)->fb_mod[0] == sizeof play_voice[0].fb_mod && sizeof ((store_values_t *)0)->mixer_pick == sizeof mixer_pick,
               "the saved values are as the instrument has them");
static void values_move(store_values_t *values, int give)
{
    uint32_t v;
    for (v = 0; v < DRONE_VOICES; v++)         /* a voice but its howl as it is, its howl apart (store.h) */
        if (give)
            store_voice_load(values, v, &play_voice[v]);
        else
            store_voice_save(values, v, &play_voice[v]);
    STORE_BOTH_WAYS(values->mixer, mixer_channels);
    STORE_BOTH_WAYS(values->duck_amount, mixer_duck);
    STORE_BOTH_WAYS(values->duck, drone_controls.duck);
    STORE_BOTH_WAYS(values->reverb, drone_controls.reverb);
    STORE_BOTH_WAYS(values->delay, drone_controls.delay);
    STORE_BOTH_WAYS(values->comp, drone_controls.comp);
    STORE_BOTH_WAYS(values->dj, dj_knob);
    STORE_BOTH_WAYS(values->dis, drone_controls.dis);
    if (give)                                   /* layout 28's values and cables, then the TRIGGER's three each (store_bank_save) */
        store_bank_load(values, drone_controls.bank, drone_controls.bank_mod);
    else
        store_bank_save(values, drone_controls.bank, drone_controls.bank_mod);
    STORE_BOTH_WAYS(values->tempo_mod, drone_controls.tempo_mod);
    if (give)                                   /* the record has its own order of places: the map (store_kick_save, store_kick_load) */
        store_kick_load(values, drone_controls.kick.knob, drone_controls.kick.knob_mod);
    else
        store_kick_save(values, drone_controls.kick.knob, drone_controls.kick.knob_mod);
    STORE_BOTH_WAYS(values->kick_seq, drone_controls.kick.seq);
    STORE_BOTH_WAYS(values->kick_seq_mod, drone_controls.kick.seq_mod);
    STORE_BOTH_WAYS(values->style_memory, style_memory);
    if (give)                                   /* the envelopes: each value as its difference from its start (store_envs_save) */
        store_envs_load(values, drone_controls.env);
    else
        store_envs_save(values, drone_controls.env);
    STORE_BOTH_WAYS(values->env_mod, drone_controls.env_mod);
    if (give)                                   /* SEQ 1 .. 12: each value as its difference from its start (store_seqs_save) */
        store_seqs_load(values, drone_controls.seq);
    else
        store_seqs_save(values, drone_controls.seq);
    STORE_BOTH_WAYS(values->seq_mod, drone_controls.seq_mod);
    if (give)                                   /* a struct, not an array: its own size */
        bytes_copy(&kick_channel, &values->kick_mixer, sizeof values->kick_mixer);
    else
        bytes_copy(&values->kick_mixer, &kick_channel, sizeof values->kick_mixer);
    if (!give) {
        store_pick_save(values, mixer_pick);
        values->kick_hit_lfo = 0;               /* layout 15 has no TRIG: the sequencer hits the kick */
        values->tempo = drone_controls.tempo;
        values->muted = (uint8_t)mixer_muted;
        values->root = drone_controls.key.root;
        values->scale = drone_controls.key.scale;
        values->mode = drone_controls.key.mode;
        return;
    }
    drone_controls.key.root = (uint8_t)(values->root < 11u ? values->root : 11u);      /* they index tables: a flash that is not ours cannot take them out of their lists */
    drone_controls.key.scale = (uint8_t)(values->scale < DRONE_NSCALE ? values->scale : DRONE_SCALE_OFF);
    drone_controls.key.mode = (uint8_t)(values->mode < 1u ? 1u : values->mode > 7u ? 7u : values->mode);
    mixer_pick = (uint8_t)store_pick_load(values);      /* a mask that is no selection is the start one */
    mixer_muted = values->muted;                /* before play_apply below: it puts a voice's mute into the engine */
    drone_controls.tempo = values->tempo < DRONE_TEMPO_LOW ? DRONE_TEMPO_LOW : values->tempo > DRONE_TEMPO_HIGH ? DRONE_TEMPO_HIGH : values->tempo;
    kick_apply();
    drone_dj_of_knobs(dj_knob, drone_controls.dj_cut, drone_controls.dj_res);
    for (v = 0; v < DRONE_VOICES; v++) {
        play_voice[v].style_push = 0;           /* what the bank added then: bank_take has what it adds now */
        play_apply(v);
    }
}

/* at a start: the newest saved record's values, when the flash has one; if not, the values stay at their start */
static void store_load(void)
{
    uint32_t slot;
    if (!update_allowed)
        return;
    for (slot = 0; slot < STORE_SLOTS; slot++)
        if (fl_read(STORE_SLOT_AT(slot), (uint8_t *)&store_record[slot], sizeof store_record[slot]))
            store_record[slot].magic = 0;       /* not read: not a record */
    store_slot = store_newest(store_record);
    if (store_slot < 0)
        return;
    store_count = store_record[store_slot].count;
    /* its values, of this layout or an older one */
    store_values_take(&store_record[store_slot], &store_room);
    store_values_at_start(&store_room.values);
    values_move(&store_room.values, 1);
}

/* SAVE: the values packed into the slot that does not hold the newest record, then read back. A save that fails (values that do not pack into
 * the slot too: then nothing is written) leaves the record before it; SAVE's light and the serial port's line say that it failed */
static void store_save(uint32_t now_ms)
{
    store_record_t *record = &store_record[0], *back = &store_record[1];
    uint32_t slot = store_slot == 0, at = STORE_SLOT_AT(slot);
    values_move(&store_room.values, 0);
    if (!store_seal(record, &store_room.values, store_count + 1u)) {
        store_error = STORE_ERR_FULL;
        return;
    }
    fm1_wdt_feed();
    store_error = update_allowed ? fl_erase4k(at, &store_erase_us) : FL_ERR_MODE;
    if (!store_error)
        store_error = fl_write(at, (const uint8_t *)record, sizeof *record);
    if (!store_error)
        store_error = fl_read(at, (uint8_t *)back, sizeof *back);
    if (!store_error && (!store_valid(back) || back->check != record->check))
        store_error = STORE_ERR_VERIFY;
    if (store_error)
        return;
    store_slot = (int32_t)slot;
    store_count++;
    saved_at = now_ms ? now_ms : 1u;
}

static void screen_draw(void)                   /* the whole screen again, after something else wrote on it */
{
    view_reset();
}

/* the time the lights blink on (panel_blink_ms), from the engine's clock as the last render left it */
static uint32_t blink_now(uint32_t now_ms)
{
    static panel_blink_t blink;
    const volatile drone_bank_t *bank = &drone_engine.bank;
    uint32_t beats, clock_phase;
    do {                                        /* the two of one render: the audio interrupt can come between the reads */
        beats = bank->beats;
        clock_phase = bank->clock_phase;
    } while (beats != bank->beats);
    return panel_blink_ms(&blink, beats, clock_phase, drone_controls.tempo, transport_stopped, now_ms);
}

/* the main loop: the keys, buttons and encoders into the engine's controls, and all of it shown (view.h) */
static void controls_show(uint32_t now_ms)
{
    uint32_t i, v, buttons = fm1_in.buttons, released, pressed = fm1_input_edges(&released);
    uint32_t notes_pressed = fm1_input_note_edges();
    int32_t key_set = panel_layer_of_keys(notes_pressed, PANEL_LAYERS_FIRST(PANEL_BANK_NSET));      /* one of white keys 1 to 5 pressed: a layer of the bank's page */
    int32_t key_layer;                                          /* or of the play page: white keys 1 to 3, and 4 and 5 on a BOW voice, 4 on a RUNGLER, METAL or FORMULA; 6 and 7 the howl's; 3 and 4 a GLASS's cable */
    int32_t kick_layer = panel_layer_of_keys(notes_pressed, PANEL_LAYERS_FIRST(PANEL_KICK_LAYERS));     /* or of the kick's page: white keys 1 to 3 */
    int32_t seq_layer = panel_layer_of_keys(notes_pressed, PANEL_LAYERS_FIRST(PANEL_SEQ_LAYERS));       /* or of its sequencer's: white keys 1 to 3 */
    int32_t env_set = panel_layer_of_keys(notes_pressed, PANEL_LAYERS_FIRST(PANEL_ENV_NSET));           /* or of the ENV page: white keys 1 to 3 */
    int play_kind;                                              /* the selected voice's kind (panel_play_kind): what layers it has */
    const design_t *play_design;                                /* and its style's design (style_design), or 0: a designed voice has its design's layers */
    uint32_t keys_on = 0, blink_ms = blink_now(now_ms);
    uint32_t snap = buttons >> FM1_BTN_OCT_DOWN & 1u, lfo_key = buttons >> BTN_LFO & 1u;      /* OCT- held: a knob snaps to its places */
    uint32_t lfo_down = (uint32_t)panel_lfo_on(&panel, (int)lfo_key);   /* the LFO key is down, or assign mode (OCT- and a press of LFO) holds it for us: the amounts' mode */
    uint32_t env_key = buttons >> PANEL_BTN_ENV & 1u;           /* held: the knobs are the chosen envelope's cables, on every page where the LFO key held makes them an LFO's */
    uint32_t env_held;                                          /* and the LFO key is not held: the LFO key wins when both are */
    uint32_t oct_up = buttons >> FM1_BTN_OCT_UP & 1u;           /* held: the FREQ knob moves the frequency by octaves */
    int32_t op = panel_op_selects(notes_pressed, (int)snap);   /* an OP key pressed: a voice, or the kick */
    /* a press of OCT+ on a patch's page: its oscillator an octave up, with OCT- down; on the mixer's: PRE or POST */
    int32_t octaves = (pressed >> FM1_BTN_OCT_UP & 1u) ? (snap ? -1 : 1) : 0;
    volatile drone_voice_controls_t *voice;
    view_model_t model = { 0 };
    int turned = 0;                                             /* an encoder has clicks */
    /* on every page an OP key with OCT- held changes its voice's mute (OP6 the kick's); a button with no use mutes all the voices and the kick (panel_mutes_all) */
    uint32_t muted = mixer_muted ^ panel_op_mutes(notes_pressed, (int)snap);
    if (panel_mutes_all(pressed))
        muted = MIXER_ALL_MUTED | MIXER_KICK_MUTED;
    loop_ms = now_ms;
    for (i = 0; i < FM1_NENC; i++)
        turned |= fm1_in.enc_steps[i] != 0;
    if (panel_mix_picking(&panel, mixer_selected, (int)oct_up, (int)snap))     /* OCT+ held on the mixer with no channel: an OP key sets the selection, it opens no channel */
        mixer_pick = (uint8_t)panel_mix_pick(mixer_pick, &mixer_picking, notes_pressed);
    else if (op >= 0)                           /* an OP key selects its voice, OP6 the kick; in the end of the chain the mixer opens on its channel */
        panel_select_op(&panel, &selected_voice, &mixer_selected, (uint32_t)op);
    if (!oct_up)
        mixer_picking = 0;                      /* the hold is over: the next one starts from empty at its first press */
    mutes_set(muted);
    keys_on |= panel_op_lights(mixer_muted, blink_ms);          /* always on; a muted voice's blinks, the kick's too */
    model.voices_heard = (uint8_t)(~mixer_muted & (MIXER_ALL_MUTED | MIXER_KICK_MUTED));
    /* the LFO key let go with nothing turned while it was down: the bank's page, or back; with OCT- held, a press of it starts assign mode (and a press in it ends it) */
    panel_lfo_button(&panel, (int)(pressed >> BTN_LFO & 1u), (int)(released >> BTN_LFO & 1u), lfo_down && turned, (int)snap);
    if (pressed >> BTN_GLO & 1u)               /* the end of the chain (the mixer its first module), and back to play */
        panel_glo_key(&panel);
    if (pressed >> BTN_PLAY & 1u)              /* PLAY/STOP: a switch; the mutes and the pages stay as they are */
        transport_press();
    if (pressed >> BTN_HOME & 1u)              /* back to the selected OP: the play page */
        panel_home_key(&panel);
    if (pressed >> BTN_SEL & 1u)               /* the SEL page: the tempo and the global key, and back to the page before */
        panel_sel_key(&panel);
    if (pressed >> BTN_FX & 1u)                /* the disruptors: the noise, the pulse, the sine, and the play page again */
        panel_fx_key(&panel);
    if (pressed >> BTN_SEQ & 1u)               /* the kick's sequencer, and back to the page before */
        panel_seq_key(&panel);
    /* the ENV key let go with nothing turned while it was down: the ENV page, or back */
    panel_env_key(&panel, (int)(pressed >> PANEL_BTN_ENV & 1u), (int)(released >> PANEL_BTN_ENV & 1u), env_key && turned);
    lfo_down = (uint32_t)panel_lfo_on(&panel, (int)lfo_key);    /* after the latch and HOME have said if assign mode is on */
    env_held = env_key && !lfo_down;
    {   /* EDIT: a menu of what to do on the selected voice; another button or an OP key closes it, and nothing is done */
        static uint32_t random_seed;
        int32_t action = panel_edit_press(&panel, (int)(pressed >> BTN_EDIT & 1u), (pressed & ~(1u << BTN_EDIT)) != 0 || panel_op_pressed(notes_pressed));
        if (action >= 0) {
            random_seed += now_ms;              /* when the button is pressed: no two starts give the same voices */
            panel_edit_do(&play_voice[selected_voice], mixer_channels[selected_voice].value[MIXER_LEVEL], selected_voice < DRONE_STRING_VOICE ? style_memory[selected_voice] : 0,
                          (uint32_t)action, &random_seed);
            play_apply(selected_voice);
        }
        if (panel.edit_open)                    /* SELECT chooses the action, and does not do its own work while it is open */
            panel_edit_click(&panel, fm1_enc_take(ENC_SELECT));
    }
    /* on the play page and the kick's SELECT chooses the voice or the kick, as the OP keys do, unless the LFO key (held or latched) has it for the bank's LFO or EDIT's menu
     * (which took it above) is open */
    if ((panel.page == PANEL_PLAY || panel.page == PANEL_KICK) && !lfo_down && !env_key && !panel.edit_open) {
        uint32_t now_op = panel.kick ? PANEL_KICK_OP : selected_voice, to_op = panel_voice_select(now_op, fm1_enc_take(ENC_SELECT));
        if (to_op != now_op)
            panel_select_op(&panel, &selected_voice, &mixer_selected, to_op);
    }
    if (panel.page == PANEL_KICK && kick_layer >= 0)
        panel.kick_layer = (uint8_t)kick_layer;
    if (panel.page == PANEL_SEQ && seq_layer >= 0)
        panel.seq_layer = (uint8_t)seq_layer;
    if ((panel.page == PANEL_KICK && panel_kick_hit(notes_pressed, PANEL_LAYERS_FIRST(PANEL_KICK_LAYERS)))     /* a white key that is not a layer's: a hit by hand, counted for the engine */
        || (panel.page == PANEL_SEQ && panel_kick_hit(notes_pressed, PANEL_LAYERS_FIRST(PANEL_SEQ_LAYERS))))
        drone_controls.kick.hits++;
    voice = &drone_controls.voice[selected_voice];
    if (pressed >> BTN_SAVE & 1u)
        store_save(now_ms);
    if (panel_page_lfo(panel.page) >= 0)
        patch_lfo = (uint8_t)panel_page_lfo(panel.page);
    play_kind = panel_play_kind(style_now(&play_voice[selected_voice]));
    play_design = style_design(style_now(&play_voice[selected_voice]));
    key_layer = panel_layer_of_keys(notes_pressed, panel_voice_layers(play_kind, play_design));
    if (panel.page == PANEL_PLAY && key_layer >= 0)
        panel.play_layer = (uint8_t)key_layer;
    panel.play_layer = (uint8_t)panel_voice_layer_in(panel.play_layer, play_kind, play_design);     /* a voice whose style has fewer layers (its style changed, or another voice is selected): the first */
    if (panel.page == PANEL_PLAY && lfo_down)
        cable_controls(selected_voice, panel.play_layer, (int)snap, KNOB_FROM_LFO, &bank_lfo, lfo_select_take());
    else if (panel.page == PANEL_PLAY && env_held)
        cable_controls(selected_voice, panel.play_layer, (int)snap, KNOB_FROM_ENV, &env_shown, fm1_enc_take(ENC_SELECT));
    else if (panel.page == PANEL_PLAY)
        play_controls(selected_voice, panel.play_layer, (int)snap, (int)oct_up);
    else if (panel.page == PANEL_BANK)
        bank_controls((int)snap, (int)(lfo_down || env_held), (int)env_held, (int)(lfo_key || env_key), octaves != 0, key_set);
    else if (panel.page == PANEL_ENV)
        env_controls((int)snap, (int)(lfo_down || env_held), (int)env_held, (int)(lfo_key || env_key), env_set);
    else if (panel.page == PANEL_SEL)
        sel_controls((int)snap, (int)(lfo_down || env_held), (int)env_held);
    else if (panel.page == PANEL_KICK)
        kick_controls((int)snap, (int)(lfo_down || env_held), (int)env_held);
    else if (panel.page == PANEL_SEQ)
        seq_controls((int)snap, (int)(lfo_down || env_held), (int)env_held, octaves != 0);
    else if (panel.page == PANEL_MIXER)
        mixer_controls((int)snap, octaves != 0);
    else if (panel_page_dis(panel.page) >= 0)
        dis_controls(selected_voice, (uint32_t)panel_page_dis(panel.page), (int)snap);
    else if (!panel_in_eoc(&panel))
        patch_controls(voice, &patch_place[selected_voice], (int)snap, (int)lfo_down, octaves, &model);
    for (i = 0; i < DRONE_SLOTS; i++)
        model.block[i] = voice->block[i];
    for (i = 0; i < DRONE_OUT_NCABLED * DRONE_LFOS; i++)
        model.out_amount[i / DRONE_LFOS][i % DRONE_LFOS] = voice->out_amount[i / DRONE_LFOS][i % DRONE_LFOS];
    for (i = 0; i < DRONE_LFOS * DRONE_LFO_NCABLED * DRONE_LFOS; i++)
        model.lfo_amount[i / (DRONE_LFO_NCABLED * DRONE_LFOS)][i / DRONE_LFOS % DRONE_LFO_NCABLED][i % DRONE_LFOS] =
            voice->lfo_amount[i / (DRONE_LFO_NCABLED * DRONE_LFOS)][i / DRONE_LFOS % DRONE_LFO_NCABLED][i % DRONE_LFOS];
    for (i = 0; i < DRONE_FB_NPARAM; i++)
        model.fb[i] = voice->fb[i];
    for (i = 0; i < DRONE_LFOS; i++)
        model.fb_amount[i] = voice->fb_amount[i];
    model.place = patch_place[selected_voice];
    model.lfo_held = (uint8_t)lfo_down;
    model.lfo_current = patch_lfo;
    if (panel_in_eoc(&panel))                   /* SELECT: the mixer, the duck, the delay, the reverb, the DJ filter, the compressor */
        panel_eoc_select(&panel, &mixer_selected, fm1_enc_take(ENC_SELECT));
    for (i = 0; i < FM1_NENC && panel_in_eoc(&panel); i++) {
        /* the encoder's parameter on the open effect's page, and where its value is; the left encoders have none */
        const param_spec_t *spec = panel_eoc_spec(panel.page, i);
        uint32_t n = i - PANEL_ENC_VALUES;
        int32_t clicks = fm1_enc_take(i);
        if (spec && clicks && panel.page == PANEL_FILTER) {
            /* FILTER: its clicks as they are, to its limits, with a rest in its middle; with OCT- held it is free, past the
             * limits and through the middle. A resonance: as any knob */
            if (n == DRONE_DJ_KNOB_FILTER) {
                dj_knob[n] = (uint8_t)panel_dj_filter_turned(dj_knob[n], clicks, (int)snap, dj_rest_ms(now_ms));
                dj_turned_ms = now_ms ? now_ms : 1u;
            } else {
                dj_knob[n] = knob_turned(i, spec, dj_knob[n], clicks, (int)snap);
            }
            drone_dj_of_knobs(dj_knob, drone_controls.dj_cut, drone_controls.dj_res);
            touched[panel.page] = (uint8_t)i;
        } else if (spec && clicks) {
            volatile uint8_t *value = panel.page == PANEL_DUCK ? &drone_controls.duck[n] : panel.page == PANEL_DELAY ? &drone_controls.delay[n]
                                    : panel.page == PANEL_COMP ? &drone_controls.comp[n] : &drone_controls.reverb[n - 1u];       /* the reverb's first encoder has no spec */
            *value = knob_turned(i, spec, *value, clicks, (int)snap);
            touched[panel.page] = (uint8_t)i;
        }
    }

    /* on the mixer's page the yellow mark is the selected channel's: with none selected, no voice has it. The kick's box has it while the kick is selected, but on the
     * play page and a disruptor's, which act on a voice */
    model.selected = (uint8_t)(panel.page == PANEL_MIXER && !mixer_selected ? DRONE_VOICES
                               : (panel.kick && panel.page != PANEL_PLAY && panel_page_dis(panel.page) < 0) || (panel.page == PANEL_SEQ && !panel.seq_which) ? PANEL_KICK_OP : selected_voice);
    model.channel = (uint8_t)mixer_selected;
    model.mixer_pick = mixer_pick;
    for (v = 0; v < PANEL_CHANNELS; v++) {      /* the five voices' channels, then the kick's */
        const mixer_channel_t *channel = strip_channel(v);
        model.post[v] = channel->post;
        for (i = 0; i < MIXER_NVALUE; i++)
            model.mixer[v][i] = channel->value[i];
    }
    for (i = 0; i < DRONE_KICK_NKNOB; i++)
        model.kick_knob[i] = drone_controls.kick.knob[i];
    for (i = 0; i < DRONE_KICK_NKNOB * KNOB_MODS; i++)
        model.kick_mod[i / KNOB_MODS][i % KNOB_MODS] = (knob_mod_t){ drone_controls.kick.knob_mod[i / KNOB_MODS][i % KNOB_MODS].from, drone_controls.kick.knob_mod[i / KNOB_MODS][i % KNOB_MODS].amount };
    model.kick_layer = panel.kick_layer;
    {   /* the sequencer as the engine has it: take what it gave, and ask again; the render gives it each call it is asked */
        drone_kickseq_view_t *view = &drone_engine.kick.seq_view;
        if (!view->wanted) {
            __asm__ volatile("" ::: "memory");  /* read it after `wanted`: the render wrote it before it cleared that */
            for (i = 0; i < KICKSEQ_NVALUE; i++)
                seq_value[i] = view->value[i];
            seq_count = view->count;
            drone_kickseq_ask(view);
        }
    }
    for (i = 0; i < KICKSEQ_NVALUE; i++) {
        model.seq_knob[i] = drone_controls.kick.seq[i];
        model.seq_value[i] = seq_value[i];
    }
    for (i = 0; i < KICKSEQ_NKNOB * KNOB_MODS; i++)
        model.seq_mod[i / KNOB_MODS][i % KNOB_MODS] = (knob_mod_t){ drone_controls.kick.seq_mod[i / KNOB_MODS][i % KNOB_MODS].from, drone_controls.kick.seq_mod[i / KNOB_MODS][i % KNOB_MODS].amount };
    model.seq_count = seq_count;
    model.seq_layer = panel.seq_layer;
    model.edit_open = panel.edit_open;
    model.edit_choice = panel.edit_choice;
    model.edit_voice = (uint8_t)selected_voice;
    model.page = panel.page;
    model.choosing = panel.choosing;
    model.touched = touched[panel.page];
    for (i = 0; i < DRONE_NPARAM; i++)
        model.param[i] = voice->param[i];
    for (i = 0; i < DRONE_LFO_NPARAM; i++)      /* the open LFO's; on another page, the first one's: not shown */
        model.lfo[i] = voice->lfo[panel_page_lfo(panel.page) >= 0 ? panel_page_lfo(panel.page) : 0][i];
    model.send = voice->send;
    model.style = (uint8_t)style_now(&play_voice[selected_voice]);  /* the one it sounds in now, with what the bank adds */
    model.freq = play_voice[selected_voice].freq;
    for (i = 0; i < PLAY_NKNOB; i++)
        model.knob[i] = play_voice[selected_voice].knob[i];
    model.layer = panel.play_layer;
    model.band_graph = (uint8_t)(panel.page == PANEL_PLAY && panel.play_layer == PANEL_PLAY_BAND_LAYER && panel_band_graph(band_turned_at, now_ms)      /* the band's layer: a design with a knob on key 3 has it as its own */
                                 && panel_voice_knob(PANEL_ENC_VALUES, PANEL_PLAY_BAND_LAYER, play_kind, play_design) == PLAY_HP);
    model.bow_source = play_voice[selected_voice].bow_source;
    for (i = 0; i < DRONE_HOWL_NPARAM; i++)
        model.howl[i] = play_voice[selected_voice].howl[i];
    model.howl_fine = play_voice[selected_voice].howl_fine;
    model.design = style_design(model.style);  /* the style's now, after play_controls: it changes with the style, never a frame apart */
    for (i = 0; i < DESIGN_SLOTS; i++)
        model.design_place[i] = play_voice[selected_voice].design_place[i];
    for (i = 0; i < 4u; i++) {                  /* the cables of the designed knobs of the layer in hand */
        int32_t slot = panel_play_design(panel_voice_knob(PANEL_ENC_VALUES + i, panel.play_layer, panel_play_kind(model.style), model.design));
        for (v = 0; v < KNOB_MODS; v++)
            model.design_mod[i][v] = slot >= 0 ? play_voice[selected_voice].design_mod[slot][v] : (knob_mod_t){ 0, 0 };
    }
    /* the MIX it sounds with up (the engine's: a designed voice's as its design sets it) and no howl, as the two are other voices' (a free one, which the next call takes, is not "full") */
    model.howl_full = (uint8_t)(drone_controls.voice[selected_voice].howl[DRONE_HOWL_MIX] && drone_howl_full(&drone_engine, selected_voice));
    for (i = 0; i < DRONE_DISRUPTORS; i++) {
        for (v = 0; v < DRONE_VOICES; v++) {
            model.dis_send[i][v] = play_voice[v].dis[i];
            model.dis_to[i][v] = play_voice[v].dis_to[i];
        }
        for (v = 0; v < DRONE_DIS_NPARAM; v++)
            model.dis[i][v] = drone_controls.dis[i][v];
    }
    for (i = 0; i < DRONE_REVERB_NPARAM; i++)
        model.reverb[i] = drone_controls.reverb[i];
    for (i = 0; i < DRONE_DELAY_NPARAM; i++)
        model.delay[i] = drone_controls.delay[i];
    for (i = 0; i < DRONE_COMP_NPARAM; i++)
        model.comp[i] = drone_controls.comp[i];
    for (i = 0; i < DRONE_DUCK_NPARAM; i++)
        model.duck[i] = drone_controls.duck[i];
    for (v = 0; v < DRONE_VOICES; v++)
        model.duck_amount[v] = mixer_duck[v];
    model.duck_held = (uint8_t)(panel.page == PANEL_MIXER && snap);       /* OCT- held in the mixer: the levels are the DUCKs */
    for (i = 0; i < DRONE_DJ_NKNOB; i++)
        model.dj[i] = dj_knob[i];
    for (v = 0; v < DRONE_VOICES; v++)          /* after the click just made, as FILTER's: a voice's level on 0 dB that a click up would not move (no OCT-: it snaps then) */
        model.level_locked |= (uint8_t)(!snap && level_encoder[v] && panel_level_locked(mixer_channels[v].value[MIXER_LEVEL], enc_rest_ms(level_encoder[v] - 1u)) ? 1u << v : 0u);
    model.dj_locked = (uint8_t)panel_dj_locked(dj_knob[DRONE_DJ_KNOB_FILTER], (int)snap, dj_rest_ms(now_ms));     /* after FILTER's click above: it is the one just made */
    if (drone_engine.out_held) {                /* the end of the chain's light: the render sets it, here it goes back to 0 */
        drone_engine.out_held = 0;
        held_at = now_ms ? now_ms : 1u;
    }
    model.limited = (uint8_t)(held_at && now_ms - held_at < MIX_LIGHT_MS);
    bank_take(now_ms);                          /* the bank: the shown LFO as the engine gave it, its cables, the selected voice's amounts */
    view_bank_take(&model, &drone_controls, &bank_shown, bank_lfo, bank_source, panel.bank_set);
    view_env_take(&model, &drone_controls, &env_seen, env_shown, panel.env_set);
    view_seq_take(&model, &drone_controls, &seqs_seen, panel.seq_which);            /* SEQ n on the SEQ page: after the kick's, which it replaces */
    view_trigger_take(&model, &bank_shown, &seqs_seen, seq_value);                   /* what the shown envelope's or LFO's TRIGGER is */
    model.env_held = (uint8_t)env_held;
    model.env_source = (uint8_t)env_source;
    model.env_used = (uint16_t)panel_env_used(play_voice, &drone_controls);
    model.vca_less = play_voice[selected_voice].vca_less;
    for (i = 0; i < KNOB_MODS; i++)
        model.vca_mod[i] = play_voice[selected_voice].vca_mod[i];
    model.fb_time = play_voice[selected_voice].fb_time;         /* its feedback cable's knobs, GLASS's white keys 3 and 4 */
    model.fb_cutoff = play_voice[selected_voice].fb_cutoff;
    model.fb_resonance = play_voice[selected_voice].fb_resonance;
    model.fb_polarity = play_voice[selected_voice].fb_polarity;
    model.fb_filter = play_voice[selected_voice].fb_filter;
    for (i = 0; i < DRONE_FB_NKNOB * KNOB_MODS; i++)
        model.fb_mod[i / KNOB_MODS][i % KNOB_MODS] = play_voice[selected_voice].fb_mod[i / KNOB_MODS][i % KNOB_MODS];
    model.amount_touched = amount_touched;
    if (!lfo_down)                              /* the key let go: the preview is over, and the next press starts without it */
        lfo_chosen_at = 0;
    model.lfo_preview = (uint8_t)panel_lfo_preview(lfo_chosen_at, now_ms);
    model.bank_used = (uint16_t)panel_bank_used(play_voice, &drone_controls);     /* the voices', the kick's, its sequencer's and the envelopes' cables */
    for (i = 0; i < PLAY_NBANKED * KNOB_MODS; i++)
        model.banked_mod[i / KNOB_MODS][i % KNOB_MODS] = play_voice[selected_voice].banked_mod[i / KNOB_MODS][i % KNOB_MODS];
    model.clock_phase = bank_now.clock_phase;   /* the beat's square: taken ten times a second it would miss beats at a fast tempo */
    model.load_percent = (uint8_t)(load_percent > 255u ? 255u : load_percent);
    model.faults = (uint8_t)((fm1_crash.magic == FM1_CRASH_MAGIC ? VIEW_CRASHED : 0) | (audio_start_error ? VIEW_NO_AUDIO : 0));
    view_show(&model);

    buttons |= panel_seq_lights(panel_button_lights(panel.page, blink_ms, panel.edit_open, transport_stopped), panel.page, panel.seq_layer);         /* a button held is lit; the ones with a use too, the open page's blinking */
    if (!panel_save_light(store_error, saved_at && now_ms - saved_at < SAVED_LIGHT_MS, blink_ms))
        buttons &= ~(1u << BTN_SAVE);           /* SAVE's says how the last save went */
    if (!panel_latch_light(panel.lfo_latched, blink_ms))
        buttons &= ~(1u << BTN_LFO);            /* LFO's blinks in assign mode, on every page */
    if (panel.page == PANEL_BANK && !lfo_key)   /* the layers' keys (they work in assign mode, not while the key is down); the one in hand's blinks */
        keys_on |= panel_layer_lights(PANEL_LAYERS_FIRST(PANEL_BANK_NSET), panel.bank_set, blink_ms);
    if (panel.page == PANEL_ENV && !lfo_key)    /* the same on the ENV page */
        keys_on |= panel_layer_lights(PANEL_LAYERS_FIRST(PANEL_ENV_NSET), panel.env_set, blink_ms);
    if (panel.page == PANEL_PLAY)
        keys_on |= panel_layer_lights(panel_voice_layers(play_kind, play_design), panel.play_layer, blink_ms);
    if (panel.page == PANEL_KICK)
        keys_on |= panel_layer_lights(PANEL_LAYERS_FIRST(PANEL_KICK_LAYERS), panel.kick_layer, blink_ms);
    if (panel.page == PANEL_SEQ)
        keys_on |= panel_layer_lights(PANEL_LAYERS_FIRST(PANEL_SEQ_LAYERS), panel.seq_layer, blink_ms);
    for (i = 0; i < NBUTTON; i++)
        if ((buttons ^ lit.buttons) >> i & 1u)
            fm1_led_key(i, buttons >> i & 1u);                  /* felucca-bsp's ids: buttons 0..13, then the notes */
    for (i = 0; i < NNOTE; i++)                 /* a key's LED: its voice is on, or it is a set's key */
        if ((keys_on ^ lit.keys_on) >> i & 1u)
            fm1_led_key(NBUTTON + i, keys_on >> i & 1u);
    lit.buttons = buttons;
    lit.keys_on = keys_on;
}

static void fm1_fault(const fm1_crash_t *c)     /* felucca-bsp calls this on a crash; the record stays in fm1_crash */
{
    (void)c;
    fm1_lcd_fill_rect(0, 0, 240, 240, RED);
    fm1_delay_ms(1500);
    fm1_reboot();
}

/* ---- the update entry: what felucca-bsp's ota.c asks of the firmware ---- */
static int update_in_staging(uint32_t off, uint32_t n) { return FL_IN(off, n, OTA_AREA, OTA_AREA + OTA_AREA_LEN); }
static uint32_t ota_now_ms(void) { return uptime_ms(); }
static void ota_idle(void) { fm1_wdt_feed(); }
static int ota_erase(uint32_t off)
{
    uint32_t took_us;
    if ((off & 0xFFFu) || !update_in_staging(off, 0x1000u))
        return -8;
    return fl_erase4k(off, &took_us);
}
static int ota_prog(uint32_t off, const void *p, uint32_t n)
{
    return update_in_staging(off, n) ? fl_write(off, p, n) : -8;
}
static int ota_fread(uint32_t off, void *p, uint32_t n) { return fl_read(off, p, n); }
static void ota_show(uint32_t step, int32_t code)   /* steps 0..8, then the result: code 1 is success */
{
    fm1_lcd_fill_rect(0, PROGRESS_Y, 240, PROGRESS_H, BLACK);
    if (step < 9u)
        fm1_lcd_fill_rect(0, PROGRESS_Y, (step > 6u ? 6u : step) * 40u, PROGRESS_H, WHITE);
    else
        fm1_lcd_fill_rect(0, PROGRESS_Y, 240, PROGRESS_H, code == 1 ? GREEN : RED);
}
static void ota_commit(const uint8_t *parm)     /* the package is checked: restart into the update loader */
{
    boot_guard_pass();
    usb_detach();
    fm1_delay_ms(30);
    fm1_enter_update(parm);
}

/* ---- the serial port ---- */
static void serial_put(char c)
{
    if (!cdc.dtr || co_w - co_r >= CO_N)        /* no one listens, or the queue is full: drop it */
        return;
    cdc_out[co_w % CO_N] = (uint8_t)c;
    RING_PUBLISH();
    co_w++;
}
static void serial_text(const char *s)
{
    while (*s)
        serial_put(*s++);
}
static void serial_hex(uint32_t v, uint32_t digits)
{
    while (digits--)
        serial_put("0123456789ABCDEF"[(v >> (4u * digits)) & 15u]);
}

static void leave_usb(void)                     /* let the text out, then go off the bus before a restart */
{
    fm1_delay_ms(30);
    usb_detach();
}

static void enter_update_mode(void)
{
    boot_guard_pass();
    serial_text("update mode\r\n");
    leave_usb();
    fm1_enter_uboot();
}

static void serial_status(uint32_t flash_id)
{
    uint32_t i, v;
    serial_text(APP_NAME " " APP_VERSION " " APP_PACKAGE_ID " flash=");
    serial_hex(flash_id, 6);
    serial_text(update_allowed ? " update=yes" : " update=NO");
    serial_text(fm1_crash.magic == FM1_CRASH_MAGIC ? " crashed-before" : "");
    serial_text(audio_start_error ? " audio=FAILED" : " audio=ok");
    serial_text(store_error ? " save=FAILED:0x" : " save=ok:0x");   /* the error (0x01 is -1), or the newest record's slot (0xFF: none) */
    serial_hex((uint32_t)(store_error ? -store_error : store_slot), 2);
    serial_text(" erase_us=0x");
    serial_hex(store_erase_us, 6);
    serial_text(" load%=0x");
    serial_hex(load_percent, 2);
    serial_text(" voices=0x");
    serial_hex(voices_sounding, 2);
    serial_text(" master=0x");
    serial_hex(drone_controls.master, 3);
    serial_text(" buttons=");
    serial_hex(fm1_in.buttons, 4);
    serial_text(" keys=");
    serial_hex(fm1_in.notes, 7);
    serial_text(" page=");
    serial_hex(panel.page, 1);
    for (v = 0; v < DRONE_VOICES; v++) {
        serial_text(v == selected_voice ? " *voice" : " voice");
        serial_text(mixer_muted >> v & 1u ? "=muted:" : "=heard:");
        for (i = 0; i < DRONE_NPARAM; i++)          /* its level and its fade, as the engine has them: the level is the fader's whole place (0.39 dB each), not the knob's place on the SQUARE curve (T-032 part 1) */
            serial_hex(drone_controls.voice[v].param[i], 2);
        serial_text(" style=");                     /* as the play page shows it: STYLE_FLOOR .. */
        serial_hex(style_now(&play_voice[v]), 1);
        serial_text(voices_resting >> v & 1u ? " rested" : "");
    }
    serial_text(mixer_muted >> MIXER_KICK & 1u ? " kick=muted" : " kick=heard");
    serial_text(kick_resting ? " rested" : "");
    serial_text(ends_resting & 2u ? " rev=rests" : " rev=runs");
    serial_text(ends_resting & 1u ? " dly=rests" : " dly=runs");
    serial_text(" duck=");                      /* the DEPTH, then the DUCK of OP1 to OP5 */
    serial_hex(drone_controls.duck[DRONE_DUCK_DEPTH], 2);
    serial_text(":");
    for (v = 0; v < DRONE_VOICES; v++)
        serial_hex(mixer_duck[v], 2);
    serial_text(transport_stopped ? " stop=1" : " stop=0");
    serial_text(" stage=");                     /* BANK, OP1 to OP5, KICK, DELAY, REVERB, END: mean then peak, 3 hex digits each, tenths of a percent */
    {
        char stage_text[DRONE_NSTAGE * SERIAL_STAGE_DIGITS];
        uint32_t stage_chars = serial_stage_hex(stage_text, stage_mean_tenths, stage_peak_tenths, DRONE_NSTAGE);
        for (i = 0; i < stage_chars; i++)
            serial_put(stage_text[i]);
    }
    serial_text(" part=");                      /* the BANK's CLEAR, LFOS, ENVS, SEQ, DUCK, PRE, then the KICK's VALUES, ENGINE, SCAN, FILTER, DRIVE, OUT: the same format */
    {
        char part_text[DRONE_NPART * SERIAL_STAGE_DIGITS];
        uint32_t part_chars = serial_stage_hex(part_text, part_mean_tenths, part_peak_tenths, DRONE_NPART);
        for (i = 0; i < part_chars; i++)
            serial_put(part_text[i]);
    }
    serial_text(" seq=");                       /* the kick's sequencer's fifteen values, STEPS .. the DICE (kickseq.h's places) */
    for (i = 0; i < KICKSEQ_NVALUE; i++)
        serial_hex(drone_controls.kick.seq[i], 2);
    serial_text(" seqs=");                      /* SEQ 1 to SEQ 12's, each its fifteen values: a way to read what W set, and to put it back (the queue holds 2048 characters, this line about 1100) */
    for (v = 0; v < DRONE_SEQS; v++)
        for (i = 0; i < KICKSEQ_NVALUE; i++)
            serial_hex(drone_controls.seq[v][i], 2);
    /* the second core: 1 it runs, then why it does not (FM1_CPU1_*: 1 a misread, 2 late, 3 barred, 4 a fault, 5 no start; 0 it runs), then 1 the render gives it a side
     * (K: 0, all on the first core); its jobs that failed; the ticks (24 a microsecond) of each side of the last call */
    serial_text(" core2=");
    serial_hex(fm1_cpu1_on, 1);
    serial_hex(fm1_cpu1_gave_up, 1);
    serial_hex(drone_engine.sides_run != 0, 1);
    serial_text(" lost=");
    serial_hex(side_jobs_failed, 2);
    serial_text(" sides=");
    serial_hex(drone_engine.side_ticks[0], 5);
    serial_hex(drone_engine.side_ticks[1], 5);
    serial_text("  (u: update mode, r: restart)\r\n");
}

/* 'c': the last crash, as felucca-bsp's record has it (fm1_irq.h; it stays over a restart and an install, not over power-off): how many, the vector, where (pc, rets), the
 * debug unit's words, the stack, the time since the start (it goes round each 179 s), the last branches, then the registers r0 to r15 and the two stacks of that crash when
 * the record still has them; and the second core's own last fault since this start (fm1_cpu1.h): where, its debug words, the jobs it refused and ran, its stack's depth */
static void serial_word(const char *name, uint32_t value)
{
    serial_text(name);
    serial_hex(value, 8);
}
static void serial_crash(void)
{
    const fm1_crash_ctx_t *ctx = &fm1_crash_ctx[fm1_crash.count % FM1_CRASH_CTX_N];
    uint32_t r;
    if (fm1_crash.magic != FM1_CRASH_MAGIC) {
        serial_text("no crash on record");
    } else {
        serial_word("crash count=", fm1_crash.count), serial_word(" vec=", fm1_crash.vec), serial_word(" pc=", fm1_crash.pc), serial_word(" rets=", fm1_crash.rets);
        serial_word(" emu=", fm1_crash.emu), serial_word(" dbg=", fm1_crash.dbg), serial_word(" sp=", fm1_crash.sp), serial_word(" psr=", fm1_crash.psr);
        serial_word(" icfg=", fm1_crash.icfg), serial_word(" up_ms=", fm1_crash.uptime_ms), serial_word(" early=", fm1_crash.early);
        serial_text(" etm=");
        for (r = 0; r < 4u; r++)
            serial_word(r ? "," : "", fm1_crash.etm[r]);
        if (ctx->count == fm1_crash.count) {
            serial_text(" r=");
            for (r = 0; r < 16u; r++)
                serial_word(r ? "," : "", ctx->r[r]);
            serial_word(" usp=", ctx->usp), serial_word(" ssp=", ctx->ssp);
        }
    }
    serial_word(" | core2 faults=", fm1_cpu1_fault.count), serial_word(" cpu=", fm1_cpu1_fault.cpu), serial_word(" dbg=", fm1_cpu1_fault.dbg);
    serial_word(" emu=", fm1_cpu1_fault.emu), serial_word(" pc=", fm1_cpu1_fault.pc), serial_word(" rets=", fm1_cpu1_fault.rets);
    serial_word(" rejected=", fm1_cpu1_mb.rejected), serial_word(" jobs=", fm1_cpu1_mb.jobs), serial_word(" stack=", fm1_cpu1_stack_used());
    serial_text("\r\n");
}

/* the status line is the answer to every command, and to any other character. A style is set as the play page's STYLE knob sets it
 * (play_style_set, then play_apply): the style it leaves keeps the voice's knobs, GAIN and LFO amounts, the new one gives its own back; its FREQ and the rest stay, and the bank's push on it stays. Only a style that the voice may have is set (style_settable:
 * OP5 is the BOW, no other voice is), so a command for voice 5, or for BOW on another voice, does nothing */
#define VALUES_PART 256u                        /* the bytes of one V command's answer */
static void serial_command(char c, uint32_t flash_id)
{
    static serial_cmd_t port;
    uint32_t a = 0, b = 0;
    switch (serial_cmd_feed(&port, c, &a, &b)) {
    case SERIAL_STYLE:
        if (style_settable(a, b)) {             /* OP1 to OP4: each has its memory */
            play_style_set(&play_voice[a], &mixer_channels[a].value[MIXER_LEVEL], style_memory[a], b);
            play_apply(a);
        }
        break;
    case SERIAL_MUTES:
        mutes_set(a & (MIXER_ALL_MUTED | MIXER_KICK_MUTED));
        break;
    case SERIAL_HIT:
        drone_controls.kick.hits++;
        break;
    case SERIAL_PLAY:                           /* one press of PLAY/STOP */
        transport_press();
        break;
    case SERIAL_CORES:                          /* the render on the first core alone, or again with the second: the same samples, for a measure of what the second one wins */
        drone_engine.sides_run = drone_engine.sides_run ? 0 : sides_on_two_cores;
        break;
    case SERIAL_DUCK:                           /* a voice's DUCK as OCT- and the level's knob sets it; 0: the DEPTH, as KNOB4 of the DUCK page */
        if (a) {
            mixer_duck[a - 1u] = (uint8_t)b;
            play_apply(a - 1u);
        } else {
            drone_controls.duck[DRONE_DUCK_DEPTH] = (uint8_t)b;
        }
        break;
    case SERIAL_SEQ:                            /* a value of the kick's sequencer, kept in its range (STEPS 1 or more), as its knob sets it */
        drone_controls.kick.seq[a] = (uint8_t)panel_seq_clicked(a, b, 0);
        break;
    case SERIAL_SEQN:                           /* a value of the kick's sequencer (a >> 4: 0) or of SEQ n, a & 15 its place: kept in its range (STEPS 1 or more), as its knob sets it */
    {
        volatile uint8_t *seq = a >> 4 ? drone_controls.seq[(a >> 4) - 1u] : drone_controls.kick.seq;
        seq[a & 15u] = (uint8_t)panel_seq_clicked(a & 15u, b, 0);
        break;
    }
    case SERIAL_VALUES:                         /* the values as SAVE would keep them now (store_values_t), a part of them: they are read, nothing is saved */
        values_move(&store_room.values, 0);
        serial_text("values ");
        serial_hex(sizeof store_room.values, 4);
        serial_text(" ");
        serial_hex(a * VALUES_PART, 4);
        serial_text(" ");
        for (b = a * VALUES_PART; b < (a + 1u) * VALUES_PART && b < sizeof store_room.values; b++)
            serial_hex(((const uint8_t *)&store_room.values)[b], 2);
        serial_text("\r\n");
        return;
    case SERIAL_WAIT:
        return;
    case SERIAL_PLAIN:
        if (c == 'u') {
            enter_update_mode();
            return;
        }
        if (c == 'r') {
            boot_guard_pass();
            serial_text("restart\r\n");
            leave_usb();
            fm1_reboot();
            return;
        }
        if (c == 'c') {
            serial_crash();
            return;
        }
        break;
    default:
        break;
    }
    serial_status(flash_id);
}

/* The second core, at power-on, before the audio and the timers and with the interrupts off: the start that works (fm1_cpu1.h). A failure of it at an earlier start bars it
 * until power-off; a new version starts with two cores again. Its result is fm1_cpu1_on: with 0 the first core renders all, as an FM-1 with one core */
static void second_core_start(void)
{
    static const char version[] = APP_VERSION;
    uint32_t build = 2166136261u, i;
    for (i = 0; i < sizeof version; i++)
        build = (build ^ (uint8_t)version[i]) * 16777619u;
    fm1_cpu1_bar_build(build);
    (void)fm1_cpu1_start();                     /* -1: it stays held, and fm1_cpu1_on says so */
}

static void app_main(void)
{
    uint32_t flash_id = fl_jedec(), healthy = 0, i, v, measured_at = 0, master_at = 0;
    /* the Puya P25Q80 (the first units) and the UC25HQ80 (newer ones): the parts fm1-base accepts with this driver */
    update_allowed = flash_id == 0x856014u || flash_id == 0xB36014u;
    if (update_allowed)
        ota_boot_cleanup();                     /* what a stopped update left in the staging area */
    for (v = 0; v < DRONE_VOICES; v++) {        /* each voice starts with its own style, at its own frequency (92, 159, 228, 292 and 360 Hz, no chord): play_voice_start */
        play_voice_start(&play_voice[v], v);
        mixer_channels[v] = mixer_channel_new();
        play_apply(v);
    }
    for (i = 0; i < DRONE_KICK_NKNOB; i++)      /* the kick at its start, its channel as a voice's */
        drone_controls.kick.knob[i] = drone_kick_spec[i].start;
    for (i = 0; i < KICKSEQ_NVALUE; i++)        /* its sequencer at its start: HITS 0, silent until HITS is turned */
        drone_controls.kick.seq[i] = kickseq_spec[i].start;
    kick_channel = mixer_channel_new();
    kick_apply();
    for (i = 0; i < DRONE_REVERB_NPARAM; i++)
        drone_controls.reverb[i] = drone_reverb_spec[i].start;
    for (i = 0; i < DRONE_DELAY_NPARAM; i++)
        drone_controls.delay[i] = drone_delay_spec[i].start;
    for (i = 0; i < DRONE_COMP_NPARAM; i++)
        drone_controls.comp[i] = drone_comp_spec[i].start;
    for (i = 0; i < DRONE_DUCK_NPARAM; i++)
        drone_controls.duck[i] = drone_duck_spec[i].start;
    for (i = 0; i < DRONE_DJ_NKNOB; i++)
        dj_knob[i] = drone_dj_knob_spec[i].start;
    drone_dj_of_knobs(dj_knob, drone_controls.dj_cut, drone_controls.dj_res);
    for (i = 0; i < DRONE_DISRUPTORS * DRONE_DIS_NPARAM; i++)
        drone_controls.dis[i / DRONE_DIS_NPARAM][i % DRONE_DIS_NPARAM] = drone_dis_spec[i / DRONE_DIS_NPARAM][i % DRONE_DIS_NPARAM].start;
    for (i = 0; i < DRONE_BANK_LFOS * DRONE_BANK_NPARAM; i++)
        drone_controls.bank[i / DRONE_BANK_NPARAM][i % DRONE_BANK_NPARAM] = drone_bank_spec[i % DRONE_BANK_NPARAM].start;
    for (i = 0; i < DRONE_ENVS * DRONE_ENV_NPARAM; i++)         /* the envelopes at their start, each from the SEQ of its number: no voice takes them yet */
        drone_controls.env[i / DRONE_ENV_NPARAM][i % DRONE_ENV_NPARAM] = (uint8_t)drone_env_start(i / DRONE_ENV_NPARAM, i % DRONE_ENV_NPARAM);
    for (i = 0; i < DRONE_SEQS * KICKSEQ_NVALUE; i++)          /* and SEQ 1 .. 12 */
        drone_controls.seq[i / KICKSEQ_NVALUE][i % KICKSEQ_NVALUE] = (uint8_t)drone_seq_start(i % KICKSEQ_NVALUE);
    drone_controls.tempo = DRONE_TEMPO_START;
    drone_controls.key.mode = 1;                /* C major: the root and the scale are 0 */
    store_load();                               /* what SAVE wrote, over the values at their start */
    drone_init(&drone_engine);
    second_core_start();
    drone_engine.sides_run = sides_on_two_cores;
    fm1_lcd_init();
    fm1_input_init();
    fm1_adc_init();
    usb_start();
    fm1_timer5_start(isr_timer5, 4);            /* above the audio: a long render does not delay the key scan */
    audio_start_error = audio_engine_bytes != sizeof drone_engine || audio_controls_bytes != sizeof drone_controls ? AUDIO_ERR_ENGINE
                        : fm1_audio_init_checked(audio_buffer, sizeof audio_buffer / sizeof audio_buffer[0],
                                                 AUDIO_HALF_WORDS, FM1_AUDIO_RATE, isr_alnk0, 3);
    screen_draw();
    fm1_guard_lock_top();
    fm1_irq_enable_all();
    interrupts_on = 1;
    fm1_lcd_backlight(1);
    for (;;) {
        uint32_t now = uptime_ms();
        fm1_wdt_feed();
        usb_retry(now);
        if (!healthy && now > HEALTHY_AFTER_MS) {
            healthy = 1;
            boot_guard_pass();
        }
        if (usb.uboot_req)                      /* the USB-MIDI command for update mode */
            enter_update_mode();
        ota_service();                          /* answers the installer's identity query */
        if (usb.ota_req) {                      /* the installer starts an update: it restarts, or fails and returns */
            usb.ota_req = 0;
            if (update_allowed)
                ota_session();
            screen_draw();
        }
        controls_show(now);
        if (now - master_at >= 20u) {           /* the MASTER knob: 0..1023 from the converter */
            int32_t knob = fm1_adc_read(FM1_ADC_MASTER);
            master_at = now;
            if (knob >= 0)
                drone_controls.master = (uint16_t)(((uint32_t)knob * DRONE_MASTER_MAX + 511u) / 1023u);
        }
        if (now - measured_at >= 250u) {        /* the load: the longest render of the last quarter second */
            uint32_t peak = render_ticks_peak;
            render_ticks_peak = 0;
            measured_at = now;
            load_percent = (peak * 100u + AUDIO_HALF_TICKS / 2u) / AUDIO_HALF_TICKS;
            stage_take();
        }
        while (ci_r != ci_w)
            serial_command((char)cdc_in[ci_r++ % CI_N], flash_id);
    }
}

extern uint32_t _data_start[], _data_end[], _data_load[], _bss_start[], _bss_end[], _rt_start[], _rt_end[], _rt_load[];

void fm1_cstart(void)                           /* felucca-bsp's crt0.S comes here */
{
    uint32_t *from, *to;
    fm1_time_init();
    fm1_wdt_arm(0x0D);
    boot_guard_check();
    fm1_irq_init();
    for (to = _bss_start; to < _bss_end; to++)
        *to = 0;
    for (from = _data_load, to = _data_start; to < _data_end;)
        *to++ = *from++;
    for (from = _rt_load, to = _rt_start; to < _rt_end;)    /* the flash driver runs from RAM */
        *to++ = *from++;
    fm1_guard_enable(FM1_GUARD_STACK | FM1_GUARD_WRITE | FM1_GUARD_BUS | FM1_GUARD_PC);
    app_main();
    for (;;)
        ;
}

/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Kevin Sint */
/* The serial port's commands, from the characters that come in one by one: S<voice 1-5><style 0-9> (the caller refuses voice 5 and style 6: style_settable), M<hex><hex>, D<0-5><hex><hex>, Q<0-E><hex><hex>, W<0-C><0-E><hex><hex>, V<hex><hex>, H, P and K.
 * No I/O here. A wrong character inside a command cancels it and is dropped, so that it is never taken for 'u' or 'r'. */
#pragma once
#include <stdint.h>

typedef enum {
    SERIAL_PLAIN,       /* no command is waiting and this character starts none: the caller's own ('u', 'r', the status) */
    SERIAL_WAIT,        /* the command needs more characters */
    SERIAL_CANCEL,      /* a wrong character: the command is gone and the character is dropped */
    SERIAL_STYLE,       /* whole: *a is the voice, 0 to 4, *b the style, 0 to 9 */
    SERIAL_MUTES,       /* whole: *a is the mask, 0 to 255 */
    SERIAL_HIT,         /* whole: one hit of the kick */
    SERIAL_DUCK,        /* whole: *a is 0 for the duck's DEPTH or a voice 1 to 5, *b the value, 0 to 127 */
    SERIAL_PLAY,        /* whole: one press of PLAY/STOP */
    SERIAL_SEQ,         /* whole: *a is a value of the kick's sequencer, 0 (STEPS) to 14 (the DICE): kickseq.h's places, *b its value, 0 to 127 */
    SERIAL_SEQN,        /* whole: *a is the sequencer (0 the kick's, 1 to 12 SEQ n) times 16 and a place 0 to 14, *b its value, 0 to 255 (the caller holds it in the place's range) */
    SERIAL_VALUES,      /* whole: *a is the part of the instrument's values to read, 0 to 255 */
    SERIAL_CORES        /* whole: the render on one core, or again on two (a measure) */
} serial_kind_t;

typedef struct {
    char letter;        /* the command waiting, or 0 */
    uint8_t digits;     /* how many of its digits came */
    uint8_t first;      /* the first one's value */
    uint8_t second;     /* the second one's value (D, Q and W only) */
    uint8_t third;      /* the third one's value (W only) */
} serial_cmd_t;

static inline void serial_cmd_init(serial_cmd_t *cmd)
{
    cmd->letter = 0;
    cmd->digits = 0;
    cmd->first = 0;
    cmd->second = 0;
    cmd->third = 0;
}

/* the value of a hex digit (either case), or -1 */
static int32_t serial_hex_digit(char c)
{
    return c >= '0' && c <= '9' ? c - '0' : c >= 'A' && c <= 'F' ? c - 'A' + 10 : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
}

/* W<n><p><hh>: n 0 to C (the kick's sequencer, SEQ 1 to SEQ 12), p 0 to E (a place of its fifteen values), hh a byte (STEPS and HITS stop at 64, so Q's 7F says them now; W still takes a whole byte, and a byte above a knob's top is kept at it). A digit past its range,
 * or not a digit, cancels it. `digits` of its four have come */
static serial_kind_t serial_seq_feed(serial_cmd_t *cmd, char c, uint32_t *a, uint32_t *b)
{
    int32_t digit = serial_hex_digit(c);
    if (digit > (cmd->digits == 0 ? 12 : cmd->digits == 1 ? 14 : 15))
        digit = -1;
    if (digit < 0) {
        serial_cmd_init(cmd);
        return SERIAL_CANCEL;
    }
    if (cmd->digits == 0)
        cmd->first = (uint8_t)digit;
    else if (cmd->digits == 1)
        cmd->second = (uint8_t)digit;
    else if (cmd->digits == 2)
        cmd->third = (uint8_t)digit;
    if (cmd->digits < 3) {
        cmd->digits++;
        return SERIAL_WAIT;
    }
    *a = (uint32_t)cmd->first << 4 | cmd->second;
    *b = (uint32_t)cmd->third << 4 | (uint32_t)digit;
    serial_cmd_init(cmd);
    return SERIAL_SEQN;
}

static serial_kind_t serial_cmd_feed(serial_cmd_t *cmd, char c, uint32_t *a, uint32_t *b)
{
    int32_t digit;
    if (cmd->letter == 'W')
        return serial_seq_feed(cmd, c, a, b);
    if (!cmd->letter) {
        if (c != 'S' && c != 'M' && c != 'H' && c != 'D' && c != 'Q' && c != 'P' && c != 'V' && c != 'K' && c != 'W')
            return SERIAL_PLAIN;
        if (c == 'H')
            return SERIAL_HIT;
        if (c == 'P')
            return SERIAL_PLAY;
        if (c == 'K')
            return SERIAL_CORES;
        cmd->letter = c;
        cmd->digits = 0;
        return SERIAL_WAIT;
    }
    if (cmd->letter == 'S')
        digit = cmd->digits == 0 ? (c >= '1' && c <= '5' ? c - '1' : -1) : (c >= '0' && c <= '9' ? c - '0' : -1);
    else if ((cmd->letter == 'D' || cmd->letter == 'Q') && cmd->digits < 2) {      /* the target (D: 0 to 5; Q: 0 to E), then the value's first digit: 0 to 7, the value is 127 at most */
        digit = serial_hex_digit(c);
        if (digit > (cmd->digits == 0 ? (cmd->letter == 'D' ? 5 : 14) : 7))
            digit = -1;
    } else
        digit = serial_hex_digit(c);
    if (digit < 0) {
        serial_cmd_init(cmd);
        return SERIAL_CANCEL;
    }
    if (cmd->digits == 0) {
        cmd->first = (uint8_t)digit;
        cmd->digits = 1;
        return SERIAL_WAIT;
    }
    if ((cmd->letter == 'D' || cmd->letter == 'Q') && cmd->digits == 1) {
        cmd->second = (uint8_t)digit;
        cmd->digits = 2;
        return SERIAL_WAIT;
    }
    if (cmd->letter == 'D' || cmd->letter == 'Q')
        *a = cmd->first, *b = (uint32_t)cmd->second << 4 | (uint32_t)digit;
    else
        *a = cmd->letter == 'S' ? cmd->first : (uint32_t)cmd->first << 4 | (uint32_t)digit;
    if (cmd->letter != 'D' && cmd->letter != 'Q')
        *b = cmd->letter == 'S' ? (uint32_t)digit : 0u;
    c = cmd->letter;
    serial_cmd_init(cmd);
    return c == 'S' ? SERIAL_STYLE : c == 'D' ? SERIAL_DUCK : c == 'Q' ? SERIAL_SEQ : c == 'V' ? SERIAL_VALUES : SERIAL_MUTES;
}

/* the status line's stage= field: for each of `count` stages three hex digits of its mean and three of its peak (tenths of a percent of a call's time),
 * 0xFFF at most. Writes SERIAL_STAGE_DIGITS characters a stage into `text` (no end 0), and gives how many */
#define SERIAL_STAGE_DIGITS 6u
static uint32_t serial_stage_hex(char *text, const uint32_t *mean, const uint32_t *peak, uint32_t count)
{
    uint32_t n, d, at = 0;
    for (n = 0; n < count; n++) {
        uint32_t pair[2];
        pair[0] = mean[n] > 0xFFFu ? 0xFFFu : mean[n];
        pair[1] = peak[n] > 0xFFFu ? 0xFFFu : peak[n];
        for (d = 0; d < 2u; d++) {
            text[at++] = "0123456789ABCDEF"[pair[d] >> 8];
            text[at++] = "0123456789ABCDEF"[pair[d] >> 4 & 15u];
            text[at++] = "0123456789ABCDEF"[pair[d] & 15u];
        }
    }
    return at;
}

/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Kevin Sint */
/* The serial port's commands: S<voice><style>, M<hex><hex>, D<0-5><hex><hex>, Q<0-E><hex><hex>, W<0-C><0-E><hex><hex>, H. A whole command comes out at its last character; a wrong
 * character cancels it and is dropped (it is never 'u' or 'r'); with no command waiting a character is plain. */
#include <stdio.h>
#include <string.h>
#include "serial_cmd.h"
#include "style.h"

static int failed;
static void check(const char *what, int ok)
{
    if (!ok) {
        printf("FAIL: %s\n", what);
        failed = 1;
    }
}

/* feed a text; the kind of the last character's answer, the numbers in a and b */
static serial_cmd_t port;
static serial_kind_t feed(const char *text, uint32_t *a, uint32_t *b)
{
    serial_kind_t kind = SERIAL_PLAIN;
    for (; *text; text++)
        kind = serial_cmd_feed(&port, *text, a, b);
    return kind;
}

int main(void)
{
    uint32_t a = 99, b = 99;
    serial_cmd_init(&port);
    check("S: voice and style, whole", feed("S39", &a, &b) == SERIAL_STYLE && a == 2 && b == 9);
    check("S: the first voice and the first style", feed("S10", &a, &b) == SERIAL_STYLE && a == 0 && b == 0);
    check("S: the fifth voice", feed("S53", &a, &b) == SERIAL_STYLE && a == 4 && b == 3);
    {   /* what main.c's serial_command does with a whole S command: style_settable. The parse gives the numbers as ever; OP5 is the BOW, and no other voice is */
        uint32_t voice, style, ok = 1;
        for (voice = 0; voice < DRONE_VOICES; voice++)
            for (style = 0; style < 10u; style++) {
                char text[4] = { 'S', (char)('1' + voice), (char)('0' + style), 0 };
                int whole = feed(text, &a, &b) == SERIAL_STYLE && a == voice && b == style;
                ok &= whole && style_settable(a, b) == (voice != 4u && style != 6u);
            }
        check("S: voice 5 is refused with any style, BOW (6) is refused on voices 1 to 4, every other style is taken on voices 1 to 4", ok && STYLE_BOW == 6 && DRONE_STRING_VOICE == 4u);
        check("S: the refused ones still come whole, so that the status line answers", feed("S16", &a, &b) == SERIAL_STYLE && !style_settable(a, b)
              && feed("S56", &a, &b) == SERIAL_STYLE && !style_settable(a, b) && feed("S50", &a, &b) == SERIAL_STYLE && !style_settable(a, b));
    }
    check("V: the part of the values to read, two hex digits, whole; a wrong one cancels it", feed("V00", &a, &b) == SERIAL_VALUES && a == 0
          && feed("V1f", &a, &b) == SERIAL_VALUES && a == 0x1F && feed("V", &a, &b) == SERIAL_WAIT && feed("u", &a, &b) == SERIAL_CANCEL && feed("V1", &a, &b) == SERIAL_WAIT
          && feed("r", &a, &b) == SERIAL_CANCEL && feed("M3F", &a, &b) == SERIAL_MUTES && a == 0x3F);
    check("S: waiting after its letter and after its voice", feed("S", &a, &b) == SERIAL_WAIT && feed("3", &a, &b) == SERIAL_WAIT);
    check("S: ... and whole at the style", feed("4", &a, &b) == SERIAL_STYLE && a == 2 && b == 4);
    check("S: voice 0 cancels", feed("S0", &a, &b) == SERIAL_CANCEL);
    check("S: voice 6 cancels", feed("S6", &a, &b) == SERIAL_CANCEL);
    check("S: a letter for the voice cancels", feed("Sx", &a, &b) == SERIAL_CANCEL);
    check("S: a bad style cancels", feed("S1a", &a, &b) == SERIAL_CANCEL && feed("S1:", &a, &b) == SERIAL_CANCEL);
    check("M: two digits, whole", feed("M3F", &a, &b) == SERIAL_MUTES && a == 0x3F);
    check("M: lower case", feed("M1c", &a, &b) == SERIAL_MUTES && a == 0x1C && feed("Maf", &a, &b) == SERIAL_MUTES && a == 0xAF);
    check("M: no mutes", feed("M00", &a, &b) == SERIAL_MUTES && a == 0);
    check("M: waiting after its letter and its first digit", feed("M", &a, &b) == SERIAL_WAIT && feed("2", &a, &b) == SERIAL_WAIT);
    check("M: ... whole at the second", feed("1", &a, &b) == SERIAL_MUTES && a == 0x21);
    check("M: a bad first digit cancels", feed("Mg", &a, &b) == SERIAL_CANCEL);
    check("M: a bad second digit cancels", feed("M1G", &a, &b) == SERIAL_CANCEL);
    check("H: whole at once", feed("H", &a, &b) == SERIAL_HIT);
    check("P: whole at once", feed("P", &a, &b) == SERIAL_PLAY);
    check("K: whole at once", feed("K", &a, &b) == SERIAL_CORES);
    check("K inside another command cancels it, and is no command then", feed("M", &a, &b) == SERIAL_WAIT && feed("K", &a, &b) == SERIAL_CANCEL && feed("?", &a, &b) == SERIAL_PLAIN);
    check("P inside a waiting command cancels it and is dropped, and 'u' and 'r' are still plain", feed("S1P", &a, &b) == SERIAL_CANCEL && feed("MP", &a, &b) == SERIAL_CANCEL
          && feed("D0P", &a, &b) == SERIAL_CANCEL && feed("u", &a, &b) == SERIAL_PLAIN && feed("r", &a, &b) == SERIAL_PLAIN);
    check("a cancelled command, then a good one", feed("S6", &a, &b) == SERIAL_CANCEL && feed("S23", &a, &b) == SERIAL_STYLE && a == 1 && b == 3);
    check("'u' and 'r' inside a waiting command are dropped", feed("Su", &a, &b) == SERIAL_CANCEL && feed("Mr", &a, &b) == SERIAL_CANCEL
          && feed("S1r", &a, &b) == SERIAL_CANCEL && feed("M1u", &a, &b) == SERIAL_CANCEL);
    check("after a cancel, 'u' and 'r' are plain again", feed("u", &a, &b) == SERIAL_PLAIN && feed("r", &a, &b) == SERIAL_PLAIN);
    check("a command letter inside a waiting command cancels it, no new command", feed("SH", &a, &b) == SERIAL_CANCEL && feed("S", &a, &b) == SERIAL_WAIT
          && feed("1", &a, &b) == SERIAL_WAIT && feed("M", &a, &b) == SERIAL_CANCEL && feed("H", &a, &b) == SERIAL_HIT);
    check("characters between commands are plain", feed("?", &a, &b) == SERIAL_PLAIN && feed("\r", &a, &b) == SERIAL_PLAIN && feed("s", &a, &b) == SERIAL_PLAIN
          && feed("h", &a, &b) == SERIAL_PLAIN && feed("S11", &a, &b) == SERIAL_STYLE && feed("\n", &a, &b) == SERIAL_PLAIN);
    check("D: the depth, 7F and 00", feed("D07F", &a, &b) == SERIAL_DUCK && a == 0 && b == 0x7F && feed("D000", &a, &b) == SERIAL_DUCK && a == 0 && b == 0);
    check("D: voices 1 to 5 with a value", feed("D11F", &a, &b) == SERIAL_DUCK && a == 1 && b == 0x1F && feed("D250", &a, &b) == SERIAL_DUCK && a == 2 && b == 0x50
          && feed("D40c", &a, &b) == SERIAL_DUCK && a == 4 && b == 0x0C
          && feed("D57f", &a, &b) == SERIAL_DUCK && a == 5 && b == 0x7F);
    check("D: waiting after its letter, its target and its first digit", feed("D", &a, &b) == SERIAL_WAIT && feed("2", &a, &b) == SERIAL_WAIT
          && feed("4", &a, &b) == SERIAL_WAIT && feed("B", &a, &b) == SERIAL_DUCK && a == 2 && b == 0x4B);
    check("D: target 6 cancels", feed("D6", &a, &b) == SERIAL_CANCEL);
    check("D: a value above 7F cancels at its first digit", feed("D18", &a, &b) == SERIAL_CANCEL && feed("D1F", &a, &b) == SERIAL_CANCEL);
    check("D: a wrong character cancels, and 'u' and 'r' are dropped", feed("Dx", &a, &b) == SERIAL_CANCEL && feed("D1g", &a, &b) == SERIAL_CANCEL
          && feed("D12z", &a, &b) == SERIAL_CANCEL && feed("D1u", &a, &b) == SERIAL_CANCEL && feed("D12r", &a, &b) == SERIAL_CANCEL
          && feed("u", &a, &b) == SERIAL_PLAIN && feed("r", &a, &b) == SERIAL_PLAIN);
    check("D: a fourth digit is plain, no command waits", feed("D1", &a, &b) == SERIAL_WAIT && feed("2", &a, &b) == SERIAL_WAIT
          && feed("3", &a, &b) == SERIAL_DUCK && feed("4", &a, &b) == SERIAL_PLAIN);
    check("Q: a sequencer value, 0 to E, and its value, 00 to 7F", feed("Q004", &a, &b) == SERIAL_SEQ && a == 0 && b == 0x04
          && feed("QE7F", &a, &b) == SERIAL_SEQ && a == 0xE && b == 0x7F && feed("Qb10", &a, &b) == SERIAL_SEQ && a == 0xB && b == 0x10
          && feed("Q30a", &a, &b) == SERIAL_SEQ && a == 3 && b == 0x0A);
    check("Q: waiting after its letter, its value's number and its first digit", feed("Q", &a, &b) == SERIAL_WAIT && feed("8", &a, &b) == SERIAL_WAIT
          && feed("0", &a, &b) == SERIAL_WAIT && feed("C", &a, &b) == SERIAL_SEQ && a == 8 && b == 0x0C);
    check("Q: number F (past the DICE) cancels, and a value above 7F cancels at its first digit", feed("QF", &a, &b) == SERIAL_CANCEL
          && feed("Q08", &a, &b) == SERIAL_CANCEL && feed("Q0F", &a, &b) == SERIAL_CANCEL);
    check("Q: a wrong character cancels, and 'u' and 'r' are dropped", feed("Qx", &a, &b) == SERIAL_CANCEL && feed("Q1g", &a, &b) == SERIAL_CANCEL
          && feed("Q12z", &a, &b) == SERIAL_CANCEL && feed("Qu", &a, &b) == SERIAL_CANCEL && feed("Q1r", &a, &b) == SERIAL_CANCEL
          && feed("u", &a, &b) == SERIAL_PLAIN && feed("r", &a, &b) == SERIAL_PLAIN);
    check("Q: a fourth digit is plain, no command waits", feed("Q12", &a, &b) == SERIAL_WAIT && feed("3", &a, &b) == SERIAL_SEQ && feed("4", &a, &b) == SERIAL_PLAIN);
    check("W: a value of a sequencer, the kick's (0) or SEQ 1 to SEQ 12 (1 to C), then the place 0 to E and the value 00 to FF: whole at its last digit; a is the sequencer and the place, b the value",
          feed("W00 ", &a, &b) == SERIAL_CANCEL && feed("W0004", &a, &b) == SERIAL_SEQN && a == 0x00 && b == 0x04 && feed("W12", &a, &b) == SERIAL_WAIT && feed("8", &a, &b) == SERIAL_WAIT
          && feed("0", &a, &b) == SERIAL_SEQN && a == 0x12 && b == 0x80 && feed("WC0E", &a, &b) == SERIAL_WAIT && feed("F", &a, &b) == SERIAL_SEQN && a == 0xC0 && b == 0xEF);
    check("W: SEQ 12, place E, value FF; SEQ 1, place 0, value 80 (128: STEPS and HITS go to 128, which Q cannot say); lower case",
          feed("WCEF", &a, &b) == SERIAL_WAIT && feed("F", &a, &b) == SERIAL_SEQN && a == 0xCE && b == 0xFF && feed("W1080", &a, &b) == SERIAL_SEQN
          && a == 0x10 && b == 0x80 && feed("wa", &a, &b) == SERIAL_PLAIN && feed("w", &a, &b) == SERIAL_PLAIN);
    check("W: waiting after its letter, its sequencer, its place and its first value digit", feed("W", &a, &b) == SERIAL_WAIT && feed("4", &a, &b) == SERIAL_WAIT && feed("9", &a, &b) == SERIAL_WAIT
          && feed("a", &a, &b) == SERIAL_WAIT && feed("b", &a, &b) == SERIAL_SEQN && a == 0x49 && b == 0xAB);
    check("W: a sequencer past SEQ 12 (D, F) cancels; a place past the DICE (F) cancels", feed("WD", &a, &b) == SERIAL_CANCEL && feed("WF", &a, &b) == SERIAL_CANCEL
          && feed("W0F", &a, &b) == SERIAL_CANCEL && feed("WCF", &a, &b) == SERIAL_CANCEL);
    check("W: a wrong character cancels, at each place, and 'u' and 'r' are dropped, never plain",
          feed("Wx", &a, &b) == SERIAL_CANCEL && feed("W1g", &a, &b) == SERIAL_CANCEL && feed("W10g", &a, &b) == SERIAL_CANCEL && feed("W108z", &a, &b) == SERIAL_CANCEL
          && feed("Wu", &a, &b) == SERIAL_CANCEL && feed("W1r", &a, &b) == SERIAL_CANCEL && feed("W10u", &a, &b) == SERIAL_CANCEL && feed("W108r", &a, &b) == SERIAL_CANCEL
          && feed("u", &a, &b) == SERIAL_PLAIN && feed("r", &a, &b) == SERIAL_PLAIN);
    check("W: a command letter inside it cancels it, no new command; a fifth character is plain, no command waits",
          feed("W1H", &a, &b) == SERIAL_CANCEL && feed("W10M", &a, &b) == SERIAL_CANCEL && feed("H", &a, &b) == SERIAL_HIT && feed("W1012", &a, &b) == SERIAL_SEQN && feed("3", &a, &b) == SERIAL_PLAIN);
    check("W is new: Q, D and S still take what they took (Q: a value to 7F only)", feed("Q9", &a, &b) == SERIAL_WAIT && feed("12", &a, &b) == SERIAL_SEQ && a == 9 && b == 0x12
          && feed("Q08", &a, &b) == SERIAL_CANCEL && feed("D17F", &a, &b) == SERIAL_DUCK && feed("S39", &a, &b) == SERIAL_STYLE);
    {   /* the status line's stage= field: for each stage, three hex digits of its mean, three of its peak, in the order given; above 0xFFF is 0xFFF */
        static const uint32_t mean[3] = { 0, 0x123, 5000 }, peak[3] = { 1000, 0xFFF, 0x1000 };
        char text[3 * SERIAL_STAGE_DIGITS + 1];
        uint32_t n = serial_stage_hex(text, mean, peak, 3);
        text[n] = 0;
        check("stage=: three hex digits of the mean and three of the peak for each stage, in order, and the count of characters",
              SERIAL_STAGE_DIGITS == 6u && n == 18u && !strcmp(text, "0003E8123FFFFFFFFF"));
        check("stage=: a value above 0xFFF is 0xFFF (a peak of 0x1000, a mean of 5000)", !strcmp(text + 12, "FFFFFF"));
    }
    {   /* the status line's part= field is the same format for the twelve parts (BANK 6, KICK 6): 72 characters, in the order given */
        uint32_t mean[12], peak[12], n, at;
        char text[12 * SERIAL_STAGE_DIGITS + 1];
        int in_order = 1;
        for (n = 0; n < 12u; n++) {
            mean[n] = 0x100u + n;
            peak[n] = 0x200u + 2u * n;
        }
        at = serial_stage_hex(text, mean, peak, 12);
        text[at] = 0;
        for (n = 0; n < 12u; n++) {
            char one[7];
            snprintf(one, sizeof one, "%03X%03X", (unsigned)mean[n], (unsigned)peak[n]);
            in_order &= !strncmp(text + n * SERIAL_STAGE_DIGITS, one, SERIAL_STAGE_DIGITS);
        }
        check("part=: 72 characters for the twelve parts, three hex digits of the mean then three of the peak, in order", at == 72u && in_order);
    }
    if (failed)
        return 1;
    printf("serial_test: ok\n");
    return 0;
}

/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Kevin Sint */
/* The words under the knobs' dials: four letters at most, A to Z and 1 to 5.
 * To change a word, change the one at the right. The value line keeps the full name: FDBK under the knob, "FEEDBACK 50%" when it is turned.
 * A name that is not here has four letters or less, and is its own word. A name that two pages have (SHAPE, STEPS) has the same word on both. */
#pragma once
#include <stdint.h>

static const char *const label_short[][2] = {
    /* as other instruments have them (Elektron's Digitone, Syntakt and Tonverk; CUT: Dirtywave's M8 and Mutable Instruments' Shruthi) */
    { "BRIGHT",   "BRIT" },
    { "CLICK",    "CLIK" },
    { "CUTOFF",   "CUT"  },
    { "DRIVE",    "DRV"  },
    { "FEEDBACK", "FDBK" },
    { "LEVEL",    "LEV"  },
    { "POSITION", "POS"  },
    { "RANGE",    "RNG"  },
    { "SHAPE",    "SHAP" },
    { "SHIFT",    "SHFT" },
    { "SPEED",    "SPD"  },
    { "TEMPO",    "BPM"  },
    { "WIDTH",    "WDTH" },

    /* an envelope's, as Elektron's and the M8's (ATK, SUS, REL; DECAY is DCY, its consonants, as the others here) */
    { "ATTACK",   "ATK"  },
    { "DECAY",    "DCY"  },
    { "RELEASE",  "REL"  },
    { "SUSTAIN",  "SUS"  },
    { "ATK CURVE", "ACRV" },                    /* each stage's curve, and the trigger's (2026-12-18, local/specs/env_triggers.md) */
    { "DCY CURVE", "DCRV" },
    { "REL CURVE", "RCRV" },
    { "TRIGGER",  "TRGR" },
    { "THRESH",   "THRS" },
    { "SLOPE",    "SLP"  },

    /* cut the same way: no common word was found */
    { "BOUNCE",   "BNCE" },
    { "BRANCHES", "BRCH" },     /* a sequencer's (2026-12-19, local/specs/seq_branches_mapping.md) */
    { "C.FREQ",   "CFRQ" },     /* the BOW's COMB FREQ */
    { "CURVE",    "CURV" },
    { "CYCLES",   "CYCL" },     /* a sequencer's gate curve's turns */
    { "DEPTH",    "DPTH" },     /* and how far it moves the gate */
    { "DETUNE",   "DTUN" },     /* the howl's */
    { "DRIFT",    "DRFT" },
    { "L SHIFT",  "LSHF" },     /* the LFO's loop shift */
    { "OFFSET",   "OFST" },
    { "PHASE",    "PHAS" },
    { "PITCH",    "PTCH" },     /* the howl's */
    { "POINT",    "PNT"  },
    { "PRESS",    "PRES" },
    { "SCALE",    "SCAL" },
    { "STEPS",    "STEP" },
    { "STRUCT",   "STRC" },
    { "TEXTURE",  "TXTR" },
    { "TRIGS",    "TRIG" },
};

static const char *label_of(const char *name)   /* the word for a knob's full name */
{
    uint32_t i, c;
    for (i = 0; i < sizeof label_short / sizeof label_short[0]; i++) {
        for (c = 0; name[c] && name[c] == label_short[i][0][c]; c++)
            ;
        if (name[c] == label_short[i][0][c])
            return label_short[i][1];
    }
    return name;
}

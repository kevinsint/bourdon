/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Kevin Sint */
/* The sound engine that the audio interrupt runs (drone.h), all of it in RAM: its code and its tables (app/app.ld puts this file's .text and .rodata into .ram_text,
 * which the start copies from the flash). Code in the flash runs through the chip's cache, which the screen's code and the second core fill with their own: measured on
 * Kevin's FM-1 (2026-12-17), the same engine on the same patch took 85 % of the time from the flash and 72 % from RAM, to the same samples. app/main.c has the engine too,
 * in the flash, for all that is not the render (the start, the screen, the knobs), and for the second core's side of a call: only the first core runs this file's code
 * (sides_on_two_cores in main.c says why).
 * Nothing here may call into the flash: it is out of a call's range from RAM, and scripts/compile.sh stops the build when this file's object asks for a symbol from
 * outside. So it has its own memset and memcpy, felucca-bsp's by other names: the compiler calls the two for a struct's copy, and compile.sh gives those calls these
 * names of the same length in the object (this toolchain's objcopy cannot do it, and its assembler does not give back the compiler's own code from its text). */
#include <stdint.h>
#define memset ramset
#define memcpy ramcpy
#define memcmp ramcmp
#include "libc.c"
#undef memset
#undef memcpy
#undef memcmp
#include "fm1_time.h"
#include "params.h"
#define DRONE_STAGE_NOW() fm1_ticks()           /* as app/main.c: the engine times its stages in the processor's ticks */
#include "drone.h"
#include "audio.h"

const uint32_t audio_engine_bytes = sizeof(drone_t), audio_controls_bytes = sizeof(drone_controls_t);

void audio_render(drone_t *d, const drone_controls_t *c, int32_t *out)
{
    drone_render(d, c, out, DRONE_BLOCK_FRAMES);
}

void audio_side(drone_t *d, const drone_controls_t *c, uint32_t which)
{
    drone_play_side(d, c, which, DRONE_BLOCK_FRAMES);
}


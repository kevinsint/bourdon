/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Kevin Sint */
/* What app/main.c calls of the sound engine that runs from RAM (app/audio.c). The flash is out of a call's range from RAM and RAM from the flash, so main.c calls these
 * through a pointer (FL_FAR). Include it after drone.h. */
#pragma once
#include <stdint.h>

extern const uint32_t audio_engine_bytes, audio_controls_bytes;    /* sizeof(drone_t) and sizeof(drone_controls_t) as app/audio.c has them: main.c's must be the same */
/* each of them for DRONE_BLOCK_FRAMES frames, the only length that the audio interrupt asks for: the engine's frame loops are built for it */
void audio_render(drone_t *d, const drone_controls_t *c, int32_t *out);     /* drone_render */
void audio_side(drone_t *d, const drone_controls_t *c, uint32_t which);     /* drone_play_side: one side of the call that the engine is in (from its sides_run) */

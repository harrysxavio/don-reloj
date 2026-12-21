#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define DON_TTS_MAX_INPUT_BYTES 1600u
#define DON_TTS_SAMPLE_RATE 16000u
#define DON_TTS_CHUNK_SAMPLES 128u

/* Call only from the serialized audio worker. This is synchronous and each
 * mono signed PCM16 chunk is only valid for the duration of the callback.
 * Returning false from sink or true from cancel halts immediately. Invalid,
 * empty, oversized, cancelled or partially written speech returns false. */
bool don_tts_render(const char *utf8,
                    bool (*sink)(const int16_t *mono, size_t count, void *context),
                    void *context, bool (*cancel)(void));

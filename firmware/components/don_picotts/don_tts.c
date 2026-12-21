/* Don integration of PicoTTS. Engine and resource loading are separately
 * attributed in THIRD_PARTY.md and pico/lib/NOTICE. */
#include "don_tts.h"
#include "picoapi.h"
#include "picoos.h"
#include "esp_picorsrc.h"
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#ifdef ESP_PLATFORM
#include "esp_heap_caps.h"
#include "esp_log.h"
#endif

#define DON_PICO_ARENA_SIZE 1100000u

/* ESP-IDF generates symbols from the basename when embedding files. */
extern const uint8_t ta_data[] asm("_binary_es_ES_ta_bin_start");
extern const uint8_t sg_data[] asm("_binary_es_ES_zl0_sg_bin_start");

/* Adapted from DiUS esp_picotts.c at 4ff04375, Apache-2.0.
 * The signal generator depends on this approximation's error on Xtensa. */
picoos_double picoos_quick_exp(const picoos_double y)
{
    const int32_t hi = (int32_t)(1512775.3951951856938 * y) + 1072632447;
    const uint64_t bits = (uint64_t)(uint32_t)hi << 32;
    picoos_double value;
    memcpy(&value, &bits, sizeof(value));
    return value;
}

static void *arena_alloc(void)
{
#ifdef ESP_PLATFORM
    return heap_caps_malloc(DON_PICO_ARENA_SIZE, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
#else
    return malloc(DON_PICO_ARENA_SIZE);
#endif
}

static bool clean_text(const char *utf8, char *out, size_t *len)
{
    if (!utf8) return false;
    const size_t chars = strnlen(utf8, DON_TTS_MAX_INPUT_BYTES + 1);
    if (!chars || chars > DON_TTS_MAX_INPUT_BYTES) return false;
    bool nonspace = false;
    for (size_t i = 0; i < chars; ++i) {
        const uint8_t c = (uint8_t)utf8[i];
        /* Never let untrusted alert text inject Pico markup such as <pitch>.
         * Also remove terminal/control bytes instead of speaking them. */
        const char out_ch = (c == '<' || c == '>' || c < 32 || c == 127) ? ' ' : (char)c;
        out[i] = out_ch;
        if (out_ch != ' ') nonspace = true;
    }
    out[chars] = '\0';
    *len = chars + 1;
    return nonspace;
}

bool don_tts_render(const char *utf8,
                    bool (*sink)(const int16_t *mono, size_t count, void *context),
                    void *context, bool (*cancel)(void))
{
    if (!sink || (cancel && cancel())) return false;
    char *text = malloc(DON_TTS_MAX_INPUT_BYTES + 1);
    if (!text) return false;
    size_t length = 0;
    if (!clean_text(utf8, text, &length)) {
        free(text);
        return false;
    }
    void *arena = arena_alloc();
    if (!arena) {
        free(text);
        return false;
    }
    pico_System system = NULL;
    pico_Resource ta = NULL, sg = NULL;
    pico_Engine engine = NULL;
    bool voice_created = false, delivered = false, ok = false;
    const pico_Char voice[] = "DonSpanish";
    pico_Retstring resource_name;
    int err = pico_initialize(arena, DON_PICO_ARENA_SIZE, &system);
    if (err != PICO_OK) goto done;
    err = esp_pico_loadResource(system, ta_data, &ta);
    if (err != PICO_OK) goto done;
    err = esp_pico_loadResource(system, sg_data, &sg);
    if (err != PICO_OK) goto done;
    err = pico_createVoiceDefinition(system, voice);
    if (err != PICO_OK) goto done;
    voice_created = true;
    err = pico_getResourceName(system, ta, resource_name);
    if (err != PICO_OK) goto done;
    err = pico_addResourceToVoiceDefinition(system, voice, (const pico_Char *)resource_name);
    if (err != PICO_OK) goto done;
    err = pico_getResourceName(system, sg, resource_name);
    if (err != PICO_OK) goto done;
    err = pico_addResourceToVoiceDefinition(system, voice, (const pico_Char *)resource_name);
    if (err != PICO_OK) goto done;
    err = pico_newEngine(system, voice, &engine);
    if (err != PICO_OK) goto done;

    size_t pos = 0;
    while (pos < length) {
        if (cancel && cancel()) goto done;
        pico_Int16 consumed = 0;
        err = pico_putTextUtf8(engine, (const pico_Char *)text + pos,
                              (pico_Int16)(length - pos), &consumed);
        if (err != PICO_OK || consumed < 0 || (size_t)consumed > length - pos) goto done;
        pos += (size_t)consumed;

        int step;
        bool produced = false;
        /* Bound consecutive calls without either data or an idle result.
         * Normal operation provides samples very frequently. */
        unsigned dry_steps = 0;
        do {
            if (cancel && cancel()) goto done;
            int16_t pcm[DON_TTS_CHUNK_SAMPLES];
            pico_Int16 bytes = 0, type = 0;
            step = pico_getData(engine, pcm, sizeof(pcm), &bytes, &type);
            if (step != PICO_STEP_IDLE && step != PICO_STEP_BUSY) { err = step; goto done; }
            if (bytes < 0 || bytes > (pico_Int16)sizeof(pcm) || (bytes & 1)) goto done;
            if (bytes) {
                if (type != PICO_DATA_PCM_16BIT || !sink(pcm, (size_t)bytes / 2, context)) goto done;
                delivered = produced = true;
                dry_steps = 0;
            } else if (++dry_steps == 4096u) {
                goto done;
            }
        } while (step == PICO_STEP_BUSY);
        if (!consumed && !produced) goto done;
    }
    ok = delivered;

done:
#ifdef ESP_PLATFORM
    if (err != PICO_OK) ESP_LOGW("don_tts", "Fallo de sintesis (%d)", err);
#endif
    if (engine) pico_disposeEngine(system, &engine);
    if (voice_created) pico_releaseVoiceDefinition(system, voice);
    if (sg) esp_pico_unloadResource(system, &sg);
    if (ta) esp_pico_unloadResource(system, &ta);
    if (system) pico_terminate(&system);
    free(arena);
    free(text);
    return ok;
}

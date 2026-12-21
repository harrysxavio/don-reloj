#include "don_tts.h"
#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

typedef struct { size_t count, nonzero, calls; FILE *output; } stats_t;
static bool stopped;
static bool cancel(void) { return stopped; }
static bool write_samples(const int16_t *samples, size_t size, void *ptr) {
    stats_t *s = ptr;
    assert(size > 0 && size <= DON_TTS_CHUNK_SAMPLES);
    if (s->output) assert(fwrite(samples, sizeof(*samples), size, s->output) == size);
    s->count += size;
    for (size_t i=0;i<size;i++) if (samples[i]) s->nonzero++;
    s->calls++;
    return true;
}
static bool refuse(const int16_t *samples, size_t size, void *ptr) {
    write_samples(samples, size, ptr);
    return false;
}
static bool cancel_on_first(const int16_t *samples, size_t size, void *ptr) {
    write_samples(samples, size, ptr);
    stopped = true;
    return true;
}
int main(int argc, char **argv) {
    const char *sample = "La revisión es a las ocho y quince. Hay dos tareas pendientes en Power Automate.";
    stats_t s = {.output=argc>1?fopen(argv[1],"wb"):NULL};
    assert(!don_tts_render(NULL, write_samples, &s, cancel));
    assert(!don_tts_render("", write_samples, &s, cancel));
    assert(!don_tts_render(" \t\n<>", write_samples, &s, cancel));
    char long_input[DON_TTS_MAX_INPUT_BYTES + 4];
    memset(long_input, 'a',sizeof(long_input)); long_input[sizeof(long_input)-1]=0;
    assert(!don_tts_render(long_input, write_samples, &s, cancel));
    assert(!don_tts_render(sample, NULL, &s, cancel));
    assert(s.count==0 && s.calls==0);
    assert(don_tts_render(sample, write_samples, &s, cancel));
    assert(s.count > 16000 && s.nonzero > s.count/10);
    if (s.output) assert(!fclose(s.output));
    printf("Spanish sample: %zu PCM frames, %zu nonzero, %.2fs at 16kHz\n",
           s.count,s.nonzero,(double)s.count / DON_TTS_SAMPLE_RATE);
    s = (stats_t){0};
    assert(!don_tts_render(sample, refuse, &s, cancel));
    assert(s.calls == 1);
    s = (stats_t){0};
    assert(!don_tts_render(sample, cancel_on_first, &s, cancel));
    assert(s.calls == 1);
    assert(!don_tts_render(sample, write_samples, &s, cancel));
    assert(s.calls == 1);
    stopped = false;
    s = (stats_t){0};
    char longer[1024] = "";
    for(unsigned i=0;i<9;i++) strcat(longer, "Esta oración comprueba que la descripción de una tarea se pueda leer varias veces. ");
    assert(don_tts_render(longer, write_samples, &s, cancel));
    assert(s.count > 16000*15 && s.nonzero > s.count/10);
    printf("Spanish longer text, cancellation, sink refusal, oversized and empty input: PASS\n");
}

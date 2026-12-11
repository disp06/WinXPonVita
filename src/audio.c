/*
 * audio: see audio.h. Power-of-two SPSC ring, head/tail kept coherent with
 * GCC atomics (one producer: the shell's main thread; one consumer: the
 * SDL audio callback - or the headless test pulling by hand).
 */
#include "audio.h"

#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#define RING_FRAMES (1 << 15)          /* 32768 stereo frames ~ 0.68 s */
#define RING_MASK (RING_FRAMES - 1)
#define MAX_VOICES 4

static int16_t* g_ring;
static atomic_long g_head, g_tail;      /* frames */
static atomic_long g_pushed;

typedef struct { int on; float freq, t; int ms; int amp; } voice_t;
static voice_t g_voices[MAX_VOICES];
static atomic_int g_peak;

int audio_init(void) {
    g_ring = (int16_t*)malloc(sizeof(int16_t) * 2 * RING_FRAMES);
    if (!g_ring) return 0;
    atomic_store(&g_head, 0);
    atomic_store(&g_tail, 0);
    atomic_store(&g_pushed, 0);
    atomic_store(&g_peak, 0);
    memset(g_voices, 0, sizeof g_voices);
    return 1;
}

void audio_quit(void) {
    free(g_ring);
    g_ring = NULL;
}

void audio_stream(const int16_t* frames, int nframes) {
    if (!g_ring || !frames || nframes <= 0) return;
    long h = atomic_load(&g_head);
    long t = atomic_load(&g_tail);
    long free_frames = RING_FRAMES - (h - t);
    if (nframes > free_frames) nframes = (int)free_frames;   /* drop oldest policy: none, just clip */
    for (int i = 0; i < nframes; i++) {
        int slot = (int)((h + i) & RING_MASK);
        g_ring[2 * slot] = frames[2 * i];
        g_ring[2 * slot + 1] = frames[2 * i + 1];
    }
    atomic_store(&g_head, h + nframes);
    atomic_store(&g_pushed, atomic_load(&g_pushed) + nframes);
}

void audio_tone(float freq, int ms, int amp) {
    for (int i = 0; i < MAX_VOICES; i++) {
        if (!g_voices[i].on) {
            g_voices[i].on = 1;
            g_voices[i].freq = freq;
            g_voices[i].t = 0.0f;
            g_voices[i].ms = ms;
            g_voices[i].amp = amp;
            return;
        }
    }
}

static int voice_sample(voice_t* v) {
    if (!v->on) return 0;
    float dt = 1.0f / WV_AUDIO_RATE;
    float env = 1.0f - (float)v->t * 1000.0f / (float)v->ms;
    if (env <= 0.0f) { v->on = 0; return 0; }
    float s = sinf(2.0f * 3.14159265f * v->freq * v->t);
    v->t += dt;
    return (int)(s * env * (float)v->amp);
}

void audio_mix(int16_t* out, int nframes) {
    long h = g_ring ? atomic_load(&g_head) : 0;
    long t = g_ring ? atomic_load(&g_tail) : 0;
    int peak = 0;
    for (int i = 0; i < nframes; i++) {
        int l = 0, r = 0;
        if (h - t > 0) {
            int slot = (int)(t & RING_MASK);
            l = g_ring[2 * slot];
            r = g_ring[2 * slot + 1];
            t++;
        }
        for (int v = 0; v < MAX_VOICES; v++) {
            int s = voice_sample(&g_voices[v]);
            l += s;
            r += s;
        }
        if (l > 32767) l = 32767;
        if (l < -32768) l = -32768;
        if (r > 32767) r = 32767;
        if (r < -32768) r = -32768;
        out[2 * i] = (int16_t)l;
        out[2 * i + 1] = (int16_t)r;
        int a = l < 0 ? -l : l;
        if (a > peak) peak = a;
    }
    atomic_store(&g_tail, t);
    {   /* keep the max peak ever pulled (test diagnostics) */
        int old = atomic_load(&g_peak);
        while (peak > old && !atomic_compare_exchange_weak(&g_peak, &old, peak)) {}
    }
}

long audio_dbg_pushed(void) {
    return atomic_load(&g_pushed);
}

int audio_dbg_peak(void) {
    return atomic_load(&g_peak);
}

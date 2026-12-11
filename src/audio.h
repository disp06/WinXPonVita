/*
 * audio: a small SPSC ring (the guest pushes PCM, the SDL audio callback
 * pulls) plus a tiny 4-voice tone mixer on top, so the demo and the shell
 * can play UI sounds over the guest's stream. 48 kHz, signed 16-bit
 * stereo interleaved - what the Vita's SDL2 port outputs natively.
 */
#ifndef WV_AUDIO_H
#define WV_AUDIO_H

#include <stdint.h>

#define WV_AUDIO_RATE 48000

int  audio_init(void);
void audio_quit(void);

/* produced by the guest (shell_audio_push -> here) */
void audio_stream(const int16_t* frames, int nframes);

/* one-shot tones mixed over the stream (the demo's "ding", clicks) */
void audio_tone(float freq, int ms, int amp);
void audio_mix(int16_t* out, int nframes);   /* backend callback pulls through this */

/* diagnostics for the smoke test */
long audio_dbg_pushed(void);
int  audio_dbg_peak(void);

#endif /* WV_AUDIO_H */

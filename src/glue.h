/*
 * glue: the boundary between the Vita shell and the guest.
 *
 * Two implementations exist:
 *   - src/demo_guest.c   the built-in demo desktop: proves the whole shell
 *                        pipeline (touch mouse, keys, IME text, audio,
 *                        frame presentation) with no guest at all;
 *   - src/host/nthost_vita.c  the pcrecomp host (built with
 *                        WITH_GUEST_PCRECOMP=ON): runs Windows XP's own
 *                        lifted userland through pcrecomp's POSIX runtime,
 *                        exactly as src/nthost_linux.c does on Linux
 *                        (sp00nznet/winxp, sp00nznet/pcrecomp).
 *
 * The shell never knows which one is behind these calls.
 */
#ifndef WV_GLUE_H
#define WV_GLUE_H

#include <stdint.h>

/* guest -> shell: ask the shell to open the on-screen keyboard (IME) */
void shell_request_ime(const char* title);

/* guest -> shell: push 16-bit stereo PCM (interleaved, 48 kHz) into the
 * shell's audio output. The pcrecomp host bridges winmm's waveOut here;
 * the demo synthesises its test sounds locally instead. */
void shell_audio_push(const int16_t* frames, int nframes);

/* shell -> guest commands */
enum {
    WV_CMD_AUDIO_TEST = 1,   /* play the system "ding" through shell audio */
};

/* all calls run on the shell's main thread; the guest draws on demand */
void   guest_init(void);
void   guest_quit(void);
void   guest_frame(int dt_ms);          /* advance the guest, redraw its surface */
void*  guest_surface(void);             /* WV_GUEST_W x WV_GUEST_H, 32-bit 0xAARRGGBB words */
int    guest_pitch(void);               /* pixels per row of that surface */
void   guest_mouse(int x, int y, int buttons, int wheel);  /* absolute guest coords; b0 = left, b1 = right */
void   guest_key(int vk, int down);     /* Windows virtual-key code, pressed/released */
void   guest_char(unsigned c);          /* a Unicode BMP character typed by the IME */
void   guest_command(int cmd);          /* shell hooks (WV_CMD_*) */

#endif /* WV_GLUE_H */

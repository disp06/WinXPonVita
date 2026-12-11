/*
 * platform_ime_sdl: on a PC the real keyboard IS the IME. The SDL backend
 * routes SDL_TEXTINPUT straight to input_char(), so "opening the keyboard"
 * only raises a hint on the shell's status line (handled there).
 */
#ifndef __vita__

#include "ime.h"

static int g_fake_open;

int ime_platform_open(const unsigned short* title16, const unsigned short* initial16) {
    (void)title16;
    (void)initial16;
    g_fake_open = 1;
    return 1;
}

int ime_platform_poll(unsigned short* out16, int maxchars) {
    /* never finishes by itself: SDL delivers characters live. One poll
     * closes the "open" marker so the shell's hint clears on the next
     * Keyboard press. */
    if (g_fake_open) {
        g_fake_open = 0;
        if (maxchars) out16[0] = 0;
        return -1;
    }
    return 0;
}

#endif /* !__vita__ */

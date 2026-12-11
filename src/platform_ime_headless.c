/*
 * platform_ime_headless: a scripted replier for the smoke test. Types
 * "hello" (three polls: "hel", "lo", final) then finishes with Enter.
 */
#include "ime.h"

#include <string.h>

static int g_open, g_step;
static const unsigned short* g_script[3] = {
    (const unsigned short*)u"hel",
    (const unsigned short*)u"hello",
    (const unsigned short*)u"hello",
};

int ime_platform_open(const unsigned short* title16, const unsigned short* initial16) {
    (void)title16;
    (void)initial16;
    g_open = 1;
    g_step = 0;
    return 1;
}

int ime_platform_poll(unsigned short* out16, int maxchars) {
    if (!g_open) return 0;
    const unsigned short* s = g_script[g_step];
    int i = 0;
    for (; s[i] && i + 1 < maxchars; i++) out16[i] = s[i];
    out16[i] = 0;
    g_step++;
    if (g_step >= 3) {
        g_open = 0;
        return 1;        /* finished: ime.c delivers "hello" + Enter */
    }
    return 0;
}

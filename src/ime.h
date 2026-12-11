/*
 * ime: the on-screen keyboard front-end. The shell opens it from the
 * "Keyboard" panel button (or a guest request); the platform backend
 * (sceImeDialog on Vita, SDL text events on PC, a scripted replier in the
 * headless test) delivers the finished UTF-16 text; ime.c hands it to the
 * guest as characters plus a closing Enter.
 */
#ifndef WV_IME_H
#define WV_IME_H

int  ime_active(void);
void ime_open(const char* title, const char* initial_ascii);
void ime_poll(void);                 /* call every frame; delivers text when done */

/* platform backends (platform_ime_*.c) */
/* title/initial in UTF-16 (NULL-terminated); returns 1 if opened */
int  ime_platform_open(const unsigned short* title16, const unsigned short* initial16);
/* 0 = running, 1 = finished (out16 holds the text), -1 = cancelled/failed */
int  ime_platform_poll(unsigned short* out16, int maxchars);

#endif /* WV_IME_H */

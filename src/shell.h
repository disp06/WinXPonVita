/*
 * shell: owns the 960x544 frame, the letterboxed guest area and the two
 * side panels (the left one informational, the right one a column of
 * touch buttons: right click, double click, IME keyboard, Start menu,
 * Ctrl/Alt latches, sound test, controls overlay). shell_frame() advances
 * the guest, composes everything and is the only call a backend makes
 * per tick.
 */
#ifndef WV_SHELL_H
#define WV_SHELL_H

#include "video.h"

enum {
    WV_BTNUI_RCLICK, WV_BTNUI_DBL, WV_BTNUI_KB, WV_BTNUI_START,
    WV_BTNUI_CTRL, WV_BTNUI_ALT, WV_BTNUI_SOUND, WV_BTNUI_INFO,
    WV_BTNUI_COUNT
};

void        shell_init(void);
void        shell_frame(int dt_ms);
void        shell_quit(void);
wv_surface* shell_framebuf(void);

/* routing used by input.c / the backends */
void  shell_panel_tap(int sx, int sy);          /* a tap landed on a panel */
void  shell_set_sticky(int ctrl, int alt);      /* latch modifiers (pad L/R) */
void  shell_open_ime(void);                     /* the Keyboard button */
void  shell_note_click(int gx, int gy, int right); /* ripple feedback */
void  shell_guest_mouse(int gx, int gy, int buttons, int wheel);

/* latch states input.c reads/applies */
int  shell_sticky_ctrl(void);
int  shell_sticky_alt(void);
int  shell_rclick_once(void);
void shell_clear_rclick_once(void);
int  shell_take_dbl_once(void);                 /* one-shot: 1 once, then cleared */

/* geometry */
int        shell_button_count(void);
wv_rect    shell_button_rect(int i);
int        shell_screen_to_guest(int sx, int sy, int* gx, int* gy); /* 1 inside */
const char* shell_status_line(void);

#endif /* WV_SHELL_H */

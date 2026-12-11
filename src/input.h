/*
 * input: the semantic input state machine. Backends feed it events
 * (touch fingers, gamepad buttons, stick, PC mouse/keys); it turns them
 * into absolute mouse moves, taps, drags, double clicks, right clicks and
 * virtual-key events for the guest, and taps on the shell's side panels.
 * No SDL types here: the SDL backend translates before calling in.
 */
#ifndef WV_INPUT_H
#define WV_INPUT_H

#include "video.h"

/* Windows virtual-key codes the shell speaks (subset, VK_* values) */
enum {
    WV_VK_TAB     = 0x09,
    WV_VK_RETURN  = 0x0D,
    WV_VK_SHIFT   = 0x10,
    WV_VK_CONTROL = 0x11,
    WV_VK_MENU    = 0x12,   /* Alt */
    WV_VK_ESCAPE  = 0x1B,
    WV_VK_SPACE   = 0x20,
    WV_VK_PRIOR   = 0x21,   /* PageUp */
    WV_VK_NEXT    = 0x22,   /* PageDown */
    WV_VK_END     = 0x23,
    WV_VK_HOME    = 0x24,
    WV_VK_LEFT    = 0x25,
    WV_VK_UP      = 0x26,
    WV_VK_RIGHT   = 0x27,
    WV_VK_DOWN    = 0x28,
    WV_VK_BACK    = 0x08,
    WV_VK_F2      = 0x71,
    WV_VK_F5      = 0x74,
};

/* abstracted pad buttons (the SDL backend maps Vita/PC pads onto these) */
typedef enum {
    WV_BTN_A,        /* Vita cross   - left click at the cursor   */
    WV_BTN_B,        /* Vita circle  - right click                */
    WV_BTN_X,        /* Vita square  - double click               */
    WV_BTN_Y,        /* Vita triangle- on-screen keyboard (IME)   */
    WV_BTN_START,    /* Enter                                     */
    WV_BTN_SELECT,   /* Ctrl+Esc: the guest's Start menu          */
    WV_BTN_L,        /* hold Ctrl                                 */
    WV_BTN_R,        /* hold Alt                                  */
    WV_BTN_DUP, WV_BTN_DDOWN, WV_BTN_DLEFT, WV_BTN_DRIGHT,
    WV_BTN_COUNT
} wv_btn;

void input_reset(void);

/* events in */
void input_button(wv_btn b, int down);
void input_stick(int x, int y);                      /* -32768..32767, both axes */
void input_finger(int phase, int id, int x, int y);  /* 0 down, 1 move, 2 up; id = finger id; screen px */
void input_mouse(int x, int y, int buttons, int wheel);  /* direct (PC mouse), screen px */
void input_key_vk(int vk, int down);                 /* PC keyboard / pad */
void input_char(unsigned c);                         /* typed character (PC TEXTINPUT) */
void input_periodic(int dt_ms);                      /* call every frame */

/* shell state the input machine reads/writes (owned by shell.c) */
void shell_panel_tap(int sx, int sy);                /* route a tap at screen px to the panels */
void shell_set_sticky(int ctrl, int alt);            /* modifier latches */

/* the guest mouse position, in guest coords (the shell composes its cursor) */
int  input_mouse_x(void);
int  input_mouse_y(void);

#endif /* WV_INPUT_H */

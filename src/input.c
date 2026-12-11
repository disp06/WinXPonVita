/*
 * input: see input.h. Touch semantics:
 *   - finger position inside the guest area moves the mouse immediately;
 *   - a tap (down..up within 400 ms, under 12 px) clicks; a second tap
 *     shortly after at the same spot is a double click;
 *   - moving past 12 px while held is a drag (left button held);
 *   - a second finger landing while one is down is a right click;
 *   - taps on the side panels go to the shell's buttons.
 * Pad: cross/circle/square click, triangle keyboard, Select = Ctrl+Esc
 * (Start menu), Start = Enter, dpad = arrow keys, stick = mouse nudge,
 * L/R latch Ctrl/Alt (one-shot: released after the next key).
 */
#include "input.h"
#include "shell.h"
#include "version.h"
#include "ime.h"
#include "glue.h"

#include <string.h>

#define TAP_MS      400
#define TAP_PX      12
#define DBL_MS      350
#define DBL_PX      24
#define STICK_DEAD  6000
#define STICK_MAXPX 14

static int g_mx = WV_GUEST_W / 2, g_my = WV_GUEST_H / 2;   /* guest coords */
static int g_buttons;

#define NFING 4
typedef struct {
    int active, sx, sy, gx, gy, t, moved, panel;
} finger_t;
static finger_t g_f[NFING];             /* keyed by the finger's own id */
static finger_t* g_prim;                /* the first finger of a gesture */
static int g_guest_fingers;             /* fingers currently inside the guest */
static int g_right_gesture;             /* this gesture carries a right click */

static int g_last_up_ms = -10000, g_last_tap_x, g_last_tap_y;
static int g_clock;                     /* ms, advanced by input_periodic */

static int g_stick_x, g_stick_y;

void input_reset(void) {
    memset(g_f, 0, sizeof g_f);
    g_prim = NULL;
    g_guest_fingers = 0;
    g_right_gesture = 0;
    g_buttons = 0;
    g_stick_x = g_stick_y = 0;
    g_mx = WV_GUEST_W / 2;
    g_my = WV_GUEST_H / 2;
}

int input_mouse_x(void) { return g_mx; }
int input_mouse_y(void) { return g_my; }

static void move_guest(int sx, int sy) {
    int gx, gy;
    if (shell_screen_to_guest(sx, sy, &gx, &gy)) {
        g_mx = gx;
        g_my = gy;
        guest_mouse(g_mx, g_my, g_buttons, 0);
    }
}

static void send_click(int gx, int gy, int right, int dbl) {
    int bit = right ? 2 : 1;
    int pairs = dbl ? 2 : 1;
    g_mx = gx;
    g_my = gy;
    for (int i = 0; i < pairs; i++) {
        guest_mouse(gx, gy, bit, 0);
        guest_mouse(gx, gy, 0, 0);
    }
    shell_note_click(gx, gy, right);
}

/* ---------------- fingers (touch) ---------------- */

void input_finger(int phase, int id, int x, int y) {
    if (ime_active()) return;
    finger_t* f = &g_f[id % NFING];

    if (phase == 0) {                                  /* down */
        memset(f, 0, sizeof *f);
        f->active = 1;
        f->sx = x;
        f->sy = y;
        f->t = g_clock;
        int gx, gy;
        if (!shell_screen_to_guest(x, y, &gx, &gy)) {
            f->panel = 1;
            if (g_guest_fingers == 0)
                shell_panel_tap(x, y);
            return;
        }
        f->gx = gx;
        f->gy = gy;
        g_guest_fingers++;
        if (g_guest_fingers == 1) {                    /* the primary finger */
            g_prim = f;
            g_right_gesture = 0;
            move_guest(x, y);                          /* hover to the touch point */
        } else if (g_guest_fingers == 2 && !g_right_gesture) {
            /* a second finger: right click right away */
            g_right_gesture = 1;
            send_click(gx, gy, 1, 0);
        }
        return;
    }

    if (!f->active) return;
    if (phase == 1) {                                  /* move: the primary only */
        if (f != g_prim || f->panel) return;
        int dx = x - f->sx, dy = y - f->sy;
        if (!f->moved && dx * dx + dy * dy > TAP_PX * TAP_PX) {
            f->moved = 1;
            g_buttons = 1;                             /* drag starts: left held */
        }
        move_guest(x, y);
        return;
    }

    /* up */
    if (f->panel) {
        memset(f, 0, sizeof *f);
        return;
    }
    if (g_guest_fingers > 0) g_guest_fingers--;
    finger_t ft = *f;                                  /* snapshot: f is cleared below */
    int is_primary = f == g_prim;
    memset(f, 0, sizeof *f);
    if (is_primary) g_prim = NULL;
    if (g_guest_fingers > 0)                           /* more fingers stay down:
                                        the gesture is not over yet */
        return;
    if (g_right_gesture) {                             /* a two-finger gesture ended:
                                        the right click already fired */
        g_right_gesture = 0;
        g_buttons = 0;
        guest_mouse(g_mx, g_my, 0, 0);
        return;
    }
    if (!is_primary) return;
    int dt = g_clock - ft.t;
    if (ft.moved) {                                    /* end of a drag */
        g_buttons = 0;
        guest_mouse(g_mx, g_my, 0, 0);
    } else if (dt < TAP_MS) {                          /* a tap: click (or double) */
        int dbl = shell_take_dbl_once();
        if (!dbl && g_clock - g_last_up_ms < DBL_MS &&
            (ft.sx - g_last_tap_x) * (ft.sx - g_last_tap_x) +
                (ft.sy - g_last_tap_y) * (ft.sy - g_last_tap_y) < DBL_PX * DBL_PX)
            dbl = 1;
        int right = shell_rclick_once();
        if (right) shell_clear_rclick_once();
        send_click(ft.gx, ft.gy, right, dbl);
        g_last_up_ms = g_clock;
        g_last_tap_x = ft.sx;
        g_last_tap_y = ft.sy;
    }
}

/* ---------------- PC mouse (direct) ---------------- */

void input_mouse(int sx, int sy, int buttons, int wheel) {
    if (ime_active()) {
        /* only the wheel still works */
        if (wheel) guest_mouse(g_mx, g_my, g_buttons, wheel);
        return;
    }
    int gx, gy;
    if (shell_screen_to_guest(sx, sy, &gx, &gy)) {
        int prev = g_buttons;
        g_mx = gx;
        g_my = gy;
        g_buttons = buttons;
        guest_mouse(gx, gy, buttons, wheel);
        if ((prev & 1) < (buttons & 1))
            shell_note_click(gx, gy, 0);
        if ((prev & 2) < (buttons & 2))
            shell_note_click(gx, gy, 1);
    }
}

/* ---------------- keys ---------------- */

static void apply_sticky_before(int vk) {
    if (vk == WV_VK_CONTROL || vk == WV_VK_MENU) return;
    if (shell_sticky_ctrl()) guest_key(WV_VK_CONTROL, 1);
    if (shell_sticky_alt()) guest_key(WV_VK_MENU, 1);
}

static void release_sticky_after(int vk) {
    if (vk == WV_VK_CONTROL || vk == WV_VK_MENU) return;
    if (shell_sticky_ctrl()) {
        guest_key(WV_VK_CONTROL, 0);
        shell_set_sticky(0, shell_sticky_alt());
    }
    if (shell_sticky_alt()) {
        guest_key(WV_VK_MENU, 0);
        shell_set_sticky(shell_sticky_ctrl(), 0);
    }
}

void input_key_vk(int vk, int down) {
    if (down && ime_active() && vk != WV_VK_ESCAPE) return;
    apply_sticky_before(vk);
    guest_key(vk, down);
    if (!down) release_sticky_after(vk);
}

void input_char(unsigned c) {
    if (ime_active()) return;
    guest_char(c);
}

/* ---------------- pad ---------------- */

void input_button(wv_btn b, int down) {
    switch (b) {
    case WV_BTN_A:
        if (down) send_click(g_mx, g_my, 0, 0);
        break;
    case WV_BTN_B:
        if (down) send_click(g_mx, g_my, 1, 0);
        break;
    case WV_BTN_X:
        if (down) send_click(g_mx, g_my, 0, 1);
        break;
    case WV_BTN_Y:
        if (down) shell_open_ime();
        break;
    case WV_BTN_START:
        input_key_vk(WV_VK_RETURN, down);
        break;
    case WV_BTN_SELECT:
        if (down) {
            guest_key(WV_VK_CONTROL, 1);
            guest_key(WV_VK_ESCAPE, 1);
        } else {
            guest_key(WV_VK_ESCAPE, 0);
            guest_key(WV_VK_CONTROL, 0);
        }
        break;
    case WV_BTN_L:
        shell_set_sticky(down, shell_sticky_alt());
        break;
    case WV_BTN_R:
        shell_set_sticky(shell_sticky_ctrl(), down);
        break;
    case WV_BTN_DUP:    input_key_vk(WV_VK_UP, down); break;
    case WV_BTN_DDOWN:  input_key_vk(WV_VK_DOWN, down); break;
    case WV_BTN_DLEFT:  input_key_vk(WV_VK_LEFT, down); break;
    case WV_BTN_DRIGHT: input_key_vk(WV_VK_RIGHT, down); break;
    default: break;
    }
}

void input_stick(int x, int y) {
    g_stick_x = x;
    g_stick_y = y;
}

void input_periodic(int dt_ms) {
    g_clock += dt_ms;
    int magx = g_stick_x < 0 ? -g_stick_x : g_stick_x;
    int magy = g_stick_y < 0 ? -g_stick_y : g_stick_y;
    if (magx < STICK_DEAD) g_stick_x = 0;
    if (magy < STICK_DEAD) g_stick_y = 0;
    if (!g_stick_x && !g_stick_y) return;
    float fx = (float)g_stick_x / 32768.0f;
    float fy = (float)g_stick_y / 32768.0f;
    float speed = 4.0f + 10.0f *
        ((magx > magy ? magx : magy) - STICK_DEAD) / (32768.0f - STICK_DEAD);
    int nx = g_mx + (int)(fx * speed);
    int ny = g_my + (int)(fy * speed);
    if (nx < 0) nx = 0;
    if (ny < 0) ny = 0;
    if (nx >= WV_GUEST_W) nx = WV_GUEST_W - 1;
    if (ny >= WV_GUEST_H) ny = WV_GUEST_H - 1;
    g_mx = nx;
    g_my = ny;
    guest_mouse(g_mx, g_my, g_buttons, 0);
}

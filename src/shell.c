/*
 * shell: see shell.h.
 */
#include "shell.h"
#include "version.h"
#include "glue.h"
#include "input.h"
#include "audio.h"
#include "ime.h"

#include <stdio.h>
#include <string.h>

#define PANEL_L_W  (WV_GUEST_OX)                       /* 117 */
#define PANEL_R_X  (WV_GUEST_OX + WV_GUEST_VW)         /* 842 */

/* XP-ish palette */
#define C_BG        0xFF101216u
#define C_PANEL     0xFF1C2026u
#define C_PANEL_TXT 0xFFC8D0DCu
#define C_PANEL_DIM 0xFF7E8A9Au
#define C_ACCENT    0xFF3A6EA5u

static wv_surface g_frame;
static int g_sticky_ctrl, g_sticky_alt;
static int g_rclick_once, g_dbl_once;
static int g_info;
static float g_fps_ema = 16.6f;
static char g_status[64];
static int g_ime_hint;

typedef struct { int on, gx, gy, t, right; } ripple_t;
static ripple_t g_ripples[6];
static int g_ripple_next;

/* ---------------- geometry ---------------- */

wv_rect shell_button_rect(int i) {
    wv_rect r = { PANEL_R_X + 8, 10 + i * 52, (WV_SCREEN_W - PANEL_R_X) - 16, 44 };
    return r;
}

int shell_button_count(void) {
    return WV_BTNUI_COUNT;
}

int shell_screen_to_guest(int sx, int sy, int* gx, int* gy) {
    if (sx < WV_GUEST_OX || sx >= WV_GUEST_OX + WV_GUEST_VW || sy < WV_GUEST_OY ||
        sy >= WV_GUEST_OY + WV_GUEST_VH)
        return 0;
    *gx = (sx - WV_GUEST_OX) * WV_GUEST_W / WV_GUEST_VW;
    *gy = (sy - WV_GUEST_OY) * WV_GUEST_H / WV_GUEST_VH;
    if (*gx < 0) *gx = 0;
    if (*gx >= WV_GUEST_W) *gx = WV_GUEST_W - 1;
    if (*gy < 0) *gy = 0;
    if (*gy >= WV_GUEST_H) *gy = WV_GUEST_H - 1;
    return 1;
}

/* ---------------- glue callbacks ---------------- */

void shell_request_ime(const char* title) {
    ime_open(title, "");
    g_ime_hint = 1;
}

void shell_audio_push(const int16_t* frames, int nframes) {
    audio_stream(frames, nframes);
}

/* ---------------- panel actions ---------------- */

static void send_start_combo(void) {
    guest_key(WV_VK_CONTROL, 1);
    guest_key(WV_VK_ESCAPE, 1);
    guest_key(WV_VK_ESCAPE, 0);
    guest_key(WV_VK_CONTROL, 0);
}

void shell_panel_tap(int sx, int sy) {
    for (int i = 0; i < WV_BTNUI_COUNT; i++) {
        wv_rect r = shell_button_rect(i);
        if (sx >= r.x && sx < r.x + r.w && sy >= r.y && sy < r.y + r.h) {
            switch (i) {
            case WV_BTNUI_RCLICK: g_rclick_once = !g_rclick_once; break;
            case WV_BTNUI_DBL:    g_dbl_once = 1; break;
            case WV_BTNUI_KB:     shell_open_ime(); break;
            case WV_BTNUI_START:  send_start_combo(); break;
            case WV_BTNUI_CTRL:   g_sticky_ctrl = !g_sticky_ctrl; break;
            case WV_BTNUI_ALT:    g_sticky_alt = !g_sticky_alt; break;
            case WV_BTNUI_SOUND:  guest_command(WV_CMD_AUDIO_TEST); break;
            case WV_BTNUI_INFO:   g_info = !g_info; break;
            }
            return;
        }
    }
}

void shell_set_sticky(int ctrl, int alt) {
    g_sticky_ctrl = ctrl;
    g_sticky_alt = alt;
}

int shell_sticky_ctrl(void) { return g_sticky_ctrl; }
int shell_sticky_alt(void)  { return g_sticky_alt; }
int shell_rclick_once(void) { return g_rclick_once; }

void shell_clear_rclick_once(void) { g_rclick_once = 0; }
int  shell_take_dbl_once(void) {
    int v = g_dbl_once;
    g_dbl_once = 0;
    return v;
}

void shell_open_ime(void) {
    ime_open("Guest text input", "");
    g_ime_hint = 1;
}

void shell_note_click(int gx, int gy, int right) {
    ripple_t* rp = &g_ripples[g_ripple_next++ % 6];
    rp->on = 1;
    rp->gx = gx;
    rp->gy = gy;
    rp->t = 0;
    rp->right = right;
}

void shell_guest_mouse(int gx, int gy, int buttons, int wheel) {
    guest_mouse(gx, gy, buttons, wheel);
}

const char* shell_status_line(void) {
    return g_status;
}

/* ---------------- lifecycle ---------------- */

void shell_init(void) {
    if (!wv_surface_alloc(&g_frame, WV_SCREEN_W, WV_SCREEN_H)) return;
    guest_init();
    snprintf(g_status, sizeof g_status, "%s %s", WV_NAME, WV_VER);
}

void shell_quit(void) {
    guest_quit();
    wv_surface_free(&g_frame);
}

/* ---------------- frame ---------------- */

static void draw_ripple(int sx, int sy, int age, int right) {
    uint32_t col = right ? 0xFFE0A030u : 0xFF3080E0u;
    int r = 2 + age / 40;
    wv_circle(&g_frame, sx, sy, r, col);
    if (r > 3) wv_circle(&g_frame, sx, sy, r - 3, col);
}

static void draw_left_panel(void) {
    char line[40];
    wv_fill(&g_frame, 0, 0, PANEL_L_W, WV_SCREEN_H, C_PANEL);
    wv_fill(&g_frame, PANEL_L_W - 1, 0, 1, WV_SCREEN_H, 0xFF0A0C0Eu);
    int y = 10;
    wv_text(&g_frame, 6, y, "WinXP", C_PANEL_TXT, 1); y += 12;
    wv_text(&g_frame, 6, y, "Recomp", C_PANEL_TXT, 1); y += 12;
    wv_text(&g_frame, 6, y, WV_VER, C_PANEL_DIM, 1); y += 16;
    snprintf(line, sizeof line, "FPS %d", (int)(1000.0f / g_fps_ema + 0.5f));
    wv_text(&g_frame, 6, y, line, 0xFF9EC1E8u, 1); y += 14;
    snprintf(line, sizeof line, "M %d,%d", input_mouse_x(), input_mouse_y());
    wv_text(&g_frame, 6, y, line, C_PANEL_TXT, 1); y += 18;
    wv_text(&g_frame, 6, y, "PAD", C_PANEL_DIM, 1); y += 12;
    wv_text(&g_frame, 6, y, "X  click", C_PANEL_DIM, 1); y += 12;
    wv_text(&g_frame, 6, y, "O  r-click", C_PANEL_DIM, 1); y += 12;
    wv_text(&g_frame, 6, y, "[] 2-click", C_PANEL_DIM, 1); y += 12;
    wv_text(&g_frame, 6, y, "Y  keyboard", C_PANEL_DIM, 1); y += 12;
    wv_text(&g_frame, 6, y, "Sel Start", C_PANEL_DIM, 1); y += 12;
    wv_text(&g_frame, 6, y, "St=Ctrl", C_PANEL_DIM, 1); y += 12;
    wv_text(&g_frame, 6, y, "R=Alt", C_PANEL_DIM, 1); y += 12;
    wv_text(&g_frame, 6, y, "dpad=arrows", C_PANEL_DIM, 1); y += 12;
    wv_text(&g_frame, 6, y, "stick=mouse", C_PANEL_DIM, 1); y += 12;
    if (ime_active()) {
        wv_text(&g_frame, 6, WV_SCREEN_H - 14, "IME...", 0xFF9EC1E8u, 1);
    } else if (g_ime_hint) {
        wv_text(&g_frame, 6, WV_SCREEN_H - 14, "IME ok", C_PANEL_DIM, 1);
    }
}

static void draw_right_panel(void) {
    static const char* labels[WV_BTNUI_COUNT] = {
        "R-click", "2-click", "Keyboard", "Start", "Ctrl", "Alt", "Sound", "Info"
    };
    wv_fill(&g_frame, PANEL_R_X, 0, WV_SCREEN_W - PANEL_R_X, WV_SCREEN_H, C_PANEL);
    wv_fill(&g_frame, PANEL_R_X, 0, 1, WV_SCREEN_H, 0xFF0A0C0Eu);
    for (int i = 0; i < WV_BTNUI_COUNT; i++) {
        int tog = (i == WV_BTNUI_RCLICK && g_rclick_once) ||
                  (i == WV_BTNUI_CTRL && g_sticky_ctrl) ||
                  (i == WV_BTNUI_ALT && g_sticky_alt) ||
                  (i == WV_BTNUI_INFO && g_info);
        wv_button(&g_frame, shell_button_rect(i), labels[i], 0, tog);
    }
}

static void draw_info(void) {
    if (!g_info) return;
    wv_rect r = { 150, 60, 420, 240 };
    wv_fill(&g_frame, r.x, r.y, r.w, r.h, 0xF0182028u);
    wv_border(&g_frame, r, C_ACCENT);
    int y = r.y + 10;
    wv_text(&g_frame, r.x + 10, y, WV_NAME " - PS Vita shell", C_PANEL_TXT, 1); y += 14;
    wv_text(&g_frame, r.x + 10, y, "touch: move mouse, tap: click", C_PANEL_TXT, 1); y += 14;
    wv_text(&g_frame, r.x + 10, y, "two fingers: right click", C_PANEL_TXT, 1); y += 14;
    wv_text(&g_frame, r.x + 10, y, "drag after tap: selection drag", C_PANEL_TXT, 1); y += 14;
    wv_text(&g_frame, r.x + 10, y, "X/O/[] clicks   Y keyboard", C_PANEL_TXT, 1); y += 14;
    wv_text(&g_frame, r.x + 10, y, "Start=Enter  Sel=Start menu", C_PANEL_TXT, 1); y += 14;
    wv_text(&g_frame, r.x + 10, y, "guest: 800x600 -> 725x544", C_PANEL_DIM, 1); y += 14;
    wv_text(&g_frame, r.x + 10, y, "static recomp of XP userland", C_PANEL_DIM, 1); y += 14;
    wv_text(&g_frame, r.x + 10, y, "github.com/sp00nznet/winxp", C_PANEL_DIM, 1);
}

void shell_frame(int dt_ms) {
    if (dt_ms <= 0) dt_ms = 1;
    g_fps_ema = g_fps_ema * 0.9f + (float)dt_ms * 0.1f;

    ime_poll();
    input_periodic(dt_ms);
    guest_frame(dt_ms);

    /* compose */
    wv_fill(&g_frame, 0, 0, WV_SCREEN_W, WV_SCREEN_H, C_BG);
    {
        wv_rect dr = { WV_GUEST_OX, WV_GUEST_OY, WV_GUEST_VW, WV_GUEST_VH };
        wv_blit_scale(&g_frame, dr, (const uint32_t*)guest_surface(),
                      WV_GUEST_W, WV_GUEST_H, guest_pitch());
    }

    /* ripples (guest coords -> screen coords) */
    for (int i = 0; i < 6; i++) {
        ripple_t* rp = &g_ripples[i];
        if (!rp->on) continue;
        rp->t += dt_ms;
        if (rp->t > 220) { rp->on = 0; continue; }
        int sx = WV_GUEST_OX + rp->gx * WV_GUEST_VW / WV_GUEST_W;
        int sy = WV_GUEST_OY + rp->gy * WV_GUEST_VH / WV_GUEST_H;
        draw_ripple(sx, sy, rp->t, rp->right);
    }

    /* the cursor: win32k draws it, so the shell does - at the guest's scale */
    wv_draw_cursor(&g_frame,
                   WV_GUEST_OX + input_mouse_x() * WV_GUEST_VW / WV_GUEST_W,
                   WV_GUEST_OY + input_mouse_y() * WV_GUEST_VH / WV_GUEST_H,
                   WV_GUEST_VW, WV_GUEST_W);

    draw_left_panel();
    draw_right_panel();
    draw_info();
}

wv_surface* shell_framebuf(void) {
    return &g_frame;
}

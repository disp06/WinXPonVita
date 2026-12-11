/*
 * demo_guest: the built-in test desktop (800x600) that runs when the real
 * pcrecomp guest is not linked. It is NOT Windows XP - it is a stand-in
 * that exercises every shell pipeline: absolute mouse from the touch
 * screen (hover, click, drag, double click, right click), arrow keys,
 * typed characters from the IME, and a sound request. The shell draws the
 * cursor; the demo reacts underneath it, the way a lifted desktop would.
 */
#include "glue.h"
#include "version.h"
#include "audio.h"
#include "demo_guest.h"

#include <stdio.h>
#include <string.h>
#include <math.h>
#include <time.h>

#define G_W WV_GUEST_W
#define G_H WV_GUEST_H
#define TASKBAR_Y (G_H - 34)

static demo_t g_demo;
static unsigned g_surf[G_W * G_H];
static int g_caret_clock;
static int g_ctrl_down;

static void line_set(int n, const char* s) {
    snprintf(g_demo.text[n], sizeof g_demo.text[0], "%s", s);
}

static void caret_clamp(void) {
    if (g_demo.caret_y >= g_demo.text_n) g_demo.caret_y = g_demo.text_n - 1;
    if (g_demo.caret_y < 0) g_demo.caret_y = 0;
    int len = (int)strlen(g_demo.text[g_demo.caret_y]);
    if (g_demo.caret_x > len) g_demo.caret_x = len;
    if (g_demo.caret_x < 0) g_demo.caret_x = 0;
}

/* --------------- drawing helpers (straight into the guest surface) ---- */

static void px(int x, int y, uint32_t c) {
    if (x >= 0 && x < G_W && y >= 0 && y < G_H) g_surf[y * G_W + x] = c;
}

static void fill(int x, int y, int w, int h, uint32_t c) {
    for (int j = y; j < y + h; j++)
        for (int i = x; i < x + w; i++) px(i, j, c);
}

/* 8x8 built-in glyphs for the guest's own text (ASCII, the shell's font) */
extern const unsigned char wv_font8x8[95][8];

static void gtext(int x, int y, const char* s, uint32_t c) {
    for (; *s; s++, x += 8) {
        unsigned char ch = (unsigned char)*s;
        if (ch < 32 || ch > 126) continue;
        const unsigned char* g = wv_font8x8[ch - 32];
        for (int r = 0; r < 8; r++)
            for (int col = 0; col < 8; col++)
                if ((g[r] >> (7 - col)) & 1) px(x + col, y + r, c);
    }
}

/* --------------- the desktop --------------- */

static float sinf_ish(int x);

static void draw_wallpaper(void) {
    for (int y = 0; y < 400; y++) {
        int t = y * 256 / 400;
        uint32_t c = 0xFF000000u |
            ((uint32_t)(120 + (190 - 120) * t / 256) << 16) |
            ((uint32_t)(170 + (220 - 170) * t / 256) << 8) |
            (uint32_t)(215 + (240 - 215) * t / 256);
        for (int x = 0; x < G_W; x++) g_surf[y * G_W + x] = c;
    }
    /* two hills */
    for (int x = 0; x < G_W; x++) {
        int ytop = 400 - (int)(55.0f * sinf_ish(x));
        if (ytop < 0) ytop = 0;
        if (ytop > 400) ytop = 400;      /* the sky already covers 0..400 */
        for (int y = ytop; y < TASKBAR_Y; y++) {
            int t = (y - ytop) * 256 / (TASKBAR_Y - ytop);
            uint32_t r = (uint32_t)(30 + 60 * t / 256);
            uint32_t g = (uint32_t)(60 + 90 * t / 256);
            uint32_t b = (uint32_t)(40 + 70 * t / 256);
            g_surf[y * G_W + x] = 0xFF000000u | (r << 16) | (g << 8) | b;
        }
    }
}

static float sinf_ish(int x) {
    /* one smooth hill ridge across the width; a sine without libm */
    float t = (float)x / (float)G_W * 6.2831853f;
    /* fast sine via 3-term series */
    while (t > 3.14159265f) t -= 6.2831853f;
    while (t < -3.14159265f) t += 6.2831853f;
    float t2 = t * t;
    return t - t2 * t / 6.0f + t2 * t2 * t / 120.0f - t2 * t2 * t2 * t / 5040.0f;
}

static void draw_taskbar(void) {
    for (int j = 0; j < 34; j++) {
        int t = j * 256 / 34;
        uint32_t c = 0xFF000000u |
            ((uint32_t)(35 + (90 - 35) * t / 256) << 16) |
            ((uint32_t)(120 + (170 - 120) * t / 256) << 8) |
            (uint32_t)(215 + (240 - 215) * t / 256);
        for (int x = 0; x < G_W; x++) g_surf[(TASKBAR_Y + j) * G_W + x] = c;
    }
    fill(0, TASKBAR_Y, G_W, 1, 0xFF9AC6F0u);
    /* the green Start button */
    for (int j = 1; j < 33; j++) {
        int t = j * 256 / 32;
        uint32_t c = 0xFF000000u |
            ((uint32_t)(70 + (180 - 70) * t / 256) << 8) |
            (uint32_t)(40 + (120 - 40) * t / 256);
        fill(0, TASKBAR_Y + j, 82, 1, c);
    }
    gtext(12, TASKBAR_Y + 13, "start", 0xFFFFFFFFu);
    fill(82, TASKBAR_Y + 1, 1, 32, 0xFF204A80u);
    /* tray */
    fill(G_W - 90, TASKBAR_Y + 1, 89, 32, 0xFF1E60B8u);
    fill(G_W - 90, TASKBAR_Y + 1, 1, 32, 0xFF6FA8E8u);
    time_t now = time(NULL);
    struct tm* tm = localtime(&now);
    char buf[8];
    snprintf(buf, sizeof buf, "%02d:%02d", tm->tm_hour, tm->tm_min);
    gtext(G_W - 62, TASKBAR_Y + 13, buf, 0xFFFFFFFFu);
}

static int in_rect(int x, int y, int rx, int ry, int rw, int rh) {
    return x >= rx && x < rx + rw && y >= ry && y < ry + rh;
}

static void draw_notepad(void) {
    int wx = 150, wy = 80, ww = 500, wh = 380;
    /* frame */
    fill(wx - 3, wy - 3, ww + 6, wh + 6, 0xFF08315Au);
    /* title bar */
    for (int j = 0; j < 26; j++) {
        int t = j * 256 / 26;
        uint32_t c = 0xFF000000u |
            ((uint32_t)(30 + (110 - 30) * t / 256) << 16) |
            ((uint32_t)(90 + (170 - 90) * t / 256) << 8) |
            (uint32_t)(190 + (240 - 190) * t / 256);
        fill(wx, wy + j, ww, 1, c);
    }
    int hot = in_rect(g_demo.mx, g_demo.my, wx + ww - 22, wy + 4, 16, 16);
    gtext(wx + 8, wy + 9, "Untitled - Notepad (demo)", 0xFFFFFFFFu);
    fill(wx + ww - 22, wy + 4, 16, 16, hot ? 0xFFE06040u : 0xFF204A80u);
    gtext(wx + ww - 19, wy + 6, "X", 0xFFFFFFFFu);
    /* menu row */
    fill(wx, wy + 26, ww, 18, 0xFFE8ECEFu);
    gtext(wx + 8, wy + 31, "File  Edit  Format  View  Help", 0xFF303840u);
    /* client */
    fill(wx, wy + 44, ww, wh - 44, 0xFFFFFFFFu);
    for (int i = 0; i < g_demo.text_n; i++) {
        gtext(wx + 8, wy + 52 + i * 12, g_demo.text[i], 0xFF303840u);
        if (i == g_demo.caret_y && (g_caret_clock / 530) % 2 == 0) {
            int cx = wx + 8 + g_demo.caret_x * 8;
            int cy = wy + 52 + i * 12;
            for (int j = 0; j < 9; j++) px(cx, cy + j, 0xFF303840u);
        }
    }
    if (g_demo.text_n == 0 && (g_caret_clock / 530) % 2 == 0)
        for (int j = 0; j < 9; j++) px(wx + 8, wy + 52 + j, 0xFF303840u);
}

static void draw_start_menu(void) {
    if (!g_demo.start_open) return;
    int mx = 0, my = TASKBAR_Y - 300, mw = 300, mh = 300;
    fill(mx, my, mw, mh, 0xFFDCE8F8u);
    fill(mx, my, 30, mh, 0xFF2A6CD4u);
    fill(mx, my, mw, 1, 0xFF08315Au);
    fill(mx, my + mh - 1, mw, 1, 0xFF08315Au);
    fill(mx + mw - 1, my, 1, mh, 0xFF08315Au);
    const char* items[] = { "Internet", "E-mail", NULL, "Accessories", "Games", "Run..." };
    int y = my + 12;
    for (int i = 0; i < 6; i++) {
        if (!items[i]) {
            fill(mx + 38, y + 4, mw - 50, 1, 0xFFA8BCC8u);
            y += 14;
            continue;
        }
        gtext(mx + 44, y, items[i], 0xFF1A2430u);
        y += 22;
    }
}

static void draw_ctx_menu(void) {
    if (!g_demo.ctx_open) return;
    int mx = g_demo.ctx_x, my = g_demo.ctx_y, mw = 110, mh = 88;
    fill(mx, my, mw, mh, 0xFFF4F6F8u);
    fill(mx, my, mw, 1, 0xFF8890A0u);
    fill(mx, my + mh - 1, mw, 1, 0xFF8890A0u);
    fill(mx, my, 1, mh, 0xFF8890A0u);
    fill(mx + mw - 1, my, 1, mh, 0xFF8890A0u);
    const char* items[] = { "Cut", "Copy", "Paste", "Select all" };
    for (int i = 0; i < 4; i++)
        gtext(mx + 10, my + 10 + i * 18, items[i], i == 2 ? 0xFFA0A6B0u : 0xFF1A2430u);
}

static void redraw(void) {
    draw_wallpaper();
    gtext(20, 20, "DEMO GUEST - shell pipeline test (no Windows here)", 0xFF1A2C48u);
    gtext(20, 34, "touch = mouse | pad = keys | Y = keyboard", 0xFF2A3C60u);
    draw_notepad();
    draw_start_menu();
    draw_ctx_menu();
    draw_taskbar();
    g_demo.dirty = 0;
}

/* --------------- glue --------------- */

void guest_init(void) {
    memset(&g_demo, 0, sizeof g_demo);
    line_set(0, "Touch the screen: this text window follows");
    line_set(1, "the same path XP's notepad would.");
    line_set(2, "");
    line_set(3, "Type with Y (the Vita keyboard):");
    g_demo.text_n = 4;
    g_demo.caret_y = 3;
    g_demo.caret_x = (int)strlen(g_demo.text[3]);
    g_demo.dirty = 1;
}

void guest_quit(void) {}

void* guest_surface(void) {
    return g_surf;
}

int guest_pitch(void) {
    return G_W;
}

void guest_frame(int dt_ms) {
    g_caret_clock += dt_ms;
    if (g_demo.dirty || (g_caret_clock % 530) < dt_ms) redraw();
}

void guest_mouse(int x, int y, int buttons, int wheel) {
    (void)wheel;
    int prev = g_demo.buttons;
    g_demo.mx = x;
    g_demo.my = y;
    g_demo.buttons = buttons;
    if ((prev & 1) < (buttons & 1)) g_demo.clicks_l++;
    if ((prev & 2) < (buttons & 2)) {
        g_demo.clicks_r++;
        g_demo.ctx_open = 1;
        g_demo.ctx_x = x + 4;
        g_demo.ctx_y = y + 4;
        if (g_demo.ctx_x + 110 > G_W) g_demo.ctx_x = G_W - 110;
        if (g_demo.ctx_y + 88 > TASKBAR_Y) g_demo.ctx_y = TASKBAR_Y - 88;
    }
    /* a left release opens the Start menu from its button, or closes a menu
     * that was open outside it */
    if ((prev & 1) && !(buttons & 1)) {
        if (in_rect(x, y, 0, TASKBAR_Y, 82, 34)) {
            g_demo.start_open = !g_demo.start_open;
            g_demo.ctx_open = 0;
        } else if (g_demo.start_open &&
                   !in_rect(x, y, 0, TASKBAR_Y - 300, 300, 300)) {
            g_demo.start_open = 0;
        } else if (g_demo.ctx_open &&
                   !in_rect(x, y, g_demo.ctx_x, g_demo.ctx_y, 110, 88)) {
            g_demo.ctx_open = 0;
        }
    }
    if (!buttons) g_demo.dirty = 1;
}

static void insert_char(unsigned c) {
    if (c < 32 || c > 126) return;
    caret_clamp();
    char* ln = g_demo.text[g_demo.caret_y];
    size_t len = strlen(ln);
    if (len + 1 >= sizeof g_demo.text[0]) return;
    memmove(ln + g_demo.caret_x + 1, ln + g_demo.caret_x, len - g_demo.caret_x + 1);
    ln[g_demo.caret_x++] = (char)c;
    g_demo.dirty = 1;
}

void guest_key(int vk, int down) {
    if (!down && vk != 0x11) return;
    if (!down) {                                   /* CONTROL release */
        g_ctrl_down = 0;
        return;
    }
    caret_clamp();
    switch (vk) {
    case 0x0D: {                                   /* RETURN */
        if (g_demo.start_open) { g_demo.start_open = 0; break; }
        if (g_demo.text_n < 14) {
            for (int i = g_demo.text_n; i > g_demo.caret_y + 1; i--)
                line_set(i, g_demo.text[i - 1]);
            line_set(g_demo.caret_y + 1, g_demo.text[g_demo.caret_y] + g_demo.caret_x);
            g_demo.text[g_demo.caret_y][g_demo.caret_x] = 0;
            g_demo.caret_y++;
            g_demo.caret_x = 0;
            g_demo.text_n++;
        }
        break;
    }
    case 0x08:                                     /* BACK */
        if (g_demo.caret_x > 0) {
            char* ln = g_demo.text[g_demo.caret_y];
            memmove(ln + g_demo.caret_x - 1, ln + g_demo.caret_x, strlen(ln) - g_demo.caret_x + 1);
            g_demo.caret_x--;
        } else if (g_demo.caret_y > 0) {
            char* prev = g_demo.text[g_demo.caret_y - 1];
            char* cur = g_demo.text[g_demo.caret_y];
            size_t plen = strlen(prev), clen = strlen(cur);
            size_t room = sizeof g_demo.text[0] - plen - 1;
            if (clen > room) clen = room;
            memcpy(prev + plen, cur, clen);
            prev[plen + clen] = 0;
            g_demo.caret_x = (int)plen;
            for (int i = g_demo.caret_y; i < g_demo.text_n - 1; i++)
                line_set(i, g_demo.text[i + 1]);
            g_demo.text_n--;
            g_demo.caret_y--;
        }
        break;
    case 0x25: g_demo.caret_x--; break;            /* LEFT */
    case 0x27: g_demo.caret_x++; break;            /* RIGHT */
    case 0x26: g_demo.caret_y--; break;            /* UP */
    case 0x28: g_demo.caret_y++; break;            /* DOWN */
    case 0x24: g_demo.caret_x = 0; break;          /* HOME */
    case 0x23:                                     /* END */
        g_demo.caret_x = (int)strlen(g_demo.text[g_demo.caret_y]);
        break;
    case 0x1B:                                     /* ESC */
        if (g_ctrl_down)
            g_demo.start_open = !g_demo.start_open;   /* Ctrl+Esc: the Start menu */
        else {
            g_demo.start_open = 0;
            g_demo.ctx_open = 0;
        }
        break;
    case 0x11:                                     /* CONTROL */
        g_ctrl_down = down;
        break;
    default: break;
    }
    caret_clamp();
    g_demo.dirty = 1;
}

void guest_char(unsigned c) {
    insert_char(c);
}

void guest_command(int cmd) {
    if (cmd == WV_CMD_AUDIO_TEST) {
        /* the guest synthesises a "ding" and hands it to the shell's audio
         * output through the glue, exactly as a lifted winmm would push its
         * waveOut buffers */
        static int16_t buf[2 * WV_AUDIO_RATE / 3];   /* 0.33 s stereo */
        int n = WV_AUDIO_RATE / 3;
        for (int i = 0; i < n; i++) {
            float t = (float)i / WV_AUDIO_RATE;
            float env = 1.0f - t * 3.0f;
            float s = 0.6f * sinf(2.0f * 3.14159265f * 523.25f * t) +
                      0.4f * sinf(2.0f * 3.14159265f * 659.25f * t);
            int v = (int)(s * env * 9000.0f);
            buf[2 * i] = (int16_t)v;
            buf[2 * i + 1] = (int16_t)v;
        }
        shell_audio_push(buf, n);
        g_demo.audio_requests++;
    }
}

demo_t* demo_state(void) {
    return &g_demo;
}

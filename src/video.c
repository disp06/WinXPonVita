/*
 * video: portable drawing. See video.h. The 8x8 font is generated from
 * DejaVu Sans Mono by tools/genfont.py and committed as src/font8x8.h.
 */
#include "video.h"
#include "version.h"
#include "font8x8.h"

#include <stdlib.h>
#include <string.h>

int wv_surface_alloc(wv_surface* s, int w, int h) {
    s->w = w;
    s->h = h;
    s->stride = w;
    s->px = (uint32_t*)malloc((size_t)w * h * 4);
    if (!s->px) return 0;
    memset(s->px, 0, (size_t)w * h * 4);
    return 1;
}

void wv_surface_free(wv_surface* s) {
    free(s->px);
    s->px = NULL;
}

void wv_fill(wv_surface* s, int x, int y, int w, int h, uint32_t c) {
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > s->w) w = s->w - x;
    if (y + h > s->h) h = s->h - y;
    if (w <= 0 || h <= 0) return;
    for (int j = y; j < y + h; j++) {
        uint32_t* row = s->px + (size_t)j * s->stride + x;
        for (int i = 0; i < w; i++) row[i] = c;
    }
}

void wv_border(wv_surface* s, wv_rect r, uint32_t c) {
    wv_fill(s, r.x, r.y, r.w, 1, c);
    wv_fill(s, r.x, r.y + r.h - 1, r.w, 1, c);
    wv_fill(s, r.x, r.y, 1, r.h, c);
    wv_fill(s, r.x + r.w - 1, r.y, 1, r.h, c);
}

static uint32_t lerp_row(uint32_t top, uint32_t bottom, int t256) {
    /* interpolate a 0xAARRGGBB colour, t256 = 0..256 */
    uint32_t c = 0xFF000000u;
    for (int ch = 16; ch >= 0; ch -= 8) {
        int ca = (int)((top >> ch) & 0xFF), cb = (int)((bottom >> ch) & 0xFF);
        c |= (uint32_t)(ca + (cb - ca) * t256 / 256) << ch;
    }
    return c;
}

void wv_vgradient(wv_surface* s, wv_rect r, uint32_t top, uint32_t bottom) {
    for (int j = 0; j < r.h; j++)
        wv_fill(s, r.x, r.y + j, r.w, 1,
                lerp_row(top, bottom, r.h ? j * 256 / r.h : 0));
}

int wv_text_w(const char* t, int scale) {
    return (int)strlen(t) * 8 * scale;
}

void wv_text(wv_surface* s, int x, int y, const char* t, uint32_t c, int scale) {
    for (const char* p = t; *p; p++, x += 8 * scale) {
        unsigned char ch = (unsigned char)*p;
        if (ch < 32 || ch > 126) continue;
        const uint8_t* g = wv_font8x8[ch - 32];
        for (int row = 0; row < 8; row++) {
            for (int col = 0; col < 8; col++) {
                if ((g[row] >> (7 - col)) & 1) {
                    if (scale == 1)
                        wv_fill(s, x + col, y + row, 1, 1, c);
                    else
                        wv_fill(s, x + col * scale, y + row * scale, scale, scale, c);
                }
            }
        }
    }
}

void wv_circle(wv_surface* s, int cx, int cy, int r, uint32_t c) {
    if (r <= 0) return;
    int x = r, y = 0, err = 1 - r;
    while (x >= y) {
        int pts[8][2] = { { cx + x, cy + y }, { cx + y, cy + x }, { cx - y, cy + x }, { cx - x, cy + y },
                          { cx - x, cy - y }, { cx - y, cy - x }, { cx + y, cy - x }, { cx + x, cy - y } };
        for (int i = 0; i < 8; i++)
            if (pts[i][0] >= 0 && pts[i][0] < s->w && pts[i][1] >= 0 && pts[i][1] < s->h)
                s->px[(size_t)pts[i][1] * s->stride + pts[i][0]] = c;
        y++;
        if (err < 0) err += 2 * y + 1;
        else { x--; err += 2 * (y - x) + 1; }
    }
}

void wv_blit_scale(wv_surface* dst, wv_rect dr,
                   const uint32_t* src, int sw, int sh, int spitch) {
    if (dr.w <= 0 || dr.h <= 0) return;
    for (int j = 0; j < dr.h; j++) {
        int sy = j * sh / dr.h;
        if (sy >= sh) sy = sh - 1;
        const uint32_t* srow = src + (size_t)sy * spitch;
        uint32_t* drow = dst->px + (size_t)(dr.y + j) * dst->stride + dr.x;
        for (int i = 0; i < dr.w; i++)
            drow[i] = srow[i * sw / dr.w];
    }
}

void wv_sprite_scale(wv_surface* dst, int dx, int dy,
                     const uint8_t* idx, int sw, int sh,
                     const uint32_t* pal, int num, int den) {
    int dw = sw * num / den, dh = sh * num / den;
    for (int j = 0; j < dh; j++) {
        int sy = j * den / num;
        if (sy >= sh) sy = sh - 1;
        for (int i = 0; i < dw; i++) {
            int sx = i * den / num;
            if (sx >= sw) sx = sw - 1;
            uint8_t v = idx[sy * sw + sx];
            if (!v) continue;
            int px = dx + i, py = dy + j;
            if (px >= 0 && px < dst->w && py >= 0 && py < dst->h)
                dst->px[(size_t)py * dst->stride + px] = pal[v];
        }
    }
}

/* the classic white arrow with a black outline (12x19, hotspot 0,0) */
static const uint8_t k_cursor[19 * 12] = {
    1,0,0,0,0,0,0,0,0,0,0,0,
    1,1,0,0,0,0,0,0,0,0,0,0,
    1,2,1,0,0,0,0,0,0,0,0,0,
    1,2,2,1,0,0,0,0,0,0,0,0,
    1,2,2,2,1,0,0,0,0,0,0,0,
    1,2,2,2,2,1,0,0,0,0,0,0,
    1,2,2,2,2,2,1,0,0,0,0,0,
    1,2,2,2,2,2,2,1,0,0,0,0,
    1,2,2,2,2,2,2,2,1,0,0,0,
    1,2,2,2,2,2,2,2,2,1,0,0,
    1,2,2,2,2,2,2,1,1,1,1,0,
    1,2,2,1,2,2,1,2,0,0,0,0,
    1,2,1,0,1,2,1,2,1,0,0,0,
    1,1,0,0,0,1,2,1,2,1,0,0,
    1,0,0,0,0,0,1,2,1,2,1,0,
    0,0,0,0,0,0,0,1,2,1,2,1,
    0,0,0,0,0,0,0,0,1,2,2,1,
    0,0,0,0,0,0,0,0,0,1,1,1,
    0,0,0,0,0,0,0,0,0,0,0,0,
};

void wv_draw_cursor(wv_surface* s, int gx, int gy, int num, int den) {
    uint32_t pal[3] = { 0, 0xFF000000u, 0xFFFFFFFFu };   /* index 1 black, 2 white */
    wv_sprite_scale(s, gx, gy, k_cursor, 12, 19, pal, num, den);
}

void wv_button(wv_surface* s, wv_rect r, const char* label,
               int pressed, int toggled) {
    uint32_t top = pressed ? 0xFFB8BCC4 : 0xFFE8EBF0;
    uint32_t bot = pressed ? 0xFFD8DCE2 : 0xFFAEB2BA;
    wv_vgradient(s, r, top, bot);
    wv_border(s, r, pressed ? 0xFF606468 : 0xFF50565E);
    if (toggled)
        wv_fill(s, r.x + 1, r.y + 1, r.w - 2, 2, 0xFF3A6EA5);
    int tw = wv_text_w(label, 1);
    wv_text(s, r.x + (r.w - tw) / 2, r.y + (r.h - 8) / 2 + (pressed ? 1 : 0),
            label, pressed ? 0xFF202830 : 0xFF1A2038, 1);
    if (toggled)
        wv_fill(s, r.x + r.w - 6, r.y + r.h - 6, 3, 3, 0xFFC34E00);
}

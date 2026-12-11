/*
 * video: the portable framebuffer compositor. Everything the user sees is
 * drawn into one plain 32-bit surface in memory (960x544); the platform
 * backend (SDL2 on PC/Vita, the headless test) only presents that surface.
 * No GPU API, no SDL types here - this file is what the headless smoke test
 * exercises on a build machine without any SDK installed.
 */
#ifndef WV_VIDEO_H
#define WV_VIDEO_H

#include <stdint.h>

typedef struct { int x, y, w, h; } wv_rect;

typedef struct {
    int w, h, stride;      /* stride in pixels */
    uint32_t* px;          /* 0xAARRGGBB (little-endian memory) */
} wv_surface;

int  wv_surface_alloc(wv_surface* s, int w, int h);
void wv_surface_free(wv_surface* s);

/* primitives */
void wv_fill(wv_surface* s, int x, int y, int w, int h, uint32_t c);
void wv_border(wv_surface* s, wv_rect r, uint32_t c);
void wv_vgradient(wv_surface* s, wv_rect r, uint32_t top, uint32_t bottom);
void wv_text(wv_surface* s, int x, int y, const char* t, uint32_t c, int scale);
int  wv_text_w(const char* t, int scale);
void wv_circle(wv_surface* s, int cx, int cy, int r, uint32_t c);
/* nearest-neighbour scale blit of a 32-bit source surface into dst rect */
void wv_blit_scale(wv_surface* dst, wv_rect dr,
                   const uint32_t* src, int sw, int sh, int spitch);
/* an indexed sprite (0 = transparent) scaled by num/den, nearest neighbour */
void wv_sprite_scale(wv_surface* dst, int dx, int dy,
                     const uint8_t* idx, int sw, int sh,
                     const uint32_t* pal, int num, int den);

/* the classic arrow cursor, 12x19, hotspot at (0,0); drawn at the guest's
 * own scale, exactly where win32k would draw it */
void wv_draw_cursor(wv_surface* s, int gx, int gy, int num, int den);

/* a shell push button (silver, XP-ish); pressed/toggled states */
void wv_button(wv_surface* s, wv_rect r, const char* label,
               int pressed, int toggled);

#endif /* WV_VIDEO_H */

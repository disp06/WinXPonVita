/*
 * headless: the smoke test. Builds without SDL or any Vita SDK: it drives
 * the portable shell (touch events, pad buttons, panel taps, the scripted
 * IME) and asserts the demo guest reacts, dumping composed frames as PPM
 * for a human/visual check. Exit code 0 = everything passed.
 *
 *   gcc -std=gnu11 -fsanitize=address -I src tests/headless.c src/core... 
 *   (see CMake: -DBUILD_HEADLESS=ON)
 */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "shell.h"
#include "input.h"
#include "audio.h"
#include "ime.h"
#include "video.h"
#include "version.h"
#include "demo_guest.h"
#include "glue.h"

static int g_frames;

static void run(int n) {
    for (int i = 0; i < n; i++) {
        shell_frame(16);
        g_frames++;
    }
}

static void dump(const char* path) {
    wv_surface* f = shell_framebuf();
    FILE* out = fopen(path, "wb");
    if (!out) {
        perror(path);
        return;
    }
    fprintf(out, "P6\n%d %d\n255\n", f->w, f->h);
    for (int j = 0; j < f->h; j++)
        for (int i = 0; i < f->w; i++) {
            uint32_t c = f->px[(size_t)j * f->stride + i];
            unsigned char rgb[3] = { (unsigned char)(c >> 16), (unsigned char)(c >> 8),
                                     (unsigned char)c };
            fwrite(rgb, 1, 3, out);
        }
    fclose(out);
    printf("wrote %s\n", path);
}

static void tap(int sx, int sy) {
    input_finger(0, 0, sx, sy);
    run(2);
    input_finger(2, 0, sx, sy);
    run(2);
}

#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);  \
            exit(1);                                                         \
        }                                                                    \
    } while (0)

int main(void) {
    demo_t* d;

    CHECK(audio_init());
    shell_init();
    CHECK(shell_framebuf() && shell_framebuf()->px);
    CHECK(guest_surface() && guest_pitch() == WV_GUEST_W);
    run(3);
    dump("shot1_boot.ppm");

    /* --- drag: down inside the guest, move past the threshold, up --- */
    d = demo_state();
    int old_mx = d->mx, old_my = d->my;
    input_finger(0, 0, 400, 270);
    run(1);
    input_finger(1, 0, 500, 330);       /* 107 px away: a drag, left held */
    run(1);
    input_finger(2, 0, 500, 330);
    run(1);
    CHECK(d->mx != old_mx || d->my != old_my);
    int exp_gx = (500 - WV_GUEST_OX) * WV_GUEST_W / WV_GUEST_VW;
    int exp_gy = 330 * WV_GUEST_H / WV_GUEST_VH;
    CHECK(abs(d->mx - exp_gx) <= 2);
    CHECK(abs(d->my - exp_gy) <= 2);
    CHECK(d->buttons == 0);             /* released */

    /* --- double tap --- */
    int clicks_before = d->clicks_l;
    tap(300, 200);
    tap(306, 204);
    run(1);
    CHECK(d->clicks_l >= clicks_before + 3);   /* 1 + 1 + the extra double */

    /* --- two-finger tap: right click, context menu --- */
    input_finger(0, 0, 600, 300);
    run(1);
    input_finger(0, 1, 620, 300);       /* second finger */
    run(1);
    input_finger(2, 1, 620, 300);
    input_finger(2, 0, 600, 300);
    run(1);
    CHECK(d->clicks_r == 1);
    CHECK(d->ctx_open == 1);

    /* --- panel: Start menu (Ctrl+Esc) --- */
    wv_rect rb = shell_button_rect(WV_BTNUI_START);
    tap(rb.x + rb.w / 2, rb.y + rb.h / 2);
    run(1);
    CHECK(d->start_open == 1);
    dump("shot2_startmenu.ppm");
    tap(rb.x + rb.w / 2, rb.y + rb.h / 2);
    run(1);
    CHECK(d->start_open == 0);

    /* --- panel: keyboard -> scripted IME types "hello" + Enter --- */
    rb = shell_button_rect(WV_BTNUI_KB);
    input_finger(0, 0, rb.x + rb.w / 2, rb.y + rb.h / 2);   /* panels act on down */
    CHECK(ime_active());
    run(10);                            /* the headless IME types over 3 polls */
    CHECK(!ime_active());
    input_finger(2, 0, rb.x + rb.w / 2, rb.y + rb.h / 2);
    char line[128];
    snprintf(line, sizeof line, "%s", d->text[d->caret_y > 0 ? d->caret_y - 1 : 0]);
    CHECK(strstr(line, "hello") != NULL);
    CHECK(d->text_n == 5);              /* Enter made a new line */
    dump("shot3_typed.ppm");

    /* --- panel: sound test -> PCM pushed through the glue --- */
    long pushed_before = audio_dbg_pushed();
    rb = shell_button_rect(WV_BTNUI_SOUND);
    tap(rb.x + rb.w / 2, rb.y + rb.h / 2);
    run(1);
    CHECK(d->audio_requests == 1);
    CHECK(audio_dbg_pushed() > pushed_before);
    int16_t sink[2 * 512];
    for (int i = 0; i < 20; i++) audio_mix(sink, 512);   /* pull the whole ding */
    CHECK(audio_dbg_peak() > 100);

    /* --- dpad: arrow key to the guest --- */
    input_char('X');                    /* give the caret a position to leave */
    int cx = d->caret_x;
    CHECK(cx > 0);
    input_button(WV_BTN_DLEFT, 1);
    run(1);
    input_button(WV_BTN_DLEFT, 0);
    run(1);
    CHECK(d->caret_x == cx - 1);

    /* --- stick nudges the mouse --- */
    int smx = d->mx;
    input_stick(32767, 0);
    run(10);
    input_stick(0, 0);
    CHECK(d->mx > smx);

    run(2);
    dump("shot4_final.ppm");

    shell_quit();
    audio_quit();
    printf("headless: all checks passed (%d frames)\n", g_frames);
    return 0;
}

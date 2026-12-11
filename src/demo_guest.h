/*
 * demo_guest: debug access for tests (headless smoke test reads the demo
 * state to assert the shell pipeline works end to end).
 */
#ifndef WV_DEMO_GUEST_H
#define WV_DEMO_GUEST_H

typedef struct {
    int mx, my, buttons;
    int clicks_l, clicks_r, dbl;
    int start_open, ctx_open;
    int ctx_x, ctx_y;                  /* the context menu's anchor */
    int caret_x, caret_y;
    int text_n;
    char text[14][70];
    int audio_requests;
    int dirty;
} demo_t;

demo_t* demo_state(void);

#endif /* WV_DEMO_GUEST_H */

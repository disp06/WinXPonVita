/*
 * ime: see ime.h. The finished text goes to the guest one character at a
 * time (guest_char), printable ASCII also as real VK press/release pairs
 * (so the guest's keyboard state stays sane), and a final Enter key.
 */
#include "ime.h"
#include "glue.h"
#include "input.h"

#include <string.h>

static int g_active;
static unsigned short g_buf[256];
static unsigned short g_title[64];
static unsigned short g_initial[64];

/* "ascii text" -> UTF-16 static buffer */
static void to16(unsigned short* out, int cap, const char* s) {
    int i = 0;
    for (; s[i] && i + 1 < cap; i++) out[i] = (unsigned short)(unsigned char)s[i];
    out[i] = 0;
}

static void vk_for(unsigned c, int* vk, int* shift) {
    *vk = 0;
    *shift = 0;
    if (c >= 'A' && c <= 'Z') { *vk = (int)c; *shift = 1; }
    else if (c >= 'a' && c <= 'z') *vk = (int)(c - 'a' + 'A');
    else if (c >= '0' && c <= '9') *vk = (int)c;
    else if (c == ' ') *vk = WV_VK_SPACE;
    else if (c == '\n' || c == '\r') *vk = WV_VK_RETURN;
    else if (c == '\t') *vk = WV_VK_TAB;
    else if (c == 8) *vk = WV_VK_BACK;
}

static void deliver(const unsigned short* text) {
    for (int i = 0; text[i]; i++) {
        unsigned c = text[i];
        guest_char(c);
        if (c < 0x80) {
            int vk, shift;
            vk_for(c, &vk, &shift);
            if (vk) {
                if (shift) guest_key(WV_VK_SHIFT, 1);
                guest_key(vk, 1);
                guest_key(vk, 0);
                if (shift) guest_key(WV_VK_SHIFT, 0);
            }
        }
    }
    guest_key(WV_VK_RETURN, 1);
    guest_key(WV_VK_RETURN, 0);
}

int ime_active(void) {
    return g_active;
}

void ime_open(const char* title, const char* initial_ascii) {
    if (g_active) return;
    to16(g_title, 64, title ? title : "Text");
    to16(g_initial, 64, initial_ascii ? initial_ascii : "");
    if (ime_platform_open(g_title, g_initial))
        g_active = 1;
}

void ime_poll(void) {
    if (!g_active) return;
    int r = ime_platform_poll(g_buf, 255);
    if (r != 0) {
        g_active = 0;
        if (r == 1)
            deliver(g_buf);
    }
}

/*
 * w2kx_vita.h: the display/input contract between THIS shell and
 * pcrecomp's w32kposix.c win32k layer (the one that draws Windows 2000/XP's
 * lifted user32 + gdi32 into an offscreen framebuffer on POSIX hosts).
 *
 * On Linux, sp00nznet's shell composites that framebuffer in an X11 window
 * and injects input through w2kx_script_arg (--click X,Y@T, --post M,W,L@T,
 * --type ID=TEXT@T over the virtual clock). The Vita has no X11 and no
 * fork, so this shell composites directly (shell.c scales guest_surface()
 * into its 960x544 frame) and injects input live.
 *
 * The upstream side of this contract is a small patch to pcrecomp (four
 * entry points, see docs/integration-pcrecomp.md): w32kposix.c already has
 * everything else. Until it lands, WITH_GUEST_PCRECOMP cannot link - the
 * demo guest (src/demo_guest.c) stands in behind the same glue API.
 */
#ifndef WV_W2KX_VITA_H
#define WV_W2KX_VITA_H

#include <stdint.h>

/* the win32k screen's framebuffer, after w2kx_install(cx, cy, fontdir):
 * a 32-bit 0xAARRGGBB surface, exactly what the shell's scaler blits */
int      w2kx_vita_fb(int* w, int* h, int* pitch);

/* input injection, in guest screen coordinates (the shell converts its
 * touch/mouse and 960x544 layout into the guest's cx x cy) */
void     w2kx_vita_mouse(int x, int y, int buttons, int wheel);
void     w2kx_vita_key(int vk, int down);
void     w2kx_vita_char(unsigned c);

#endif /* WV_W2KX_VITA_H */

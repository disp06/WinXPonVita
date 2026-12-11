/*
 * WinXP Recomp (PS Vita shell) - global constants.
 */
#ifndef WV_VERSION_H
#define WV_VERSION_H

#define WV_NAME     "WinXP Recomp"
#define WV_VER      "0.1.0"

/* the Vita screen */
#define WV_SCREEN_W 960
#define WV_SCREEN_H 544

/* the guest screen: what Windows XP's explorer opens (sp00nznet/winxp runs
 * its own 800x600 screen), scaled into the middle of the Vita display */
#define WV_GUEST_W  800
#define WV_GUEST_H  600

/* the guest's rectangle on screen, computed from the fit-height scale
 * (544/600): 725x544, centred, the side bars carry the shell's panels */
#define WV_GUEST_VW 725
#define WV_GUEST_VH 544
#define WV_GUEST_OX ((WV_SCREEN_W - WV_GUEST_VW) / 2)   /* 117 */
#define WV_GUEST_OY 0

#endif /* WV_VERSION_H */

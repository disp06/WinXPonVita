/*
 * nthost_vita: pcrecomp's POSIX runtime hosting Windows XP's lifted
 * userland on the PS Vita - the Vita counterpart of src/nthost_linux.c
 * (sp00nznet/winxp), which runs Windows 2000's own cmd.exe / winmine /
 * explorer on Linux with NO emulator and NO Wine. The guest's int 2Eh is
 * answered on POSIX by pcrecomp's runtime/native32/ntposix.c; win32k is
 * w32kposix.c drawing into an offscreen framebuffer that THIS shell
 * composites (see w2kx_vita.h).
 *
 *   WITH_GUEST_PCRECOMP=ON  requires:
 *     - a pcrecomp checkout at -DPCRECOMP=/path (github.com/sp00nznet/pcrecomp),
 *     - the winxp repo's lifted modules built from YOUR OWN XP CD
 *       (work/rebased-shell, work/sys - never shipped, see README),
 *     - the small w32kposix display patch this repo's docs specify.
 *
 * Build state: the demo guest (src/demo_guest.c) is the default guest;
 * this file compiles only with WITH_GUEST_PCRECOMP=ON and is a SCAFFOLD:
 * every point where Vita-specific work is still needed is marked VITA-WORK.
 */
#if WITH_GUEST_PCRECOMP

#include "../glue.h"
#include "../audio.h"
#include "w2kx_vita.h"

#include "ntposix.h"
#include "w32kposix.h"

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---- the guest's module set -------------------------------------------
 * Windows XP's userland, every module rebased to its base (winxp's
 * tools/fetch_xp.sh). This table is ntcalc's (winxp CMakeLists,
 * XP_ACC_MODS); a different accessory or explorer needs the matching set.
 * The files are DATA here (ntp_map reads a rebased PE image): they live
 * read-only in app0:/sys or in ux0:/data/winxpvita/sys. */
static const struct { const char* name; uint32_t base; } g_mods[] = {
    { "calc.exe", 0x01000000u },
    { "ntdll.dll", 0x20000000u }, { "kernel32.dll", 0x20100000u },
    { "msvcrt.dll", 0x20200000u }, { "user32.dll", 0x20300000u },
    { "gdi32.dll", 0x20400000u },
    { "comctl32.dll", 0x20800000u }, { "shlwapi.dll", 0x20900000u },
    { "shell32.dll", 0x21000000u }, { "comdlg32.dll", 0x21A00000u },
    { "winmm.dll", 0x21E00000u }, { "winspool.drv", 0x21F00000u },
    { "rpcrt4.dll", 0x22000000u }, { "secur32.dll", 0x22100000u },
    { "uxtheme.dll", 0x22600000u }, { "imm32.dll", 0x22700000u },
    { "sxs\\Microsoft.Windows.Common-Controls\\comctl32.dll", 0x22400000u },
};
#define NMODS ((int)(sizeof g_mods / sizeof g_mods[0]))

#define NTDLL  0x20000000u
#define USER32 0x20300000u
#define GDI32  0x20400000u

/* ---- sound: the shell's audio behind winmm ----------------------------
 * XP's winmm is lifted; until pcrecomp answers its waveOut syscalls, the
 * host proxies the DLL the way nthost_linux.c proxies it - except our
 * PlaySoundW really plays: it parses the profile's .wav (the file box)
 * and pushes PCM into the shell's audio output. This is the sound of
 * notepad's ding and the Explorer clicks. */
static void vita_PlaySoundW(void) {
    /* ARG/RET as in nthost_linux.c: (pszSound, hmod, fdwSound) -> BOOL */
    uint32_t snd = MEM32(g_esp + 4);
    g_eax = 1;
    g_esp += 4 + 12;
    if (!snd || (MEM32(g_esp - 16 + 12) & 0x00020000u)) return;  /* SND_MEMORY | async: v1 plays files only */
    /* VITA-WORK(sound): read the wav from the file box (ntp_mount root),
     * parse RIFF/fmt /data, push PCM frames through shell_audio_push().
     * Interface exists, parsing is ~60 lines; see docs/integration. */
    (void)snd;
}

static const ntp_stub_t g_winmm[] = {
    { "PlaySoundW", 3, vita_PlaySoundW },
    { "PlaySoundA", 3, vita_PlaySoundW },
};

/* ---- the guest thread ------------------------------------------------- */

static char g_root[256] = "ux0:/data/winxpvita/profile";
static char g_sys[256]  = "ux0:/data/winxpvita/sys";
static char g_nls[256]  = "ux0:/data/winxpvita/sys";
static int g_screen_w   = 800;          /* the guest's screen: what explorer opens */
static int g_screen_h   = 600;

static void* host_main(void* rcp) {
    /* VITA-WORK(fs): ship a profile skeleton (registry box files, NLS) to
     * ux0:/data/winxpvita on first run, or read everything from app0:.
     * ntp_mount maps guest C: onto a host directory; Vita Newlib fopen
     * speaks sceIo underneath, so ntposix needs no file-layer change. */
    ntp_init();
    ntp_mount("C:", g_root);
    ntp_mount("C:\\WINNT\\system32", g_sys);   /* XP: C:\WINDOWS\system32 - keep
                                    the win2000 layout until ntguest.h says otherwise */
    ntp_regbox("ux0:/data/winxpvita/regbox.reg");

    for (int i = 0; i < NMODS; i++) {
        char p[512];
        snprintf(p, sizeof p, "%s/%s", g_sys, g_mods[i].name);
        if (!ntp_map(p, g_mods[i].base, g_mods[i].name)) {
            fprintf(stderr, "nthost_vita: cannot map %s\n", p);
            *(int*)rcp = 1;
            return NULL;
        }
    }
    ntp_proxy("winmm.dll", g_winmm, sizeof g_winmm / sizeof g_winmm[0]);
    ntp_syscalls(NTDLL);
    {   /* user32 + gdi32 lifted: win32k is w32kposix.c, displayed by this shell */
        uint32_t w[2] = { USER32, GDI32 };
        char names[512];
        snprintf(names, sizeof names, "%s/win32k_5102600.txt", g_sys);
        ntp_win32k(w, 2, names);
        w2kx_install(g_screen_w, g_screen_h, g_sys);   /* fonts from the sys dir */
    }
    ntp_clock_virtual();       /* VITA-WORK(time): real clock once dialogs run */

    {   /* csrss's \NLS sections, from the CD's own NLS files */
        static const char* sec[][2] = {
            { "\\NLS\\NlsSectionUnicode", "unicode.nls" }, { "\\NLS\\NlsSectionCType", "ctype.nls" },
            { "\\NLS\\NlsSectionLocale", "locale.nls" }, { "\\NLS\\NlsSectionSortkey", "sortkey.nls" },
            { "\\NLS\\NlsSectionSortTbls", "sorttbls.nls" }, { "\\NLS\\NlsSectionCP1252", "c_1252.nls" },
            { "\\NLS\\NlsSectionCP437", "c_437.nls" }, { "\\NLS\\NlsSectionLANG_INTL", "l_intl.nls" },
        };
        for (size_t i = 0; i < sizeof sec / sizeof sec[0]; i++) {
            char f[512];
            snprintf(f, sizeof f, "%s/%s", g_nls, sec[i][1]);
            ntp_section_file(sec[i][0], f);
        }
    }

    uint32_t exe = g_mods[0].base;
    if (!ntp_boot(NTDLL, exe,
                  L"C:\\WINNT\\system32\\calc.exe",
                  L"calc.exe",
                  L"C:\\WINNT\\system32;C:\\WINNT",
                  "C:\\", g_nls, 0x0300 /* SP3 as OSCSDVersion */)) {
        *(int*)rcp = 1;
        return NULL;
    }
    w2kx_start();              /* this thread becomes a GUI thread */

    uint32_t entry = exe + MEM32(exe + MEM32(exe + 0x3C) + 0x28);
    fprintf(stderr, "nthost_vita: %u lifted functions, entering 0x%08X\n",
            recomp_dispatch_count, entry);
    ntp_call(entry, 0, NULL);
    *(int*)rcp = (int)g_eax;
    return NULL;
}

/* ---- the glue, shell side --------------------------------------------- */

void guest_init(void) {
    /* VITA-WORK(threads): nthost_linux gives the host thread a 256 MB stack
     * because lifted calls nest on the host stack. The Vita caps pthread
     * stacks far below that; start at the SDK maximum, measure the real
     * high-water mark with ntcalc, and if the cap is hit, the pcrecomp-side
     * fix is per-call trampolining (documented in integration-pcrecomp.md).
     * Boot the guest on its own thread so the shell's stays responsive. */
    pthread_attr_t at;
    pthread_t t;
    static int rc;
    pthread_attr_init(&at);
    pthread_attr_setstacksize(&at, 8u << 20);   /* VITA-WORK: find the ceiling */
    if (pthread_create(&t, &at, host_main, &rc)) return;
    /* v1 keeps it synchronous: the demo shell hosts one app at a time */
    pthread_join(t, NULL);
}

void guest_quit(void) {}

void* guest_surface(void) {
    /* VITA-WORK(w2kx): once the w32kposix display patch lands, its fb pointer
     * comes back from w2kx_vita_fb() and is returned here; the shell blits
     * it exactly like the demo's 800x600 surface. Until then: NULL. */
    int w, h, pitch;
    w2kx_vita_fb(&w, &h, &pitch);
    return NULL;
}

int guest_pitch(void) {
    int w = 0, h = 0, p = 0;
    w2kx_vita_fb(&w, &h, &p);
    return p;
}

void guest_frame(int dt_ms) {
    (void)dt_ms;   /* the guest draws from its own thread; nothing per-frame */
}

void guest_mouse(int x, int y, int buttons, int wheel) {
    w2kx_vita_mouse(x, y, buttons, wheel);
}

void guest_key(int vk, int down) {
    w2kx_vita_key(vk, down);
}

void guest_char(unsigned c) {
    w2kx_vita_char(c);
}

void guest_command(int cmd) {
    (void)cmd;   /* WV_CMD_AUDIO_TEST is the demo's; sound flows via winmm */
}

#else  /* !WITH_GUEST_PCRECOMP: the demo guest is linked instead; keep the
          build green and the option visible in cmake . */

int wv_nthost_vita_not_built;

#endif /* WITH_GUEST_PCRECOMP */

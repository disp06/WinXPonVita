/*
 * main: the entry point. On the Vita, ask for the full CPU clock and hand
 * the exit code to the OS; on a PC this is an ordinary program (handy for
 * developing the shell without a device).
 */
#include "backends/app.h"

#ifdef __vita__
#include <psp2/kernel/processmgr.h>
#include <psp2/power.h>

int main(int argc, char** argv) {
    (void)argc;
    (void)argv;
    scePowerSetClockFrequency(444, 444, 222);
    int rc = app_run();
    sceKernelExitProcess(rc);
    return rc;
}

#else

int main(int argc, char** argv) {
    (void)argc;
    (void)argv;
    return app_run();
}

#endif /* __vita__ */

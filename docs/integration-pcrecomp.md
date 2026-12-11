# Integration: running the real XP guest (pcrecomp) on the Vita

This is the honest plan. The shell (this repo) is done and testable; the guest
is sp00nznet's static recompilation and needs the work listed here. Read it
together with [pcrecomp's own docs](https://github.com/sp00nznet/pcrecomp) and
[winxp's README](https://github.com/sp00nznet/winxp).

## Why this is plausible at all

The Vista-era "just port it" instinct would be an emulator - but that is not
what winxp is, and not what the Vita needs. The relevant fact is pcrecomp's
**POSIX path**: `src/nthost_linux.c` already runs Windows 2000's *fully
lifted* userland (its own ntdll, kernel32, msvcrt, user32, gdi32) on Linux
with

- `runtime/native32/ntposix.c` answering the guest's `int 2Eh` syscalls in
  plain portable C (`ntp_init`, `ntp_mount`, `ntp_map`, `ntp_proxy`,
  `ntp_syscalls`, `ntp_win32k`, `ntp_boot`, `ntp_call`),
- `runtime/native32/w32kposix.c` as win32k: user32/gdi32 services answered and
  drawn **into an offscreen 32-bit framebuffer** ("no X11, no Wine"),
- no x86 assembly anywhere on this path (the x86 inline-asm bridge exists only
  for hosting *unlifted* Windows DLLs, which the fully-lifted path never uses),
- guest SEH handled in software (`seh32.c`, `eh32.c`).

That path is the Vita path. The lifted C from your CD compiles as ordinary C
for `arm-vita-eabi`; memory stays behind the `MEM32` accessors
(`RECOMP_FLAT_MEMORY`); guest PE images are mapped as data at their fixed
bases. The Vita shell composites w32kposix's framebuffer the way the Linux
shell composites it - just without X11 and without fork.

## The four work items

### 1. The w32kposix display/input shim (small upstream patch)

`w32kposix.c` draws offscreen; on Linux an X11 shell composites it. This repo
defines the contract for a Vita backend in `src/host/w2kx_vita.h`:

```c
int      w2kx_vita_fb(int* w, int* h, int* pitch);       /* the framebuffer */
void     w2kx_vita_mouse(int x, int y, int buttons, int wheel);
void     w2kx_vita_key(int vk, int down);
void     w2kx_vita_char(unsigned c);
```

Upstream, that is roughly four exported entry points in/next to w32kposix.c
(expose the surface, accept a click/key/char) - the same services the Linux
shell already drives through `w2kx_script_arg` (`--click X,Y@T`,
`--post M,W,L@T`, `--type ID=TEXT@T`) and the virtual clock. Until the patch
lands, an *unpatched* scripted mode is possible on-device (feed the script
primitives per frame over `ntp_clock_virtual`), but it is a testing tool, not
the product.

### 2. Thread stacks (the real risk)

`nthost_linux.c` boots the guest on a pthread with a **256 MB stack** because
lifted calls nest on the host stack. The Vita caps user pthread stacks far
below that (the SDK ceiling needs measuring; plan for tens of MB, not 256).

Order of attack:
1. boot `ntcalc` with the largest stack the SDK accepts and measure the actual
   high-water mark (`SceKernelThreadInfo`/stack fill pattern);
2. if the ceiling bites, the fix lives in pcrecomp's recomp32 layer, not the
   host: flatten the nesting per trampoline (it already owns every
   guest->host and host->guest crossing);
3. drop the demo shell's thread to a small stack - the shell needs no depth.

This item is why the plan starts with one accessory at a time, not explorer.

### 3. Process creation without fork

Explorer launches accessories through `CreateProcessW`; the Linux host forks
real child processes (`fork`/`execv`, the `[guard]` launch path). The Vita has
no fork. Two options, in order of preference:

- **in-process**: `CreateProcessW` is `ntp_replace`d with a host function that
  maps the child's (rebased) module set into the same guest address space and
  enters it - pcrecomp already has the machinery (`native32_modules_map`,
  `ntp_map`); the runtime's one-process model matches the Vita's.
- **a second VPK instance** per accessory (the launcher bubble starts
  `ntcalc-vita` with the guest's command line): zero runtime changes, worse UX.

Accessories-first scope (ntcalc, ntwinmine, ntnotepad as their own boots)
avoids this entirely; explorer needs it.

### 4. Sound (the shell's audio behind winmm)

XP's winmm is lifted already (it is in the accessory module set). Two steps:

- **v1 (host proxy, works with what exists today):** `ntp_proxy("winmm.dll", ...)`
  answers `PlaySoundW/A` in the host - parse the profile's WAV (RIFF/fmt/data)
  and push PCM through the glue's `shell_audio_push` into the mixer. This gives
  notepad's ding, explorer's clicks and the Critical Stop sound. The scaffold
  in `src/host/nthost_vita.c` shows the stub shape (`ARG`/`RET` as in
  `nthost_linux.c`).
- **v2 (runtime addition):** answer waveOut's syscalls (the lifted winmm's
  `waveOutOpen/Write/Prepare...` go through the same `int 2Eh` gate) with a
  ring-backed implementation; the glue is already a zero-copy-friendly SPSC.

## The build pipeline

1. **On a PC**, exactly as winxp's README: run `Setup.cmd` with *your own*
   Windows XP SP3 CD image. That produces `work/sys` (the CD's modules),
   `work/rebased-shell` (every module at its fixed base) and `src/gen/`
   (the lifted C), plus the win32k name table (`work/names/win32k.txt`).
2. **On-device data**, copied over USB/FTP to `ux0:/data/winxpvita/`:
   - `sys/` - the rebased modules + `.nls` files + `win32k_5102600.txt`
     (the name table; XP's numbers, `tools/w32k_names.py "Windows XP" SP3`);
   - `profile/` - the file box (Bliss, luna.msstyles, sounds).
   The module files are read as *data* by `ntp_map` - nothing executes from
   them, which is also why they can live on read-only media.
3. **Cross-compile**: add the generated C to the Vita target (CMake already
   switches guests on `-DWITH_GUEST_PCRECOMP=ON`):
   ```sh
   cmake -B build -DCMAKE_TOOLCHAIN_FILE=$VITASDK/share/vita.toolchain.cmake \
         -DWITH_GUEST_PCRECOMP=ON -DPCRECOMP=/path/to/pcrecomp
   cmake --build build
   ```
   The first cross-compilation of an accessory's lift is where any host-side
   x86 assumption will surface - budget a debugging day per surprise; the
   POSIX host is the reference to diff against (`nthost_linux.c` runs the
   same lifts on x86-64 Linux).

## Memory math (why explorer comes last)

- The Vita gives an app ~256 MB of user RAM.
- winxp's explorer build maps explorer + 40 DLLs; upstream had to build it as
  one library per module because even a single 2 GB-space image of the set was
  ~450 MB on x86. Lifted C compiles to roughly the same order of magnitude per
  function as the x86 original.
- Accessories (calc: exe + ntdll + kernel32 + msvcrt + user32 + gdi32 +
  ~11 DLLs of XP's set) are two orders of magnitude smaller than the full
  shell set.
- Conclusion: `ntcalc`/`ntwinmine`/`ntnotepad` first (they map in well under
  the budget even at ARM sizes), `cmd` next, explorer only after the parts
  build is measured per-module on the Vita, with `-Os` and per-part
  lazy mapping if needed. The 444 MHz Cortex-A9 will make explorer slow
  regardless; accessories are the win.

## Where changes belong upstream

pcrecomp is the shared runtime for win2000/winxp/win95/win98/winnt4. The
natural split (and the intent of this repo's layout):

- `w2kx_vita.c` (the display/input backend, ~100 lines) -> pcrecomp,
  beside w32kposix.c;
- the `ntp_*` Vita adaptations if any surface (fs paths already go through
  Newlib) -> pcrecomp;
- this repo keeps: the VPK shell, the SDL/compositor/input/IME/audio stack,
  the demo guest, the packaging and CI.

## Legal

The same rule as upstream, unchanged: you lift and build from **your own XP
CD**, on your machine. Nothing Microsoft-generated ships here, on-device data
is produced by the user's own build, and no original XP binary ever executes
natively - not on Windows, not on Linux, not on the Vita.

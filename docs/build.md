# Build

## Vita (the VPK)

Prereqs: [VitaSDK](https://vitasdk.org) (`vdpm` bootstrap) and its SDL2:

```sh
vdpm https://github.com/vitasdl/sdl2/releases/latest/download/sdl2.zip
```

Build:

```sh
cmake -B build -DCMAKE_TOOLCHAIN_FILE=$VITASDK/share/vita.toolchain.cmake
cmake --build build
# -> build/winxp-vita.vpk  (WXPR00001, "WinXP Recomp")
```

The same build runs in CI (`vitasdk/vitasdk` container) on every push; the
VPK is attached to a `build-N` release on the releases page - if you do not
want to install the SDK, take it from there (a release asset downloads
without a GitHub login; the Actions artifact does not).

Deploy: copy the VPK with VitaShell (FTP or USB), install, launch. First
launch asks nothing; the demo desktop comes up immediately.

## PC (development, no device needed)

The same shell builds and runs in a 960x544 window; the real mouse drives
`input_mouse` directly and the real keyboard is the IME:

```sh
cmake -B build-pc && cmake --build build-pc
./build-pc/winxp-vita-pc
```

Requires SDL2 development files (`apt install libsdl2-dev`, `brew install sdl2`,
...). Useful for tuning layout, panels and the scaler before touching hardware.

## Headless smoke test (no SDL, no SDK at all)

The whole shell core is portable C; the test drives it with scripted
touch/pad/IME events, asserts the demo guest reacts, and dumps the composed
frames as PPM screenshots:

```sh
cmake -B build-hl -DBUILD_HEADLESS=ON && cmake --build build-hl
./build-hl/headless          # exit 0 + shot1..shot4.ppm on success
```

Or directly:

```sh
gcc -std=gnu11 -fsanitize=address,undefined -I src -o headless \
    tests/headless.c src/video.c src/shell.c src/input.c src/audio.c \
    src/ime.c src/platform_ime_headless.c src/demo_guest.c -lm
./headless
```

What it covers: drag geometry (screen->guest coordinate math), tap/double-tap,
two-finger right click, panel taps (Start menu combo, IME, Sound), IME text
delivery ("hello" + Enter lands in the guest's buffer), audio pushed through
the glue and actually mixed, dpad arrow keys, stick nudge. Run it under
ASan/UBSan - it is clean.

## The real guest (WITH_GUEST_PCRECOMP)

Not buildable until the pcrecomp-side integration lands; see
[integration-pcrecomp.md](integration-pcrecomp.md) for the plan and the
exact build shape:

```sh
cmake -B build -DCMAKE_TOOLCHAIN_FILE=$VITASDK/share/vita.toolchain.cmake \
      -DWITH_GUEST_PCRECOMP=ON -DPCRECOMP=/path/to/pcrecomp
```

## Repo tooling

- `tools/genfont.py` - regenerates `src/font8x8.h` (DejaVu Sans Mono -> 8x8
  pixels, committed, so builds need no font).
- `tools/genassets.py` - regenerates the LiveArea art under `assets/sce_sys/`.

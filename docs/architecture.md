# Architecture

## What sits where

```
 +------------------------------------------------------------------+
 | PS Vita (homebrew, VitaSDK + SDL2)                               |
 |                                                                  |
 |  main.c -> backends/sdl_app.c      SDL window/events/audio out   |
 |      |                                                           |
 |      v                                                           |
 |  shell.c                           the 960x544 frame, panels,    |
 |      |                             letterbox, FPS, IME polling   |
 |      +-- video.c                   portable compositor: font,    |
 |      |                             buttons, cursor, scaler       |
 |      +-- input.c                   touch/pad/stick -> semantics  |
 |      +-- audio.c                   SPSC ring + tone mixer        |
 |      +-- ime.c                     text -> guest_char/VKs        |
 |      |                                                           |
 |      v                                                           |
 |  glue.h  (guest_init/frame/mouse/key/char/command)               |
 |      |                                                           |
 |      +--[demo_guest.c]             built-in demo desktop         |
 |      +--[host/nthost_vita.c]       pcrecomp's POSIX runtime:     |
 |                                    ntp_* syscalls, w32kposix's   |
 |                                    win32k, XP's lifted userland  |
 +------------------------------------------------------------------+
```

`glue.h` is the whole contract: the shell never knows whether the demo or
Windows XP's own lifted code is on the other side. That is the same seam
sp00nznet's hosts use (`src/apphost.c` on Windows, `src/nthost_linux.c` on
Linux, `src/host/nthost_vita.c` here).

## The frame path

Everything the user sees is composed on the CPU into one 960x544 ARGB
surface (`shell.c` + `video.c`), then handed to SDL as a single streaming
texture. Concretely, each tick:

1. `ime_poll()` - the IME dialog may have finished: its text goes to the
   guest as characters + VKs.
2. `input_periodic(dt)` - stick nudges, latch timeouts.
3. `guest_frame(dt)` - the guest advances/repaints its 800x600 surface
   (the demo repaints on dirty; a real guest repaints from its own
   thread through win32k).
4. Compose: black -> scale-blit the guest surface into the 725x544 guest
   rect (`wv_blit_scale`, nearest neighbour: 800x600 is almost exactly
   725.33x544 - the height maps 1:1) -> click ripples -> the cursor sprite
   at the guest's own scale -> left panel (status) -> right panel
   (buttons) -> optional info box.
5. The backend uploads the frame (2 MB) and presents with vsync.

Why CPU composition: the whole UI is flat rectangles, an 8x8 font and two
scaled blits - well under a millisecond of NEON-able work at 60 fps, and
it keeps `video.c` portable enough to run in the headless test with no SDK
at all. If a real guest ever needs the GPU for scaling, the SDL renderer
path is already there (`sdl_app.c`).

## Input semantics (input.c)

The Vita gives SDL finger events with ids; `input.c` tracks them:

- the **primary** finger's position is the mouse position, always
  (hover-on-touch, the way win32k's cursor follows SendInput);
- movement beyond 12 px while held turns into a **drag** with the left
  button held until lift;
- a lift within 400 ms under 12 px is a **tap** = click; two taps in
  350 ms within 24 px = **double click**;
- a **second finger** during a gesture = **right click**, fired at its
  landing point; the gesture then suppresses the primary finger's tap so
  no phantom left click follows (this is why SDL's `fingerId` is passed
  through rather than inferred);
- taps on the side panels route to `shell_panel_tap` (they never reach
  the guest);
- the pad maps onto the same semantics (clicks, Start menu combo,
  arrow keys, stick nudge with dead zone 6000 and speed ramp);
- Ctrl/Alt latches are one-shot: they wrap the next non-modifier key and
  release, which covers Ctrl+Esc, Ctrl+C/ Ctrl+V style combos through
  touch + one pad press.

Modifiers travel as Windows VK codes (`WV_VK_*`, the real VK_* values),
so the guest side can consume them unchanged.

## Keyboard (ime.c + platform backends)

`sceImeDialog` (Vita), SDL text input (PC) and a scripted replier
(headless) all sit behind `ime_platform_*`. Finished text is delivered to
the guest as `guest_char` per code point; printable ASCII additionally
produces the matching VK press/release pair (with Shift for capitals) so
the guest's keyboard state stays coherent; a final Enter closes the
input.

## Audio (audio.c + the glue)

48 kHz stereo S16, the Vita SDL2 port's native shape. The guest side
produces PCM and calls `shell_audio_push` (the glue) -> an SPSC ring;
the SDL callback pulls through `audio_mix`, which also mixes the shell's
4 tone voices (UI sounds). The pcrecomp host bridges winmm here
(see host/nthost_vita.c): v1 proxies `PlaySoundW` to a WAV parser that
pushes the profile's sounds; real `waveOut` syscalls are the second step
(documented in integration-pcrecomp.md).

## Memory budget notes

- shell frame 960x544x4 = 2.0 MB, guest surface 800x600x4 = 1.9 MB,
  audio ring 256 KB: trivial against the ~256 MB an app gets.
- the real guest is the opposite: see the honest math in
  integration-pcrecomp.md (explorer's 40-DLL set vs 256 MB).

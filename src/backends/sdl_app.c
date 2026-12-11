/*
 * sdl_app: SDL2 backend for the shell. One streaming texture holds the
 * composed 960x544 frame (see video.c); SDL input events are translated
 * into the semantic calls of input.h; the SDL audio callback pulls from
 * the mixer. The Vita specifics are the IME/common-dialog setup and the
 * full-screen window; the touch -> mouse semantics live in input.c.
 */
#include <SDL.h>
#include <stdio.h>

#include "../version.h"
#include "../shell.h"
#include "../input.h"
#include "../audio.h"

#ifdef __vita__
#include <psp2/apputil.h>
#include <psp2/common_dialog.h>
#include <psp2/sysmodule.h>
#endif

static SDL_Window* g_win;
static SDL_Renderer* g_ren;
static SDL_Texture* g_tex;
static SDL_AudioDeviceID g_audiodev;
static SDL_GameController* g_pad;

static void audio_cb(void* userdata, Uint8* stream, int len) {
    (void)userdata;
    audio_mix((int16_t*)stream, len / 4);
}

static int key_to_vk(SDL_Keycode k) {
    switch (k) {
    case SDLK_RETURN: case SDLK_KP_ENTER: return WV_VK_RETURN;
    case SDLK_ESCAPE: return WV_VK_ESCAPE;
    case SDLK_TAB: return WV_VK_TAB;
    case SDLK_BACKSPACE: return WV_VK_BACK;
    case SDLK_SPACE: return WV_VK_SPACE;
    case SDLK_PAGEUP: return WV_VK_PRIOR;
    case SDLK_PAGEDOWN: return WV_VK_NEXT;
    case SDLK_END: return WV_VK_END;
    case SDLK_HOME: return WV_VK_HOME;
    case SDLK_LEFT: return WV_VK_LEFT;
    case SDLK_UP: return WV_VK_UP;
    case SDLK_RIGHT: return WV_VK_RIGHT;
    case SDLK_DOWN: return WV_VK_DOWN;
    case SDLK_LCTRL: case SDLK_RCTRL: return WV_VK_CONTROL;
    case SDLK_LALT: case SDLK_RALT: return WV_VK_MENU;
    case SDLK_LSHIFT: case SDLK_RSHIFT: return WV_VK_SHIFT;
    case SDLK_F2: return WV_VK_F2;
    case SDLK_F5: return WV_VK_F5;
    default:
        if (k >= SDLK_a && k <= SDLK_z) return 'A' + (int)(k - SDLK_a);
        if (k >= SDLK_0 && k <= SDLK_9) return (int)k;
        return 0;
    }
}

static int utf8_first(const char* s) {
    /* decode the first code point of a UTF-8 string (SDL_TEXTINPUT) */
    unsigned char c = (unsigned char)s[0];
    if (c < 0x80) return c;
    if ((c & 0xE0) == 0xC0 && (s[1] & 0xC0) == 0x80)
        return ((c & 0x1F) << 6) | (s[1] & 0x3F);
    if ((c & 0xF0) == 0xE0 && (s[1] & 0xC0) == 0x80 && (s[2] & 0xC0) == 0x80)
        return ((c & 0x0F) << 12) | ((s[1] & 0x3F) << 6) | (s[2] & 0x3F);
    return 0;
}

static int mouse_mask(Uint8 state) {
    return (state & SDL_BUTTON_LMASK ? 1 : 0) | (state & SDL_BUTTON_RMASK ? 2 : 0);
}

static void pump(void) {
    SDL_Event ev;
    while (SDL_PollEvent(&ev)) {
        switch (ev.type) {
        case SDL_QUIT:
            SDL_PushEvent(&(SDL_Event){ .type = SDL_USEREVENT });
            break;

        case SDL_FINGERDOWN:
            input_finger(0, (int)ev.tfinger.fingerId,
                            (int)(ev.tfinger.x * WV_SCREEN_W),
                            (int)(ev.tfinger.y * WV_SCREEN_H));
            break;
        case SDL_FINGERMOTION:
            input_finger(1, (int)ev.tfinger.fingerId,
                            (int)(ev.tfinger.x * WV_SCREEN_W),
                            (int)(ev.tfinger.y * WV_SCREEN_H));
            break;
        case SDL_FINGERUP:
            input_finger(2, (int)ev.tfinger.fingerId,
                            (int)(ev.tfinger.x * WV_SCREEN_W),
                            (int)(ev.tfinger.y * WV_SCREEN_H));
            break;

        case SDL_MOUSEMOTION:
            input_mouse(ev.motion.x, ev.motion.y, mouse_mask(ev.motion.state), 0);
            break;
        case SDL_MOUSEBUTTONDOWN:
        case SDL_MOUSEBUTTONUP:
            input_mouse(ev.button.x, ev.button.y,
                        mouse_mask(SDL_GetMouseState(NULL, NULL)), 0);
            break;
        case SDL_MOUSEWHEEL: {
            int mx, my;
            SDL_GetMouseState(&mx, &my);
            input_mouse(mx, my, mouse_mask(SDL_GetMouseState(NULL, NULL)), ev.wheel.y);
            break;
        }

        case SDL_KEYDOWN:
            if (!ev.key.repeat) {
                int vk = key_to_vk(ev.key.keysym.sym);
                if (vk) input_key_vk(vk, 1);
            }
            break;
        case SDL_KEYUP: {
            int vk = key_to_vk(ev.key.keysym.sym);
            if (vk) input_key_vk(vk, 0);
            break;
        }
        case SDL_TEXTINPUT: {
            int cp = utf8_first(ev.text.text);
            if (cp) input_char((unsigned)cp);
            break;
        }

        case SDL_CONTROLLERBUTTONDOWN:
        case SDL_CONTROLLERBUTTONUP: {
            int down = ev.type == SDL_CONTROLLERBUTTONDOWN;
            switch (ev.cbutton.button) {
            case SDL_CONTROLLER_BUTTON_A: input_button(WV_BTN_A, down); break;
            case SDL_CONTROLLER_BUTTON_B: input_button(WV_BTN_B, down); break;
            case SDL_CONTROLLER_BUTTON_X: input_button(WV_BTN_X, down); break;
            case SDL_CONTROLLER_BUTTON_Y: input_button(WV_BTN_Y, down); break;
            case SDL_CONTROLLER_BUTTON_START: input_button(WV_BTN_START, down); break;
            case SDL_CONTROLLER_BUTTON_BACK: input_button(WV_BTN_SELECT, down); break;
            case SDL_CONTROLLER_BUTTON_LEFTSHOULDER: input_button(WV_BTN_L, down); break;
            case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: input_button(WV_BTN_R, down); break;
            case SDL_CONTROLLER_BUTTON_DPAD_UP: input_button(WV_BTN_DUP, down); break;
            case SDL_CONTROLLER_BUTTON_DPAD_DOWN: input_button(WV_BTN_DDOWN, down); break;
            case SDL_CONTROLLER_BUTTON_DPAD_LEFT: input_button(WV_BTN_DLEFT, down); break;
            case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: input_button(WV_BTN_DRIGHT, down); break;
            default: break;
            }
            break;
        }
        case SDL_CONTROLLERAXISMOTION:
            if (ev.caxis.axis == SDL_CONTROLLER_AXIS_LEFTX ||
                ev.caxis.axis == SDL_CONTROLLER_AXIS_LEFTY) {
                static int x, y;
                if (ev.caxis.axis == SDL_CONTROLLER_AXIS_LEFTX) x = ev.caxis.value;
                else y = ev.caxis.value;
                input_stick(x, y);
            }
            break;

        case SDL_USEREVENT:
            return;
        default:
            break;
        }
    }
}

int app_run(void) {
    int rc = 1;
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
#ifdef SDL_HINT_VITA_TOUCH_MOUSE_DEVICE
    SDL_SetHint(SDL_HINT_VITA_TOUCH_MOUSE_DEVICE, "0");   /* input.c owns touch->mouse */
#endif
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMECONTROLLER) != 0) {
        fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        return 1;
    }
#ifdef __vita__
    sceSysmoduleLoadModule(SCE_SYSMODULE_IME);
    sceAppUtilInit(&(SceAppUtilInitParam){}, &(SceAppUtilBootParam){});
    sceCommonDialogSetConfigParam(&(SceCommonDialogConfigParam){});
#endif

    if (!audio_init()) goto out;
    SDL_AudioSpec want, have;
    memset(&want, 0, sizeof want);
    want.freq = WV_AUDIO_RATE;
    want.format = AUDIO_S16LSB;
    want.channels = 2;
    want.samples = 1024;
    want.callback = audio_cb;
    g_audiodev = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
    if (!g_audiodev) {
        fprintf(stderr, "audio: %s\n", SDL_GetError());
        goto out;
    }
    SDL_PauseAudioDevice(g_audiodev, 0);

    Uint32 wflags = 0;
#ifdef __vita__
    wflags = SDL_WINDOW_FULLSCREEN_DESKTOP;
#endif
    if (SDL_CreateWindowAndRenderer(WV_SCREEN_W, WV_SCREEN_H, wflags, &g_win, &g_ren) != 0) {
        fprintf(stderr, "video: %s\n", SDL_GetError());
        goto out;
    }
    SDL_SetWindowTitle(g_win, WV_NAME " " WV_VER);
    g_tex = SDL_CreateTexture(g_ren, SDL_PIXELFORMAT_ARGB8888,
                              SDL_TEXTUREACCESS_STREAMING, WV_SCREEN_W, WV_SCREEN_H);
    if (!g_tex) goto out;

    for (int i = 0; i < SDL_NumJoysticks(); i++)
        if (SDL_IsGameController(i)) {
            g_pad = SDL_GameControllerOpen(i);
            break;
        }

    shell_init();
    input_reset();

    Uint32 last = SDL_GetTicks();
    int running = 1;
    while (running) {
        pump();
        SDL_Event term;
        if (SDL_PeepEvents(&term, 1, SDL_PEEKEVENT, SDL_USEREVENT, SDL_USEREVENT) == 1)
            running = 0;
        Uint32 now = SDL_GetTicks();
        int dt = (int)(now - last);
        last = now;
        shell_frame(dt ? dt : 1);

        wv_surface* f = shell_framebuf();
        SDL_UpdateTexture(g_tex, NULL, f->px, f->stride * 4);
        SDL_RenderClear(g_ren);
        SDL_RenderCopy(g_ren, g_tex, NULL, NULL);
        SDL_RenderPresent(g_ren);
    }
    rc = 0;

out:
    shell_quit();
    if (g_pad) SDL_GameControllerClose(g_pad);
    if (g_audiodev) SDL_CloseAudioDevice(g_audiodev);
    audio_quit();
    if (g_tex) SDL_DestroyTexture(g_tex);
    if (g_ren) SDL_DestroyRenderer(g_ren);
    if (g_win) SDL_DestroyWindow(g_win);
    SDL_Quit();
    return rc;
}

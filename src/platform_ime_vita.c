/*
 * platform_ime_vita: sceImeDialog, exactly as the official vitasdk sample
 * uses it (sceAppUtilInit + sceCommonDialogSetConfigParam happen once in
 * the SDL backend before any dialog; see backends/sdl_app.c).
 */
#ifdef __vita__

#include "ime.h"

#include <psp2/ime_dialog.h>
#include <psp2/types.h>
#include <string.h>

static uint16_t g_text[SCE_IME_DIALOG_MAX_TEXT_LENGTH + 1];

int ime_platform_open(const unsigned short* title16, const unsigned short* initial16) {
    SceImeDialogParam param;
    sceImeDialogParamInit(&param);
    param.supportedLanguages = SCE_IME_LANGUAGE_ENGLISH;
    param.languagesForced = SCE_TRUE;
    param.type = SCE_IME_DIALOG_TEXTBOX_MODE_DEFAULT;
    param.option = 0;
    param.textBoxMode = SCE_IME_DIALOG_TEXTBOX_MODE_DEFAULT;
    param.title = title16;
    param.maxTextLength = SCE_IME_DIALOG_MAX_TEXT_LENGTH;
    param.initialText = initial16;
    param.inputTextBuffer = g_text;
    return sceImeDialogInit(&param) > 0;
}

int ime_platform_poll(unsigned short* out16, int maxchars) {
    if (sceImeDialogGetStatus() != SCE_COMMON_DIALOG_STATUS_FINISHED)
        return 0;
    SceImeDialogResult result;
    memset(&result, 0, sizeof(SceImeDialogResult));
    sceImeDialogGetResult(&result);
    int finished = (result.button == SCE_IME_DIALOG_BUTTON_ENTER);
    sceImeDialogTerm();
    if (finished) {
        int i = 0;
        for (; g_text[i] && i + 1 < maxchars; i++) out16[i] = g_text[i];
        out16[i] = 0;
        return 1;
    }
    return -1;
}

#else  /* keep the TU non-empty where the Vita IME is not compiled */

int ime_platform_open(const unsigned short* title16, const unsigned short* initial16);
int ime_platform_open(const unsigned short* title16, const unsigned short* initial16) {
    (void)title16;
    (void)initial16;
    return 0;
}
int ime_platform_poll(unsigned short* out16, int maxchars) {
    (void)out16;
    (void)maxchars;
    return -1;
}

#endif /* __vita__ */

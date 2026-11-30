#pragma once

#include <stddef.h>

#define WRSR_GUI_LOCALE_SERVICE "wrsr.gui.locale"
#define WRSR_GUI_LOCALE_VERSION 1u

#ifdef __cplusplus
extern "C" {
#endif

typedef struct WrsrGuiLocaleApi {
    size_t size;
    // Use on the GUI thread. Returns zero until the game's text is loaded.
    int (*isRussian)(void);
} WrsrGuiLocaleApi;

#ifdef __cplusplus
}
#endif

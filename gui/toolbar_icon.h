#pragma once

#include <stddef.h>

#define WRSR_GUI_TOOLBAR_ICON_SERVICE "wrsr.gui.toolbar.icon"
#define WRSR_GUI_TOOLBAR_ICON_VERSION 1u

#ifdef __cplusplus
extern "C" {
#endif

typedef struct WrsrGuiToolbarIconApi {
    size_t size;
    // Call during TsmPluginStart after registering the button. The encoded
    // texture bytes must remain valid for the game session and texture reloads.
    // The registered icon path is used if the engine cannot load these bytes.
    int (*setIcon)(const char* buttonId, const void* bytes, unsigned byteCount);
} WrsrGuiToolbarIconApi;

#ifdef __cplusplus
}
#endif

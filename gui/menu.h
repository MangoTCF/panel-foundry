#pragma once

#include "wrsr_gui.h"

#define WRSR_GUI_MENU_SERVICE "wrsr.gui.menu"
#define WRSR_GUI_MENU_VERSION 1u

#ifdef __cplusplus
extern "C" {
#endif

typedef struct WrsrGuiMenuFrame {
    float width, height;
    float pointerX, pointerY;
    int clicked, escapePressed;
    // Coordinates are game screen pixels. Colors are 0xAARRGGBB.
    void (*fill)(float x, float y, float width, float height, unsigned color);
    void (*text)(float x, float y, unsigned color, const wchar_t* text);
} WrsrGuiMenuFrame;

typedef void (*WrsrGuiMenuDraw)(void* user, const WrsrGuiMenuFrame* frame);

typedef struct WrsrGuiMenuApi {
    size_t size;
    int (*addAfterWorkshop)(const WrsrGuiMenuEntry*);
    // Register in Start and open by ID with WrsrGuiApi::openMainMenuPage.
    // Close via WrsrGuiApi::closeMainMenuPage. The frame is borrowed.
    int (*addCanvas)(const char* id, WrsrGuiMenuDraw, void* user);
} WrsrGuiMenuApi;

#ifdef __cplusplus
}
#endif

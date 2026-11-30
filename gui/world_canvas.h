#pragma once

#include "menu.h"

#define WRSR_GUI_WORLD_CANVAS_SERVICE "wrsr.gui.world.canvas"
#define WRSR_GUI_WORLD_CANVAS_VERSION 1u

#ifdef __cplusplus
extern "C" {
#endif

typedef struct WrsrGuiWorldFrame {
    WrsrGuiMenuFrame canvas;
    // DirectInput key codes. Each read consumes the next UTF-16 code unit.
    // A zero return means the queue is empty.
    int (*keyDown)(int);
    int (*keyPressed)(int);
    wchar_t (*readCharacter)(void);
} WrsrGuiWorldFrame;

typedef enum WrsrGuiWorldFlags {
    WRSR_GUI_WORLD_DRAW = 1,
    WRSR_GUI_WORLD_CONSUME_CLICK = 2,
    WRSR_GUI_WORLD_CONSUME_KEYS = 4, // Give the overlay keyboard focus.
} WrsrGuiWorldFlags;

typedef struct WrsrGuiWorldCanvasApi {
    size_t size;
    // Update runs before the stock HUD. Draw runs after it using the menu
    // canvas and styling services. A frame and its game pointer are borrowed.
    int (*add)(void* user, unsigned (*update)(void*, void*, const WrsrGuiWorldFrame*),
               void (*draw)(void*, void*, const WrsrGuiWorldFrame*));
} WrsrGuiWorldCanvasApi;

#ifdef __cplusplus
}
#endif

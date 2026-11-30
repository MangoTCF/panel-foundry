#pragma once

#include <stddef.h>

#define WRSR_GUI_MENU_STYLE_SERVICE "wrsr.gui.menu.style"
#define WRSR_GUI_MENU_STYLE_VERSION 1u

#ifdef __cplusplus
extern "C" {
#endif

typedef enum WrsrGuiMenuStock {
    WRSR_GUI_MENU_PAPER = 0,
    WRSR_GUI_MENU_COLUMN,
    WRSR_GUI_MENU_PREVIOUS,
    WRSR_GUI_MENU_NEXT,
    WRSR_GUI_MENU_DECREASE,
    WRSR_GUI_MENU_INCREASE,
} WrsrGuiMenuStock;

typedef struct WrsrGuiMenuColumn {
    float x, y, width, height;
    float headingY, contentY;
} WrsrGuiMenuColumn;

typedef struct WrsrGuiMenuStyleApi {
    size_t size;
    // Draw from a menu canvas callback. The paper preserves the corners and title strip.
    // Tint is ARGB. Opaque white preserves the original texture colors.
    int (*draw)(WrsrGuiMenuStock, float x, float y, float width, float height, unsigned tint);
    // Use the stock save browser title font, aligned on the horizontal center.
    int (*heading)(float centerX, float y, const wchar_t* text);
    // Read the visible stock column, title position and start of the paper below it.
    int (*mainMenuColumn)(WrsrGuiMenuColumn*);
} WrsrGuiMenuStyleApi;

#ifdef __cplusplus
}
#endif

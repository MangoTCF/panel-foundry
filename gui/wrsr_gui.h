#pragma once

#include <stddef.h>

// Versioned TesmioLoader service. Call registration functions during TsmPluginStart.
#define WRSR_GUI_SERVICE "wrsr.gui"
#define WRSR_GUI_VERSION 1u

#ifdef __cplusplus
extern "C" {
#endif

// Opaque game objects, valid only for the callback's duration.
typedef struct WrsrGuiBuildingWindow {
    void* game;
    void* window;
    void* building;
} WrsrGuiBuildingWindow;

typedef enum WrsrGuiToolbarAnchor {
    WRSR_GUI_BEFORE_RESIDENCE_RELOCATE = 1,
    WRSR_GUI_BUILDING_TOOLBAR_END = 2,
} WrsrGuiToolbarAnchor;

typedef enum WrsrGuiVisibility {
    WRSR_GUI_HIDDEN = 0,
    WRSR_GUI_DISABLED = 1,
    WRSR_GUI_ENABLED = 2,
} WrsrGuiVisibility;

// Strings and callback pointers must remain valid while the plugin is loaded.
// Buttons at an anchor run in ascending priority and then registration order.
typedef struct WrsrGuiButton {
    const char* id;
    const char* iconPath; // Relative to media_soviet, or an absolute Windows path.
    int priority;
    void* user;
    WrsrGuiVisibility (*state)(void*, const WrsrGuiBuildingWindow*);
    const wchar_t* (*tooltip)(void*, const WrsrGuiBuildingWindow*);
    void (*activate)(void*, const WrsrGuiBuildingWindow*);
} WrsrGuiButton;

typedef struct WrsrGuiMenuEntry {
    const char* id;
    int priority;
    void* user;
    // Return null or an empty string to hide the item for this frame.
    const wchar_t* (*label)(void*, void* game);
    void (*activate)(void*, void* game);
} WrsrGuiMenuEntry;

// A page uses the game's main-menu window. The library appends the Back action.
typedef struct WrsrGuiMenuPage {
    const char* id;
    void* user;
    const wchar_t* (*title)(void*, void* game);
    unsigned (*itemCount)(void*, void* game);
    const wchar_t* (*itemLabel)(void*, void* game, unsigned index);
    void (*activate)(void*, void* game, unsigned index);
} WrsrGuiMenuPage;

typedef struct WrsrGuiRect {
    float x, y, z, width, height;
} WrsrGuiRect;

typedef struct WrsrGuiQuad {
    void* panel;
    float u0, v0, u1, v1, rotation;
    int clip;
} WrsrGuiQuad;

typedef struct WrsrGuiHitTest {
    void* panel;
    float x, y, z;
    float xMargin, yMargin;
} WrsrGuiHitTest;

// Return nonzero to pass the edited draw or hit test to the game.
// Return zero to omit the draw or make the hit test return false.
// To filter within a menu, use the return RVA of its engine call instruction.
typedef int (*WrsrGuiDrawHook)(void*, unsigned returnRva, WrsrGuiQuad*);
typedef int (*WrsrGuiHitHook)(void*, unsigned returnRva, WrsrGuiHitTest*);
// Returning null leaves the label untouched. The returned storage is borrowed.
typedef const wchar_t* (*WrsrGuiLabelHook)(void*, unsigned returnRva, int textId, const wchar_t* original);

// Windows x64 ABI. Each argument slot uses either the integer or vector bank
// according to its type. stackArguments starts with the fifth argument.
typedef struct WrsrGuiCall {
    unsigned long long integer[4];
    unsigned long long vector[4][2];
    unsigned long long* stackArguments;
    unsigned long long result;
    unsigned long long vectorResult[2];
    // Native target resolved for this call. May be changed on pass-through.
    void* target;
} WrsrGuiCall;

// Return nonzero to call the stock function with the edited arguments.
// Return zero to use the replacement result. Respect the call's native signature.
typedef int (*WrsrGuiCallHook)(void*, unsigned callRva, WrsrGuiCall*);

typedef struct WrsrGuiPopupBody {
    void* popup;
    void (*stockBody)(void* popup);
    unsigned bodyRva;
} WrsrGuiPopupBody;

// Return zero to handle the body yourself, or nonzero to continue to later
// hooks and then the stock body. Call stockBody directly for a manual wrap.
typedef int (*WrsrGuiPopupBodyHook)(void*, const WrsrGuiPopupBody*);

typedef struct WrsrGuiApi {
    size_t size;
    int (*addButton)(WrsrGuiToolbarAnchor, const WrsrGuiButton*);
    int (*hookDraw)(unsigned returnRva, WrsrGuiDrawHook, void*);
    int (*hookHitTest)(unsigned returnRva, WrsrGuiHitHook, void*);
    int (*hookLabel)(unsigned returnRva, WrsrGuiLabelHook, void*);
    // Use these in a GUI callback to call the game without running the hooks.
    // Both functions use the renderer's current clipping and state.
    void (*draw)(const WrsrGuiQuad*);
    int (*hitTest)(const WrsrGuiHitTest*);
    void (*getRectangle)(void*, WrsrGuiRect*);
    void (*setRectangle)(void*, const WrsrGuiRect*);
    // Exact bytes of a 5-byte direct call or 6-byte RIP-relative indirect call.
    // Each call instruction may have one owner.
    int (*hookCall)(unsigned callRva, const unsigned char* bytes, size_t length,
                    WrsrGuiCallHook, void*);
    int (*addMainMenuEntry)(const WrsrGuiMenuEntry*);
    int (*addMainMenuPage)(const WrsrGuiMenuPage*);
    // Open from a native main-menu activation or from another page. Pages can
    // display up to 12 nonempty rows at once and must paginate longer lists.
    int (*openMainMenuPage)(const char* id);
    void (*closeMainMenuPage)(void);
    // Body RVA zero matches every popup handled by this shared renderer.
    int (*hookPopupBody)(unsigned bodyRva, WrsrGuiPopupBodyHook, void*);
} WrsrGuiApi;

#ifdef __cplusplus
}
#endif

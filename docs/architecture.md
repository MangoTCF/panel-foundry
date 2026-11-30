# Panel Foundry API

The library is a TesmioLoader service called `wrsr.gui`. It shares the game's widget code with other plugins. Install one copy of the service DLL per game installation. Consumer plugins look it up in their `TsmPluginStart` callback and register their GUI changes before the first game frame.

## Native composition

The game assembles much of its UI while drawing it. Panel Foundry has APIs for menu entries, building toolbars and popups.

| Region | API | What the game handles |
| --- | --- | --- |
| Main menu and menu pages | `addMainMenuEntry`, `addMainMenuPage`, `openMainMenuPage` | Native menu item array, click and selection handling, title, typography, and action routing |
| Building toolbar | `addButton` | Stock item slots, order, overflow menu, graphics passes, title text, hit testing, clipping, and texture lifetime |
| Common popup bodies | `hookPopupBody` | Stock frame setup, confirmation, and cleanup around the body callback |

The game lays out the added buttons, including overflow. Panel Foundry supplies each icon and calls the plugin when the player clicks. Choose `WRSR_GUI_BEFORE_RESIDENCE_RELOCATE` for the residence action group or `WRSR_GUI_BUILDING_TOOLBAR_END` to append to the common building toolbar. Smaller priority values go first at either insertion point.

Use `WRSR_GUI_HIDDEN` to omit an item and `WRSR_GUI_DISABLED` to keep its slot with stock inactive behavior. Tooltips can depend on the open panel. Panel Foundry loads toolbar icons when a world opens. Give each button a unique ID. Icon paths can be relative to `media_soviet/` or absolute Windows paths.

For runtime-generated icons, consume `wrsr.gui.toolbar.icon` version 1 and call `setIcon` during `TsmPluginStart` after adding the button. Keep the encoded image bytes alive for the session so the engine can reload them. The registered path supplies the fallback icon. [C ABI](../gui/toolbar_icon.h)

The popup controller dispatches both the stock confirmation body and bodies supplied by native window callers. Register a body RVA to wrap one popup type, or zero to match that entire family. The callback can let later hooks and the stock body run, or call the supplied native body directly before returning zero. The popup and its original renderer are borrowed for the callback. [Shared popup codepoints](gui-map/common.md)

A main menu page gets a title, up to twelve rows, and a native Back choice. The callback receives the index from its own list even when empty labels hide some rows. Paginate longer lists in the consumer. The game copies row labels into its UTF-16 menu buffer and draws them as normal menu text. Keep labels short for the stock panel width. Back takes the player to the root menu. Consumers may maintain their own navigation history inside a page.

## Other UI regions

Start with the [native GUI atlas](gui-map/README.md) and locate the widget's owner and call sites. Search by UI label, engine function name such as `Collision`, or function RVA. The addresses in the catalog are relative to the loaded executable.

- `hookLabel` edits the text returned by the game's language table. Filter by return RVA to change one menu while keeping the same text ID elsewhere.
- `hookDraw` and `hookHitTest` change or suppress stock renderer operations. Match the corresponding paint and input sites when removing a control. `getRectangle` and `setRectangle` let a callback read or modify native geometry. Restore temporary changes when a native renderer is shared by later siblings. The supplied `draw` and `hitTest` functions call the stock engine with the current GUI state.
- `hookCall` can intercept any supported Windows x64 call instruction in the game executable. It handles both direct calls and RIP-relative import calls. A callback can pass through, change argument banks, redirect the target, or supply the return value. Use it for native layout, text, rendering, input, or state-change functions outside the typed API.

The atlas gives the original bytes for reviewed calls. Use those bytes with `hookCall` for UI code that has no dedicated registration API.

## Lifetime and compatible builds

Plugin callbacks, callback state, identifiers, and path strings must live for the process. Use the registration phase to install hooks. Native pointers passed to callbacks are borrowed for that invocation. Callbacks run on the game's UI thread and should return promptly. They should never re-enter the same game widget. A plugin providing results to a UI callback owns the memory for those results until the next invocation.

Use the Windows x64 calling convention for `hookCall`. The first four argument slots may use the integer or vector bank depending on the callee's signature. The stack pointer in the call record starts at the fifth argument. If replacing the result, set the integer or vector return bank as required by that signature. Hidden return-buffer arguments and variadic calls still follow their original ABI. The hook checks the original bytes before touching the executable and permits one registration per call instruction. Avoid overlapping another library adapter or plugin's patch.

The extractor locates the build-specific anchors. The runtime checks the executable identity and the adapter signatures before installing its hooks. New game releases can change an instruction sequence or a widget's data layout. If extraction fails or structural checks reject a region, review that region against the new binary and update the extractor recipe, then rebuild and test.

## Menu ordering and native canvases

Panel Foundry exposes `wrsr.gui.menu` version 1 alongside `wrsr.gui`. `addAfterWorkshop` adds an entry before the stock Settings builder and preserves the native selection indices. Canvas pages share the same page ID namespace as stock-style plugin pages and open through `openMainMenuPage`. Each draw callback receives screen size, pointer position, click and Escape edges, and native fill and text methods. Canvas coordinates start at the top-left of the game screen. Rectangles use top-left and size. Colors are `0xAARRGGBB`. Frame pointers and draw methods are borrowed for the callback. [C ABI](../gui/menu.h)

Canvas pages can consume the optional `wrsr.gui.menu.style` service at version 1. Call `mainMenuColumn` during the canvas callback to place a pane at the visible bounds of the stock main menu column. The extractor locates the native layout scale, sizing factors and heading position in the executable. `draw` paints stock paper, arrows and stepper buttons using the game's textures. Draw a wide paper pane at the returned top and height to align it with the main column. Use `heading` with the returned title position to draw centered text in the stock menu font. Place controls below the returned `contentY` so they clear the title strip at every scale. [Style C ABI](../gui/menu_style.h)

## In-world overlays

Consume `wrsr.gui.world.canvas` version 1 to register input and draw callbacks for the world HUD. The input callback receives a borrowed game pointer, pointer position, keyboard state and a method to read the game's pending Unicode character. Return the draw flag to paint that frame. A modal overlay may also consume the current mouse click and key presses before the stock HUD sees them. The draw callback can use the menu canvas and menu style services. [World canvas C ABI](../gui/world_canvas.h)

For absolute icon paths, Panel Foundry reads the file and passes its bytes to the engine's texture decoder. The engine caches the icon under a short key. This lets a Workshop package keep icons next to its DLL.

The inspector picks the smallest panel rectangle under the pointer. It shows a draw address if the game paints the same rectangle that frame. It also shows action IDs and tooltips for the residence relocation slot. If another plugin owns the world GUI frame call, Panel Foundry skips the inspector and logs the conflict. Menu and toolbar services still load. Look up the recorded call RVA in the atlas to identify other controls and their owning routines. [Native GUI atlas](gui-map/README.md)

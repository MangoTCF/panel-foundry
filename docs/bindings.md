# Panel Foundry bindings

The library provides the `wrsr.gui` version 1 service through TesmioLoader. A mod uses the service to register entries in the game's main menu and building toolbar, compose main-menu subpages, or intercept popup bodies, GUI drawing, hit tests, labels, and individual native calls. The [extractor](extractor.md) identifies the locations and original instruction bytes for a particular game build.

## Lifecycle and capabilities

Register from `TsmPluginStart`, after all providers have run `TsmPluginInit`. Registration copies the descriptor. Its ID, icon path, callback code, and user data need process lifetime. Native game objects passed to a callback are borrowed for that invocation. Run GUI operations on the game thread and use draw, hit test, and panel operations within the relevant GUI callback.

Check a capability before calling it. The first member of each interface is its byte size. The API version stays constant as compatible fields are appended.

| Operation | C and C++ descriptor | Rust | Python |
| --- | --- | --- | --- |
| Insert a toolbar action | `WrsrGuiButton` | `Button` | `add_toolbar_button` |
| Add a main-menu entry | `WrsrGuiMenuEntry` | `MenuEntry` | `add_main_menu_entry` |
| Register or navigate a subpage | `WrsrGuiMenuPage` | `MenuPage` | `add_main_menu_page`, `open_main_menu_page`, `close_main_menu_page` |
| Wrap or replace a shared popup body | `WrsrGuiPopupBody`, `WrsrGuiPopupBodyHook` | `PopupBody`, `PopupBodyHook` | `hook_popup_body` |
| Filter native draws, hit tests, or labels | `WrsrGui*Hook` | `DrawHook`, `HitHook`, `LabelHook` | `hook_draw`, `hook_hit_test`, `hook_label` |
| Inspect or change a native call | `WrsrGuiCall` | `Call` | `hook_call` |
| Invoke stock draw and hit-test methods or edit panel bounds | `WrsrGuiQuad`, `WrsrGuiHitTest`, `WrsrGuiRect` | `Quad`, `HitTest`, `Rect` | `draw`, `hit_test`, `get_rectangle`, `set_rectangle` |

Toolbar order is ascending priority and then registration order. At the toolbar anchor for residences, the native row and overflow menu lay out the added actions together with the stock actions. For a subpage, the page callback supplies up to 12 rows at once. Provide paging controls when more rows are needed. Returning an empty label hides a main-menu entry for that frame.

## C and C++

Include [the C client header](../bindings/c/wrsr_gui_client.h) for the canonical C ABI, TesmioLoader types, and helpers. This is the registration phase of the [C menu example](../bindings/c/examples/menu_client.c).

```c
int TsmPluginStart(void)
{
    const WrsrGuiApi* gui = wrsr_gui_connect(host);
    const WrsrGuiMenuEntry entry = {
        "example.menu", 0, NULL, label, activate
    };
    return WRSR_GUI_HAS(gui, addMainMenuEntry) && gui->addMainMenuEntry(&entry) ? 0 : 1;
}
```

C++ mods can use [`wrsr::Gui`](../bindings/cpp/wrsr_gui.hpp), a borrowed interface with capability checks.

```cpp
const auto gui = wrsr::Gui::connect(host);
return gui.add(WrsrGuiMenuEntry{"example.menu", 0, nullptr, label, activate}) ? 0 : 1;
```

Compile your DLL for Windows x64, including when the game runs under Proton. Export the TesmioLoader entry points shown in the [complete C++ example](../bindings/cpp/examples/menu_client.cpp). Use 16-bit Windows `wchar_t` strings for GUI text.

## Rust

Add the local, dependency-free [`wrsr-gui` crate](../bindings/rust/Cargo.toml).

```toml
[dependencies]
wrsr-gui = { path = "/path/to/wrsr-resident-relocation/bindings/rust" }
```

`unsafe { Gui::connect(host) }` returns a checked view of the original v1 prefix. It provides registration and navigation helpers. `Gui::raw()` exposes the original function pointers as `Option` values. The `on_popup_body` helper checks whether the provider includes the appended method. Use `#[repr(C)]` types, `unsafe extern "C"` callbacks, and nul-terminated UTF-16 text such as the [Rust menu example](../bindings/rust/example/src/lib.rs). Panics must stay inside the Rust side of the ABI.

The example is a Windows x64 `cdylib`. On Linux it cross-builds without a Windows SDK by linking with `lld-link`. Run the cross-build from the repository root.

```sh
rustup target add x86_64-pc-windows-msvc
cargo rustc --release --target x86_64-pc-windows-msvc \
  --manifest-path bindings/rust/example/Cargo.toml -- \
  -C linker=lld-link -C link-arg=/noentry -C link-arg=/nodefaultlib
```

## Python

Python runs inside the Windows game process under an optional TesmioLoader plugin. Use the [64-bit CPython 3.13 embeddable distribution](https://www.python.org/downloads/windows/) even when the game is running on Linux. The embedded launcher supplies the game bridge, so a system Python shell can run the binding tests but cannot dispatch game methods. [CPython Windows embedding guide](https://docs.python.org/3.13/using/windows.html#the-embeddable-package)

1. Build the optional bootstrap from the repository root with `bash bindings/python/build.sh`.
2. Extract the downloaded Windows embeddable archive into `<game>/tesmioloader/python/`. Keep the archive's `python313._pth` next to `python313.dll`.
3. Copy `bindings/python/wrsr_gui.py` and `bindings/python/wrsr_gui_bootstrap.py` into the same `python/` directory.
4. Copy `build/bindings/wrsr_gui_python.dll` into `<game>/tesmioloader/plugins/` alongside `wrsr_gui.dll`. Enable it under `[plugins]` in `tesmioloader.ini` if that installation requires allowlisting.
5. Put mod scripts in `<game>/tesmioloader/python-mods/` and launch the game through TesmioLoader.

The bootstrap runs top-level `.py` files in sorted order. Files beginning with `_` are available as helpers and skipped for automatic loading. `connect().supports("add_main_menu_page")` checks optional methods without invoking them. A method outside the provider's reported ABI raises `NotImplementedError`.

```python
from wrsr_gui import connect, log

gui = connect()

def activated(game):
    log("native menu callback activated")

gui.add_main_menu_entry("example.python.menu", lambda game: "Python example", activated)
```

For a submenu, see [the Python smoke mod](../bindings/python/examples/menu_test.py). Python keeps each registered descriptor and callback alive for the process. CPython's ctypes callback bridge acquires the GIL on entry from the game. The bootstrap releases the startup thread's GIL after loading scripts and keeps the interpreter alive for subsequent calls. Callback exceptions appear in `tesmioloader.log` and return the callback's stock or inactive fallback. [CPython initialization and thread state](https://docs.python.org/3.13/c-api/init.html)

## Shared popup body hooks

Register from `TsmPluginStart`. Pass body RVA `0` to match the whole native popup family or an individual body function RVA to match one body. The callback receives the popup pointer, the original body function, and the actual body RVA. Those handles are borrowed for the callback. Return nonzero to run later hooks and the stock body. Return zero to consume the body phase. To wrap the original body, call it directly once and return zero.

| Language | Registration |
| --- | --- |
| C | `WRSR_GUI_HAS(gui, hookPopupBody) && gui->hookPopupBody(body_rva, callback, user)` |
| C++ | `gui.on_popup_body(body_rva, callback, user)` |
| Rust | `unsafe { gui.on_popup_body(body_rva, callback, user) }` |
| Python | `gui.hook_popup_body(body_rva, callback)` |

Python callbacks receive one `PopupBody` argument. `body.stock_body(body.popup)` calls the original native body inside that callback. On an older provider, `gui.supports("hook_popup_body")` returns `False`. The C, C++ and Rust registration expressions above also report an unavailable method without reading past the original interface.

## Native call hooks

Typed draw, hit-test, and label hooks accept a return RVA, meaning the position immediately after a native call. Use zero to match every call to that engine function. A generic call hook takes the call instruction RVA and either the five verified bytes of a direct x64 call or the six verified bytes of a RIP-relative indirect call. Only one plugin can register a generic hook per call instruction.

During a generic call hook, edit the first four argument slots in the integer or vector bank according to the native function signature. `stackArguments` begins at the fifth slot. The callback may return nonzero to invoke `target` with the edited arguments. To redirect the call, give `target` a function with the same signature. Return zero to skip the target and return the supplied integer or vector result. The game still owns its return address, borrowed argument pointers, and stack storage.

## Verify the bindings

Run `bash bindings/test.sh` with Clang, LLVM, Cargo, the Windows MSVC Rust target, and Python 3 installed. The script builds the four Windows DLLs, compares the structure sizes and field offsets of the C, Rust, and ctypes bindings, and invokes Python callbacks through raw ctypes copies of registered descriptors. It also checks that Rust and Python clients can still use an older v1 provider without the popup method. All build outputs are under `build/bindings/`. The files named `gui_*_example.dll` and the Python sample are opt-in fixtures.

## Ordered entries and canvas pages

The optional `wrsr.gui.menu` service has its own v1 table. Register during `TsmPluginStart` and keep descriptors, callbacks and user data alive for the game session. The frame pointer is valid during the canvas callback. The core service's existing page open and close methods also handle canvas pages.

- **C** uses `wrsr_gui_connect_menu(host)`, then `addAfterWorkshop` and `addCanvas`. [C ABI](../gui/menu.h)
- **C++** uses `wrsr::Menu::connect(host)`, `add_after_workshop` and `add_canvas`. [C++ header](../bindings/cpp/wrsr_gui.hpp)
- **Rust** uses `MenuApi::connect(host)` and the `MenuFrame` callback structure. Labels and `text` take pointers to NUL-terminated UTF-16. [Rust bindings](../bindings/rust/src/lib.rs)
- **Python** sets `after_workshop=True` on `add_main_menu_entry` and calls `add_canvas(id, draw)`. The callback receives a `MenuFrame`. Call `frame.fill(x, y, width, height, color)` and `frame.text(x, y, color, text)` during that callback. [Python bindings](../bindings/python/wrsr_gui.py)

## Stock menu styling

Consume `wrsr.gui.menu.style` version 1 with Panel Foundry 0.4.2 or later. Use it during a menu canvas draw callback. The stock column lookup gives the pane bounds, title position and start of the content area in canvas pixels. Draw the narrow column at those bounds or use the wide paper texture for an additional pane. Center headings with the game's menu font. [C ABI](../gui/menu_style.h)

| Binding | Connect and draw |
| --- | --- |
| C | `wrsr_gui_connect_menu_style(host)`, then check and call `mainMenuColumn`, `draw` and `heading` |
| C++ | `wrsr::MenuStyle::connect(host)`, then `main_menu_column`, `draw` and `heading` |
| Rust | `MenuStyleApi::connect(host)`, then the optional `main_menu_column`, `draw` and `heading` function pointers |
| Python | Use the updated embedded host and check `gui.supports("main_menu_column")`. Call `gui.main_menu_column()`, `gui.draw_menu_stock(...)` and `gui.menu_heading(...)`. |

[Runnable C++ and Python samples](../examples/README.md) show how to use these methods with pointer hit tests and resizeable layouts.

## Construction palette and locale

The optional construction service accepts native category and tool keys at plugin startup. A missing insertion key appends the tool when its value is null. Omit the argument in Python or C++, pass `NULL` in C, or use `None` in Rust. The locale service reports whether the effective game UI is Russian. Call it on the GUI thread. [Native contracts and example](construction.md)

| Binding | Construction | Russian UI |
| --- | --- | --- |
| C | `wrsr_gui_connect_construction(host)` | `wrsr_gui_connect_locale(host)` |
| C++ | `wrsr::Construction::connect(host)` | `wrsr::is_russian(host)` |
| Rust | `ConstructionApi::connect(host)` | `LocaleApi::connect(host)` |
| Python | `gui.move_tool(...)`, `gui.add_stock_tool(...)` | `gui.is_russian()` |

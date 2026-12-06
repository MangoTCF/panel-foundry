# Panel Foundry

[Читать по-русски](README.ru.md)

Panel Foundry is a UI library for Workers & Resources: Soviet Republic. Panel Foundry supports the 64-bit Steam build **1.2.0.9** and TesmioLoader **0.4.6**.

## Install from Workshop

Install TesmioLoader, subscribe to Panel Foundry, and enable the plugin in TesmioLauncher. When switching from a manual install, remove the loose `wrsr_gui.dll` so TesmioLoader can use the Workshop version. [TesmioLoader](https://steamcommunity.com/sharedfiles/filedetails/?id=3773169177), [Panel Foundry on Steam Workshop](https://steamcommunity.com/sharedfiles/filedetails/?id=3848398706)

- [Republic UI](https://steamcommunity.com/sharedfiles/filedetails/?id=3851990205) replaces the game UI with Dear ImGui and runs alongside Panel Foundry in any load order. [Repository](https://github.com/MangoTCF/republic-ui)
- The Republic Ledger adds the **Mods** menu and settings panel. [Repository](https://github.com/MangoTCF/republic-ledger)
- Housing Exchange adds move-in controls to residences. [Repository](https://github.com/MangoTCF/housing-exchange)
- Republic Search finds buildings and vehicles with **Ctrl+F**. [Repository](https://github.com/MangoTCF/republic-search)
- Stockroom adds restock settings to building panels. [Repository](https://github.com/MangoTCF/stockroom)

Press Ctrl+Shift+I in a republic to toggle the Panel Foundry inspector. Hover a control to see its hit-test call and, where available, the draw call. The relocation toolbar can also show the action ID and tooltip.

## Build and test

You need a local copy of the game, Python 3 with Capstone and pefile, and LLVM tools including `clang++`, `clang`, `lld-link` and `llvm-dlltool`. Run this on Linux.

```sh
./build.sh /path/to/SovietRepublic
```

The script reads the game and engine binaries to generate `build/gui_profile.h` and `build/gui_profile.json`. It builds `build/wrsr_gui.dll`. With no argument, it uses `WRSR_GAME_DIR` or the default local Steam path.

To install a local build, copy `build/wrsr_gui.dll` to `tesmioloader/plugins/`. Start through TesmioLauncher. See the extractor and binding guides for test commands.

## Plugin development

- [GUI hooks and menu APIs](docs/architecture.md)
- [UI map](docs/gui-map/README.md) and [extractor](docs/extractor.md)
- [Bindings for C, C++, Rust and Python](docs/bindings.md)
- [Construction palette and UI language APIs](docs/construction.md)
- [Buildable examples for menus, residence toolbars and the construction palette](examples/README.md)
- [Workshop packaging](docs/workshop.md)

The library is GPL-3.0. The API header in `vendor/` comes from [TesmioLoader](https://github.com/MaxLegend/TesmioLoader) under the same license.

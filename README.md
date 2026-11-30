# Panel Foundry

[Читать по-русски](README.ru.md)

Panel Foundry is a UI library for Workers & Resources: Soviet Republic. It is also the shared dependency for The Republic Ledger and Housing Exchange. The three plugins support the 64-bit Steam game version 1.2.0.9 with TesmioLoader 0.4.6.

## Install from Workshop

Install [TesmioLoader](https://steamcommunity.com/sharedfiles/filedetails/?id=3773169177) using its guide. Subscribe to [Panel Foundry](https://steamcommunity.com/sharedfiles/filedetails/?id=3848398706) and whichever mods you want. Launch the game through TesmioLauncher and enable the plugins there. Move old copies of the same DLLs out of `tesmioloader/plugins/` so the loader uses the Workshop versions.

- [The Republic Ledger](https://steamcommunity.com/sharedfiles/filedetails/?id=3848399620) adds **Mods** below **Workshop** in the main menu. Pick a plugin to see its details, settings, and files. Some plugins let you change their settings here.
- [Housing Exchange](https://steamcommunity.com/sharedfiles/filedetails/?id=3848400174) adds two buttons to a residence. Open the destination and choose a source house or draw from random residences. When choosing a source, hover over it to see how many people and households would move and how many flats they would use. Press Esc to stop choosing houses. The game puts buttons that do not fit in the toolbar's overflow menu.

Housing Exchange moves whole households and counts children toward the limit. The default is 10 citizens per action. To change it, open Mods, select Housing Exchange and go to Settings. Available flats and household sizes can reduce the number who move.

Press Ctrl+Shift+I in a republic to toggle the Panel Foundry inspector. Hover a control to see its hit-test call and, where available, the draw call. The relocation toolbar can also show the action ID and tooltip.

## Build and test

You need a local copy of the game, Python 3 with Capstone and pefile, and LLVM tools including `clang++`, `clang`, `lld-link` and `llvm-dlltool`. Run this on Linux.

```sh
./build.sh /path/to/SovietRepublic
```

The script reads the game and engine binaries to generate `build/gui_profile.h` and `build/gui_profile.json`. It builds `wrsr_gui.dll`, `resident_relocation.dll` and `wrsr_mod_browser.dll` in `build/`. With no argument, it uses `WRSR_GAME_DIR` or the default local Steam path.

To install a local build, copy the DLLs to `tesmioloader/plugins/` and both PNGs in `assets/` to `tesmioloader/plugins/editor/`. Start through TesmioLauncher. See the extractor and binding guides for test commands.

## Plugin development

- [GUI hooks and menu APIs](docs/architecture.md)
- [UI map](docs/gui-map/README.md) and [extractor](docs/extractor.md)
- [Bindings for C, C++, Rust and Python](docs/bindings.md)
- [Settings API](mods/mod_browser/README.md) and [C++ example](examples/gui_probe.cpp)
- [Workshop packaging](docs/workshop.md)

The library is GPL-3.0. The API header in `vendor/` comes from [TesmioLoader](https://github.com/MaxLegend/TesmioLoader) under the same license.

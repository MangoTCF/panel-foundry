# Panel Foundry examples

Run `./examples/build.sh` from the repository root with Clang and LLD installed. It builds three Windows x64 plugins in `build/examples/`. Copy the DLL for the example you want to try into `<game>/tesmioloader/plugins/` alongside Panel Foundry 0.4.2 or later. Enable the example in TesmioLauncher and restart the game.

| Example | Try it in game |
| --- | --- |
| [Styled menu](styled_menu.cpp) | Choose **Foundry example** below **Workshop**. Click the stock minus and plus buttons to change an in-memory counter. Use the back arrow or Escape to return to the main menu. |
| [Residence toolbar](residence_toolbar.cpp) | Open a residence and click the added plus button near the stock move-out controls. Look for `foundry example  residence action clicked` in `tesmioloader/tesmioloader.log`. |
| [Construction palette](construction_palette.cpp) | In a republic, open the compact construction palette and select **Pedestrians**. The stock dirt-road tool appears before the dirt footpath. |

Each DLL is independent. The menu counter and residence example leave the republic unchanged. The construction example changes the available tool list for the session. Remove or disable the examples when you finish trying them.

The [Python styled menu](../bindings/python/examples/styled_menu.py) demonstrates the same paper, heading and back arrow from a canvas callback. Install the [optional Python host and modules](../docs/bindings.md#python), then copy the script into `<game>/tesmioloader/python-mods/`. Choose **Python style example** below **Workshop**.

The [binding guide](../docs/bindings.md) links to basic native-menu examples in C, C++, Rust and Python. [GUI probe](gui_probe.cpp) is a reverse-engineering fixture that uses a generated profile and build-specific calls.

# Compact construction palette

Consume `wrsr.gui.construction` version 1 during `TsmPluginStart`. Both operations take native category and tool keys, and an optional tool key to insert before. Pass null to place it last. Use the [construction map](gui-map/construction.md) to find keys.

```cpp
#include "bindings/cpp/wrsr_gui.hpp"

const auto construction = wrsr::Construction::connect(host);
construction.move("roads", "road_bridge_concrete", "road_asphalt");
construction.add_stock("pedestrianway", "road_mud", "pedestrianway_mud");
```

Panel Foundry copies keys at registration and applies edits in order each time the game builds the compact construction palette. The return value reports whether the edit was queued. The loader log reports missing tools, missing categories and skipped edits. DLC and game settings affect which entries the stock palette creates.

`addStockTool` copies an existing stock tool or variant into a new category. The native vector allocates the new entry, and the game continues to draw and activate it. If the category already has the tool, it moves the existing entry. Use `moveTool` to reorder grouped tools in their current category. Use the key of any variant to move its existing group as a unit.

The C declarations are in [gui/construction.h](../gui/construction.h). The shared bindings expose the same methods in [Rust and Python](bindings.md).

## UI language

Consume `wrsr.gui.locale` version 1 and call `isRussian` on the GUI thread when choosing a label. The API reads the effective stock language table. It returns false before localization loads and for languages other than Russian. Plugins can use their default text in those cases. The C declaration is in [gui/ui_locale.h](../gui/ui_locale.h).

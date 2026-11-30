# Native GUI map

This atlas follows the PC-relative code addresses of the Windows 64-bit 1.2.0.9 game. It combines reviewed routes, controls and native instruction anchors with the complete site inventory from the extractor. Select a named surface to see its code groups and the evidence for each anchor. The other tabs search all indexed code groups and calls, including groups still awaiting a name.

| Guide | Regions |
| --- | --- |
| [Construction and HUD](construction.md) | Sidebars, toolbars, compact and expanded palettes, common tool cards, infrastructure, overlays, minimap, construction offices, and measurement |
| [Object and simulation panels](objects.md) | Building subtypes, vehicles and routes, storage, population, economy, research, and small callback-based popups |
| [Front end and editors](editor.md) | Main menu flows, saves, settings, Workshop, terrain and building tools, campaigns and scripts |
| [Common windows and rendering](common.md) | Notification history, objectives, confirmation dialogs, native infrastructure, icon initialization, and diagnostics |

## Shared override points

| Native layer | Reach | Library interface |
| --- | --- | --- |
| Main-menu row buffer at `0x2a6be0` | Root menu and added native pages | `addMainMenuEntry` and `addMainMenuPage` |
| In-world window dispatcher at `0x71f8e0` | Many building, vehicle, notification, and modal bodies chosen from a native window object | Validated call anchors for individual routes |
| Building toolbar at `0x72ede0` | Stock building action slots and overflow | `addButton` |
| Construction tool-card helper at `0x3a15a0` | Reused by compact and expanded palettes, Workshop, and the editor | Validated call anchors at the individual callers |
| Shared popup controller at `0x3ef90` | Generic confirmations and bodies assigned by a function pointer, including storage percentages, vehicle filters, and task reordering | `hookPopupBody` for the whole family or one body RVA |
| Shared settings-row helper at `0x28f430` | In-world gameplay settings whose text IDs arrive in the caller's fourth argument | Validated call anchors, including all 16 labeled gameplay rows |
| C3D panel, input, and language objects | Rendering, collision, input, and localized labels across many screens | `hookDraw`, `hookHitTest`, `hookLabel`, and `hookCall` |

The game uses C++ objects and shared callbacks in several of these layers. The large screen builders also contain inline layout and action logic. The atlas shows which controls use shared callbacks and where a screen builds additional controls itself.

## Generate and query

First produce the base index with [the extractor](../extractor.md). Generate the atlas using the matching executable.

```sh
game="$PWD/research/test-game"
python3 tools/index_gui.py --game "$game" --db research/wrsr-gui.sqlite
python3 tools/map_gui.py --game "$game" --catalog research/wrsr-gui.sqlite \
  --out research/wrsr-gui-atlas.sqlite --html research/wrsr-gui-atlas.html \
  --hooks research/wrsr-gui-hooks.json
```

Open the self-contained HTML file locally. The enriched SQLite still supports the base index queries and adds tables for reviewed surfaces, anchors, code-group coverage, relationships, and address references.

```sql
SELECT id, title, status FROM gui_surfaces WHERE title LIKE '%vehicle%';
SELECT printf('0x%x', rva), role, bytes, adapter FROM gui_anchors
  WHERE surface_id = 'common.notifications';
SELECT owner, sites FROM gui_group_coverage
  WHERE coverage = 'open' ORDER BY sites DESC;
SELECT printf('0x%x', rva), printf('0x%x', field_store), field_offset
  FROM gui_code_references WHERE target_owner = 0x41cd0;
```

The optional hook manifest exports each reviewed call's RVA and exact bytes for the existing `hookCall` API. It omits overlapping spans owned by library adapters. Consumers supply the C++ calling signature. Registration checks the current bytes again.

The merger checks the executable hash, decodes every anchor at an instruction boundary, and compares cataloged bytes and native symbol names. A new game version requires rechecking the reviewed anchors. `Runtime` means an isolated live check is recorded. `Static` identifies binary evidence. `Inferred` keeps a possible identity visible for further investigation. A code group can also be related by a call or by a loaded function address without being independently named. Dynamic resource names, virtual calls and some internal widgets still require runtime tracing.

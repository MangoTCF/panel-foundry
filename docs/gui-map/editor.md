# Front end, settings, Workshop and editors

This map uses the x64 Steam build 1.2.0.9. The addresses are RVAs in `SOVIET64.exe`. The [structured component map](../../data/gui-map/editor.json) includes exact call and instruction sites. Evidence comes from the local executable, PE unwind ranges, call edges, literal references and installed language tables. Labels were checked against the game files. The named controls and routes were traced statically in this pass.

## Front-end navigation

The outer frame calls the front end at `0x11db7a`. Its owner `0x27c490` reads the active screen at `game+0x5074` in `0x27ca1c`. Several text menus reuse the root menu's list state. The Building editor item demonstrates this at `0x280434` and `0x280443`, where the Workshop menu checks the activation flag at `game+0x5068` and compares the selected row at `game+0x506c`. List-heavy pages also have their own drawing, pagination and modal logic.

| Selector | Dispatch call | Owner | Screen |
| --- | --- | --- | --- |
| `0x01` | `0x27cb17` | `0x2a6be0` | Root menu |
| `0x02` | `0x27ca2a` | `0x2a1910` | Front-end saves and saved terrain |
| `0x03` | `0x27cadb` | `0x294480` | New-game and random-map settings |
| `0x05` | `0x27ca96` | `0x289b60` | Control settings |
| `0x06` | `0x27ca3c` | `0x27fa40` | Settings categories |
| `0x07` | `0x27caa8` | `0x287e10` | General settings |
| `0x09` | `0x27cacc` | `0x2893a0` | Graphics settings |
| `0x0a` | `0x27cb08` | `0x2878b0` | Credits |
| `0x13` | `0x27ca4e` | `0x27f3f0` | Tutorial categories and Wiki |
| `0x14` | `0x27cb26` | `0x27fe70` | Workshop categories and editor launchers |
| `0x15` | `0x27cb35` | `0x280780` | Subscribed and WIP Workshop items |
| `0x16` | `0x27cb44` | `0x283960` | Workshop item editor |
| `0x1e` | `0x27ca60` | `0x27d8a0` | Basic-mechanics tutorials |
| `0x1f` | `0x27ca72` | `0x27e320` | Transportation tutorials |
| `0x20` | `0x27ca84` | `0x27eec0` | Energy and networks tutorials |
| `0x22` | `0x27caba` | `0x288b40` | Warning messages |
| `0x62` | `0x27caf9` | `0x29dda0` | Campaign picker |
| `0x63` | `0x27caea` | `0x29e4e0` | Custom map picker |

The native map list builder at `0x290a20` is called at `0x2a6e0e` from Custom game and at `0x295c97` from setup. It populates names for stock maps, random terrain, biome packs and named regional packs. The map picker at `0x29e4e0` handles the selection and pagination rows. The new-game owner at `0x294480` covers simulation settings, map-specific gates and the Start action. Random terrain sliders use the helper at `0x114b40`, including direct calls for lakes at `0x2949d9`, hills at `0x294bc1` and terrain height at `0x294da0`.

Workshop's Terrain editor item calls the saved-list preparation helper at `0x280573`, sets the terrain browser flag at `0x28057d`, then sets selector 2 at `0x280587`. The saved browser lists create-new terrain presets in that mode. The same front-end browser contains deletion, corrupt and newer-version messages, missing Workshop content and DLC prompts. `0x2a59b8` is one of the app handoffs to the external Steam store through `ShellExecuteA`.

The in-world system panel at `0x3560c0` has save, load, exit and settings tabs. Its separate save file browser is `0x849290`, reached from the open-window dispatcher at `0x720546`. It handles new, overwrite, zip and cloud zip saves. Other window owners handle confirmation and compatibility prompts, including save overwrite `0x8401e0`, upgraded save versions `0x840800`, Save as `0x8412e0`, loading `0x84c010`, missing Workshop items `0x84c740` and deletion `0x84cfd0`. The in-world owner `0x32b8c0` displays save feedback. Completion is at `0x333b7e`, a low disk space warning at `0x333d18` and an autosave error at `0x333a84`.

## Settings builders

The front end and in-world settings panel share the control builders below. Several helpers forward dynamic text or use option keys, which explains why a literal-text search alone misses real controls.

| Settings | Front-end and in-world calls | Shared owner | Evidence |
| --- | --- | --- | --- |
| General and audio | `0x28806f`, `0x357614` | `0x28bac0` | Effects, UI and music volumes, scale, units, autosave, window behavior and bottom menu placement |
| Warnings | `0x288da6`, `0x359329` | `0x28c5a0` | Traffic jams, rail collisions, citizen conditions, utilities, fires and popup colors |
| Graphics | `0x2895fa`, `0x357c7a` | `0x28cd90` | Draw distance, terrain/tree/shadow/cloud detail, depth of field, particles, SSAO, water, grass and citizens |
| Control rows | `0x289eda`, `0x3580b1` | `0x28b2e0` | Control renderer dispatched independently of input capture |
| Control capture | `0x289ee2`, `0x3580b9` | `0x28ae90` | Button detection at `0x28af3f`, key conflict at `0x28afc5` and two-axis capture at `0x28b19f` |

The shared controls dialog at `0x28a3c0` owns key assignment feedback, discard confirmation and reset/save behavior. Redefinable actions and defaults also live in `media_soviet/sovietControls.ini` and `media_soviet/controls_default.ini`. In-world notification history has its own owner `0x3a4260`.

The in-world rules form calls `0x28f430` with its text ID in `r9d`. At `0x28f463` the widget copies it to `edx` for `GetString` at `0x28f4bd`. The immediate passed by each caller was checked against the installed English language table.

| Call | Rule | Call | Rule |
| --- | --- | --- | --- |
| `0x35840e` | Unsatisfied citizens reaction | `0x3587d3` | Global events |
| `0x358487` | Energy management | `0x35884c` | Vehicle availability |
| `0x358501` | Water management | `0x3588c1` | Pollution |
| `0x35857a` | Waste management | `0x358948` | Education simulation |
| `0x3585ef` | Maintenance | `0x3589cc` | Crime and justice |
| `0x358668` | Day/night cycle | `0x358a51` | Traffic simulation |
| `0x3586dd` | Seasons | `0x358ae3` | Realistic mode |
| `0x358756` | Building fires | `0x358b75` | Research |

## Workshop, progression and scripts

The Workshop entries span three owners. `0x27fe70` defines the root rows. `0x280780` draws subscribed and WIP lists, sorts and filters item cards and exposes unsubscribe. `0x283960` owns item authoring, including tag and description editing, image and terrain import, publishing progress, errors and legal agreement prompts. PNG and description import call picker helpers at `0x284210` and `0x284e40`. The Win32 filename dialogs are at `0x28363b` and `0x283828`. The browser handoff for a Workshop item is at `0x280ed9`. Shared download progress has its own branch of the front-end owner `0x27c490`.

The campaign picker `0x29dda0` covers A New Republic is Born, Soviet Revolution and Space Program. The separate campaign eligibility renderer is `0x290190`. `0x83b620` reuses the three front-end tutorial category builders from the open-window dispatcher. The in-world runtime `0x64d3b0` is called at `0x11d9e1`. The tutorial and campaign completion windows are `0x83b080` and `0x8458e0`.

The in-world Questions and answers route compares the literal `qa` key and calls `0x4b5680` at `0x33d989`. It resolves row text from runtime IDs, including at `0x4b5938` and `0x4b59b2`. Its native hit tests include `0x4b5a91` and `0x4b5c60`.

The in-world objectives and scripts panels are `0x3a6370` and `0x3a2ea0`. Scenario rewards and prerequisites resolve in `0x845f00`. Launch script/scenario, stop script and stop all scripts confirmations are `0x83bd90`, `0x83c410` and `0x83c910`. Scenario payloads and tutorial steps are data-driven. A separate visual scenario-authoring screen has no confirmed owner in this pass.

## Terrain editor

The in-world renderer `0x3367f0` locates terrain-editor subpanels by comparing native tab strings. The following are the exact native branch calls.

| Tab key | Dispatch call | Owner | Main controls |
| --- | --- | --- | --- |
| `terrain` | `0x33d9b6` | `0x249220` | Topography, texture/water, import DDS/PNG, terrain height and offset |
| `randomterrain` | `0x33d9d6` | `0x260440` | Algorithm, Perlin and diamond parameters, weights, generate and smooth |
| `watererosion` | `0x33d9f6` | `0x25e7a0` | Erosion angle, rain scale, global smoothing and brush |
| `makecity` | `0x33da16` | `0x25c3e0` | City generation, road distance, building mix and clear |
| `borders` | `0x33da46` | `0x25ad30` | Defaults, clearing polygon points, refreshing heights |
| `rocks` | `0x33da76` | `0x249f00` | Rock/oasis height and angle filters, generate/clear |
| `trees` | `0x33daa6` | `0x24b640` | Tree selection, manual placement, lines, collision and auto-fill |
| `resources` | `0x33dac3` | `0x24e240` | Paint/erase coal, iron, oil, uranium and bauxite |

The shared brush widget is `0x24e950`. The heightmap, rocks, trees, resources and erosion panels call it respectively at `0x249e8d`, `0x24a210`, `0x24d703`, `0x24e8ef` and `0x25ed3d`. It exposes inner and outer radius, strength, limit and cursor-height controls. The heightmap path enters the OS file chooser through `0x32bf43` → `0x2483a0` → `GetOpenFileNameA` at `0x2484c0`. The border-save validation modal is `0x83e730`.

## Building editor

The Building editor runs a separate GUI owner inside the same executable. Its frame owner `0xb5850` calls `0xe5b20` at `0xc1eb6`. The following native keys and exact string references locate subpanels within that large owner.

| Key | Reference | Representative controls |
| --- | --- | --- |
| `system` | `0xe5c10` | New/load/save, export to game, remove from game |
| `buildingparts` | `0xe7d62` | Elements and parts, new/copy/remove floors, custom NMF, import OBJ |
| `buildingsettings` | `0xeac2a` | Building type, workforce/capacity, production, consumption, resource and storage settings |
| `buildingconnections` | `0xf1c23` | Inner roads and variants, parking/stations, entry/exit/walking points |
| `buildingconstruction` | `0xf3716` | Costs, phases, connected parts and coefficients |
| `buildingparticles` | `0xf56cc` | Particle resources, crane and fire truck positions, light properties |
| `buildingvarious` | `0xe5d10` | Miscellaneous editor flags, including visual properties represented elsewhere in the owner |

OBJ import passes from `0xe8311` into `0xe4b00`, which calls the native wide character chooser at `0xe4b7b`. Type-changing confirmation also has a separate stock-modal owner at `0x83fbe0`. Shared owner labels can repeat in specialized building-type branches, so resolve the active type branch before choosing a patch site.

## Coverage boundaries

The map identifies native routes and representative controls for the front end and editors. Dynamic rows include selected saves, Workshop items, locale text, controls and scenario payloads. Steam and the Windows common-dialog controls run outside these local owners. The install also has a separate `ModelViewer.exe`, which is outside this `SOVIET64.exe` address map.

# Gameplay HUD, construction and map overlays

Mapped from the installed 64-bit WRSR **1.2.0.9** executable with PE timestamp `0x6b05a574`. The [construction data](../../data/gui-map/construction.json) records **79 surfaces and 1,501 anchor entries**. Addresses are instruction RVAs from `SOVIET64.exe`. They are suitable for inspecting or selecting a call site after checking its original bytes on this build.

## Gameplay shell

The game loop calls the GUI frame at `0x4a8fc7 → 0x3367f0`. That function contains the in-game HUD, controller input, sidebar, notifications, construction tooltip dispatch and major pane dispatch. The left sidebar renders from an indexed set of records. The loop reads a record at `0x33e288`, checks hover at `0x33e355`, resolves the record’s caption at `0x33e383` and stores a clicked record into game state at `0x33e454`. Later pane routing reads `game + 0xc6f0`, skips the record’s leading tag, then compares the string at `0x33d57b` and following instructions.

| Area | Owner | Representative anchors |
| --- | ---: | --- |
| Date and speed | `0x3367f0`, `0x354160` | Date renderer call `0x33ab8f`, eight-times-speed tooltip `0x339587`, hold input `0x3395eb` |
| Finance and weather | `0x3367f0` | Unlimited caption `0x33a7b6`, finite-value outputs `0x33a8ac` and `0x33a93a`, temperature and wind helpers `0x33b6fc` and `0x33b7a4` |
| Follow camera | `0x3367f0` | Cancel action `0x338cab`, FPS/static/dynamic captions `0x338e6a`, `0x338ea1`, `0x338ecb` |
| Quick tools and controller hints | `0x4fd910`, `0x9c500` | Assignment strip call `0x3388c2`, remove label `0x4fe5e8`, gamepad hint composer call `0x34b3a5` |
| Notifications | `0x4eb040`, `0x3a4260` | Compact tray call `0x339794`, complete inbox call `0x33d6e6` |
| Objectives, scripts and time-lapse | `0x3a6370`, `0x3a2ea0`, `0x3a35b0` | Dispatch at `0x33d706`, `0x33d6a6`, `0x33d6c6` |
| Questions and answers | `0x4b5680`, `0x4b3a80` | `qa` pane call `0x33d989`, detail open route `0x7205e0`, detail title `0x4b3b3b` |

Additional frame routes match `system`, `storage`, `trade`, `list`, `lines`, `population`, `const_offi` and `veh_replace`. The system, trade, list and population pages have their own content renderers. The keyboard path reads wireframe, near snap, topography, underground, GUI visibility and pause through the common input interface. The controller path separately reads the quick-tool and radial-menu actions.

## Construction

The compact bottom strip has its own render and input owner. Its caller at `0x33a5c2` invokes `0x94020` during the frame. The five root labels are General Transportation, Cargo & Storage, Networks, For Citizens and Industry. Funding options, infrastructure commit, view modes, citizen and goods sourcing, and the pin/hide control are handled there. The strip reads the native placement, size and auto-hide settings. Deeper category captions use runtime IDs, and the content loop calls the shared card helper at `0x09afc4` and registers a dynamic action at `0x09b071`.

Stock tool initialization calls the compact category factory at `0x30dcd1 → 0x550b0`. The factory defines 27 categories with explicit keys and localization IDs. It uses `0x54f20` to initialize each category’s icon from `editor/bottomtab_%s.png`. The resulting category array starts at `game + 0xc968`, with records of `0xb0` bytes. The compact strip indexes that array at `0x099df0` and writes a clicked category pointer to `game + 0xc980` at `0x09a052`. Inside its selected category, the strip reads the array at category offset `+0x50` and passes the current entry’s resolved descriptor to the shared card at `0x09afbd`. Category keys and tool keys can be looked up separately. The native resolver `0x3d8d0` scans `0x2d0`-byte descriptors at `game + 0xd320` and compares each record’s leading bytes with the tool key.

The data includes every category construction site and **826 literal descriptor references** across those factory blocks. For Plumbing, one call to the constructor at `0x071922` precedes the water pipes, wells, treatment and sewage definitions. The Waste category starts at `0x0756b4` and contains storage, recycling, separation, treatment, incineration and scrapping entries. The Space industry category starts at `0x06503d` and includes DLC5 research and rocket facilities. The same factory also defines Roads, Trains, Pedestrians, Ships, Airplanes, Cableway, General cargo, Aggregates, Liquids, Dry bulk cargo, Electricity, Heating, Residential areas, State infrastructure, Tourism, Trees & accessories, Food/alcohol/crops, Miscellaneous, Fossil fuels, Metallurgy, Advanced industry, Construction industry, Terrain tools and the editor’s CIV category. These are initializer references. The current game settings and content determine which entries the player sees.

| Collection | Dispatch call | Owner |
| --- | ---: | ---: |
| Full infrastructure palette | `0x33d615` | `0x3b4ce0` |
| Full building palette | `0x33d635` | `0x3a8f60` |
| In-game Workshop and editor building pickers | `0x33d657`, `0x33d67a` | `0x3a7190` |
| Construction office quick selection and modes | `0x33d7aa` | `0x617bd0` |
| Shared construction tool card | `0x09afc4`, `0x3a7f38`, `0x3b682a` | `0x3a15a0` |
| Detailed construction tooltip | `0x33f653`, `0x3a8e20` | `0x7e9cc0` |
| Measurement mode | `0x720502` for the window, `0x84863f` for the content | `0x848540`, `0x61fad0` |

The infrastructure page has separate controls and groups for road and pedestrian paths, bridges, tunnels, ships and buoys, factory connections, forklifts, aggregates, dry bulk, industrial pipes, fences and gates, overhead and underground electrical networks, heating, cableways, airports, heliports, rail and signaling. The map names individual stock descriptor references where the binary loads a literal name, such as `road_mud`, `rail_semaphore_chain`, `create_cableway` and `heating_pipe_big_underground`. The full building page has category controls for housing, services, education, tourism, supply chains, food, construction logistics, vehicle manufacturing, forestry, decoration, electrical and heat generation. Its category and tool records are supplemented by filtered, paginated Workshop and editor lists.

The shared card is a composition point. At entry the second argument is a tool descriptor. The helper reads the icon path at descriptor offset `+0xb5`, caches the graphics resource at `+0x58`, and renders, hit-tests and handles interaction. It sets up optional favorite, active selection, research requirement and mission requirement paths. For example, the favorite hints are `0x3a222b` and `0x3a225b`, one native hit test is `0x3a243f`, and the shared action registration is `0x3a2c4b`. A collection-level adapter needs to validate descriptor lifetime, state changes and group layout as well as the button draw and hit test.

The map also covers construction and demolition progress, the dialogs for assigning offices to a site, office and farm assignment lists, the full funding and cancellation area, and the unfinished-network label formatter. The machine-readable records include their owner addresses and anchors.

## Map and world overlays

The minimap is called from `0x3396d7` and `0x33a615`. Its dispatcher `0x4e77e0` calls the expanded shell `0x4e4f80` and tail-dispatches into the compact shell `0x4e5cf0`. Scale, move, city-name display and minimize are part of the shell. The expanded shell calls the five stock resource buttons at `0x4e56bc → 0x4e63b0`. Its separate render path at `0x4e510a → 0x4e42f0` configures the `MinimapColors` or `MinimapDesertColors` shader. The terrain quad at `0x4e4525` precedes the selected deposit quad at `0x4e492e`. The selector uses native resource icons and stock action keys for coal, iron, oil, uranium and bauxite.

World overlays use another renderer at `0x4c7760` for both the selected `mtlist` pane and the persistent overlay path. Its controls contain filter, camera-distance and persistent-display choices. Their mapped groups cover access to goods, services and education, utility connections, electricity, heat, water, sewage, construction, available flats, productivity, waste, wear, fertility, reconstruction and citizen activities. The adjacent world-indicator pass `0x4c57f0` handles the raw pressure/temperature/power captions separately from panel controls.

## Evidence and limits

The `static` rows tie addresses to instruction starts, call targets, raw literal keys, localization IDs or the state directly surrounding a branch. `inferred` marks the top status metric cluster, where the numeric and icon slots are identified as a group and need per-slot runtime confirmation. The existing catalog retains surrounding paint, input, text and other calls for each owner. Data-dependent contents such as installed Workshop lists, per-mode widgets and tool restrictions change with the current game state.

Read a site or its surrounding owner from the checkout with these commands.

```sh
catalog=research/wrsr-gui-1.2.0.9-v2.sqlite
python3 tools/index_gui.py --db "$catalog" --function 0x94020
python3 tools/index_gui.py --db "$catalog" --callers 0x54f20
python3 tools/index_gui.py --db "$catalog" --callers 0x3a15a0
python3 tools/index_gui.py --db "$catalog" --site 0x4e6715
```

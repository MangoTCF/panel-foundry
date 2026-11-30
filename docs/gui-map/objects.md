# Object windows and simulation panels

The [object-window map](../../data/gui-map/objects.json) covers residences, building variants, utility and storage sections, transport, citizens, municipal and republic statistics, research, and notifications in the WRSR 1.2.0.9 Windows executable. It records renderer owners, exact instruction addresses, and evidence for each surface. Addresses are RVAs relative to `SOVIET64.exe`. Use instruction RVAs with `hookCall` and the corresponding return RVAs for the typed label, draw, and hit-test hooks.

## Open windows and common controls

The simulation frame calls the open-window pump at `0x33BFEC`, targeting `0x71F8E0`. The pump walks the open-window pointer array backwards from game object offsets `+0xCB68` and `+0xCB60`. It passes the window and its stack index into the shared frame renderer at `0x7200DF → 0x7260C0`. The common renderer draws frames and captions, resolves context-dependent actions such as View this vehicle, and sets panel clipping at `0x729577`.

Three selectors lead to the body.

| Value source | Evidence | Meaning in this dispatcher |
| --- | --- | --- |
| Window `+0x34` | `0x7203AA`, `0x720524` | Modal kind. Kind `0x22` enters the research window at `0x7203B6`. Kind `0x0A` enters the empty-whole-storage confirmation at `0x720524`. |
| Window `+0x248` | `0x7205CF` | Object category. The pointer at window `+0x240` supplies the selected object. |
| Window `+0x23C` | `0x72073F`, `0x7209D1` | Additional per-window selection. Values 9 and 10 under vehicle category 1 use the picker. The building path interprets the same field through a separate mask and comparisons. |

| Object route | Native call → body | Evidence inside the body |
| --- | --- | --- |
| Building category 0 | Toolbar at `0x72111A → 0x72EDE0` and residence body at `0x721125 → 0x79E790` | Move-in checkbox, resident age and education, and utility alerts |
| Vehicle category 1 | `0x720757 → 0x813A40` or `0x721388 → 0x84D720` | Usual controls include schedules, refueling, rail status, wear, cargo, and orbital controls. The alternate route supports vehicle, depot, storage and favorites browsing. |
| Citizen category 2 | `0x720730 → 0x80D480`, then `0x80D508 → 0x7F91D0` | Home, family, tourist and foreign-worker details, needs, health and movement |
| City/area category 3 | `0x7206BA`, `0x720705` and `0x72071B → 0x80D530` | City information, rename, date established. An accounting branch also calls `0x7640C0` through `0x7206D9`. |
| Notification category 5 | `0x7205F5 → 0x4F11C0` | Notification details, location and dismissal |
| Questions and answers category 7 | `0x7205E0 → 0x4B3A80` | Guidance window |
| Line category 8 | `0x72076C → 0x80E520` | Stops, load rules, accept/discard changes, and vehicle spacing |
| Intersection category `0x0A` | `0x720781 → 0x795810` | Crossroad nodes, traffic-light enablement, road signs, cycle editor |
| Road-sign zone category `0x0B` | `0x720796 → 0x799890` | Next sign location and area speed limit |
| Picker categories `0x0C`, `0x0D`, `0x0E` | `0x721388 → 0x84D720` | Shared vehicle or storage choices. Exact category-specific titles depend on the caller. |

## Buildings and specialized bodies

For the default building window, `0x720A5F` loads the building-definition pointer from building `+0x318`. Its type at definition `+0x368` enters the comparisons beginning at `0x720A66`. Some cases also inspect definition `+0x36C` for a subtype. Most routes compose the toolbar first and enter a specialized body next. Construction progress, active fire, resource buying, and office assignment have separate gates and can bypass the everyday body. The JSON records the verified type comparisons and calls for more than fifty building branches.

| Branch or condition | Body | Representative widget or datum |
| --- | --- | --- |
| Residence type 2 | `0x79E790` | `0x7A0457` resolves Allow citizens to move into this building |
| Storage type 5, subtype `0x1D` | `0x752E20` | Horses in pasture and Vehicles in storage |
| Storage type 5, other subtypes | `0x753700` | Overflow settings, capacity and water quality |
| Transfer type `0x0B`, subtype `0x20` | `0x7D0390` | Cableway pole connection warning |
| Transfer type `0x0B`, other subtypes | `0x7CC370` | Throughput, input and output warnings, output priorities |
| Type `0x5A`, subtype `0x23` | `0x7C74E0` | Network throughput |
| Type `0x5A`, other subtypes | `0x7C68D0` | Network valve status |
| Transport type 0 or 1, subtype `0x20` | `0x8078F0` | Cableway engine, cabins, passenger and cargo mode |
| Transport type 0 or 1, other subtypes | `0x80C290` or `0x80A180` | Cargo or passenger station/terminal |
| Type `0x30`, subtype `0x2D` | `0x78DB70` | Rocket launch and orbit parameters |
| Type `0x30`, other subtypes | `0x78B3E0` | Air traffic control and runways |
| Distribution office types `0x2B`, `0x34`, `0x2D` | `0x778FB0`, `0x77D190`, `0x781510` | Road, rail and forklift task editors |
| Crime-services types `0x49` to `0x4D` | `0x772AC0`, `0x76E400`, `0x76C7B0`, `0x76FC00`, `0x7713C0` | Police, orphanage, court, prison and secret police |
| Window sub-selection 3 or 4 | `0x746330` | Resource purchasing form |
| Window sub-selection 8 or `0x0E` | `0x7481A0` or `0x74BEB0` | Construction-office or demolition-office assignment |

Shared subsections have their own anchors. `0x72AC60` calls the internal garbage stand at `0x72AD04 → 0x7B2580` and water/sewage readouts at `0x72AE7F → 0x72AED0`. The storage renderer `0x73CDB0` is reused across residences, office, production, depot and utility variants. Its residence caller is `0x7A2AF1`. The map also includes the electrical and heating readouts under `0x7388E0`, building load limits, maintenance, citizenship facilities, agriculture, production and scrapping, source infrastructure and low-frequency building bodies such as orbital test facilities and cableway pole warnings.

The residence's Allow citizens to move into this building control illustrates the common widget path. It loads building `+0x1414` at `0x7A046E`, passes a temporary state pointer to the shared widget at `0x7A04B2 → 0x3B4740`, and writes the resulting byte to building `+0x1414` at `0x7A04F5`. The shared widget calls native collision at `0x3B4871` and native draw at `0x3B495C`. The call catalog has 142 direct callers for this helper. For changes specific to residences, the residence's call is a narrower hook site.

## Simulation panels and lists

The simulation frame at `0x3367F0` uses string selectors for several panels. The actual selector strings come from referenced read-only data.

| Selector or panel | Native call → renderer | Representative evidence |
| --- | --- | --- |
| `trade` | `0x33D8A6 → 0x392C20` or `0x33D8CA → 0x380930` | Imports/exports, foreign labor, domestic production, and global prices. Game byte `+0x10438` chooses the renderer. |
| `list` | `0x33D8F6 → 0x36C200` | Vehicles, buildings, wear, sales and city lists, including the Sort by input at `0x36EAF6`. |
| `lines` | `0x33D926 → 0x377700` | Line sorting, pagination, creation and navigation |
| `population` | `0x33D94F → 0x365F10` or `0x33D959 → 0x36A0E0` | Demographic graphs, citizen welfare and loyalty. The population-counter helper is `0x3632E0`. |
| Resource inventory | `0x33D5F5 → 0x35E640` | Total amount, in buildings, in vehicles, and resource locations |
| Notification history | `0x33D6E6 → 0x3A4260` | Filtering, date, city, deletion and pagination |
| Research | `0x7203B6 → 0x837310` and `0x8383CE → 0x835230` | Institution selection and unlocks for buildings or tools |
| Loan list and loan detail | `0x3812BD → 0x4D33C0` and `0x380A31 → 0x4D5F00` | Borrowing limits, due dates and payment |
| Tourism and crime statistics | `0x3812CF → 0x4D7290` and `0x38130F → 0x4D8910` | Border arrivals, visitor outcomes, reported crime and institutional outcomes |
| Notification strip and detail | `0x4EB040` and `0x4F11C0` | Quick notification paging and event navigation |

The named controls and routes above have static binary evidence. The shared building toolbar, residence body, and both move-out tools also have earlier isolated runtime evidence in `research/native-gui-acceptance.txt`. The shared trade and population mode byte, several generic building-body variants, and DLC- or simulation-dependent activation predicates still have unresolved player-facing names. The map keeps distinct anchors for a label lookup, a hit test, input handling and game-state work when the owning routine exposes them. For example, the line-list Create new line control hit-tests at `0x377CAC` and calls its create path at `0x377D57`. The line-detail Accept changes control hit-tests at `0x810319` and reaches its commit call at `0x810390`.

To inspect an owner, its callers or an individual hook site in the original executable, use the existing catalog commands.

```sh
python3 tools/index_gui.py --db research/wrsr-gui-1.2.0.9-v2.sqlite --function 0x813a40
python3 tools/index_gui.py --db research/wrsr-gui-1.2.0.9-v2.sqlite --callers 0x3b4740
python3 tools/index_gui.py --db research/wrsr-gui-1.2.0.9-v2.sqlite --site 0x810319 --json
```

## Secondary popups and callbacks

Several small windows attach their native body through a callback instead of calling it directly. The frame enters the shared popup controller at `0x33DCAB → 0x3EF90`. This controller reads popup `+0x80` at `0x3EF9E` and calls the installed body at `0x3EFAD`. A zero pointer reaches the default confirm/cancel body at `0x3EFB1 → 0x3E0F0`. When popup `+0x48` signals acceptance, `0x3EFC1` enters the result dispatcher. That dispatcher loads the caller context from `+0x70` and invokes the optional apply callback at `0x3EBCB` through `+0x78`.

| Surface | Callback installed here | Body |
| --- | --- | --- |
| Research unlock card | `0x8364E7` loads the address, `0x8364F5` installs it | `0x41CD0` |
| Storage allocation percentages | `0x7440BF`, `0x7440C6` | `0x3F680` |
| Vehicle type filter | `0x62F69D`, `0x62F6AB`. Vehicle browser calls also load it at `0x857335` and `0x857AAB`. | `0x40220` |
| Vehicle sort options | `0x62FB42`, `0x62FB4B`. The purchase browser also loads it at `0x84F2EB`. | `0x40B40` |
| Alternate vehicle-browser filter | `0x858040`, `0x85804A` | `0x414A0` |
| Big garbage container contents | `0x73C3FF`, `0x73C406` | `0x42E90` |
| Reorder office tasks and assignments | `0x77B523`, `0x77B52A`. Rail, forklift, and work-assignment renderers also load it. | `0x43A70` |
| Work, free-time, and school destination percentages | `0x7B558A`, `0x7B5591` | `0x44B30` |

For these popups, the callback installation and its surrounding input path identify the surface. Reused labels such as Confirm or Show all provide supplemental evidence. The alternate vehicle-browser filter at `0x414A0` has a confirmed callback slot and its own apply handler. The precise filter field remains unresolved. Libraries limited to direct-call encodings can intercept a caller's popup-open call or a compatible engine call in the body. The callback invocations themselves use register or object-field operands.

The residual pass also located four branches of automatic vehicle replacement. The settings owner `0x62C1C0` resolves source method, wear and age thresholds, and the workplace or line columns. The replacement screen calls history at `0x63A9C5 → 0x6314C0` and the list of used types at `0x63BC3B → 0x62E070`. The list enters a per-type picker, which tail-jumps at `0x62BB7F` into the depot, storage and purchase chooser `0x629FB0`.

The trade chart renderer `0x85D3D0` calls series-label helper `0x323FE0` at two sites. The helper resolves imports, exports, production and consumption, tourism spending, and separated or burned waste. In the loading path, `0x4D0E70` loads the photo, hint, and star frames and passes a thread entry to `_beginthreadex`. The entry calls the worker `0x4D2490`, which resolves Hint at `0x4D3018`. Separate diagnostic producers include the excavator warning branch in `0x5230E0` and the world importer `0x455300`, which formats deleted-building and deleted-vehicle messages during load.

# Native GUI extractor and catalog

Run the extractor against a local 64-bit Windows game installation or isolated copy. It reads `SOVIET64.exe` and `C3DDLL64.dll`. The catalog also reads the game's language tables and checks whether executable resource paths exist beneath `media_soviet/`.

The Python tools use Capstone and pefile. On Arch Linux the packages are `python-capstone` and `python-pefile`. In another environment, install the `capstone` and `pefile` Python packages into the project's virtual environment.

```sh
game="$PWD/research/test-game"
python3 tools/extract_gui.py --game "$game" \
  --header build/gui_profile.h --report build/gui_profile.json
python3 tools/index_gui.py --game "$game" --db research/wrsr-gui.sqlite
```

The extractor normally takes about a second on the 1.2.0.9 test copy. The full executable index is a separate command. Generated data belong in the local workspace. Mod sources can refer to symbolic names from the profile.

[The C3D ABI header](../engine/c3d_abi.h) describes the Windows x64 call signatures for the panel, input, language, font and texture functions Panel Foundry uses. Resolve their addresses from the generated profile and check the profile against the loaded game before calling them.

## Build profile

The header exposes the `wrsr_profile` namespace. Each native hook site has a `*_rva` constant and a `*_bytes` array containing the exact instruction bytes read from the selected executable. Other address constants end in `_rva`. Decoded object fields use `_offset`. RVAs are relative to the loaded module base.

The JSON report has these keys.

- `schema` identifies the report format.
- `game` and `engine` record the PE timestamp, image size, preferred base, file SHA-256, and executable-section SHA-256.
- `symbols` maps game addresses by name. Engine API imports use their named IAT entries from the executable's PE import table.
- `offsets` contains the native main-menu item fields, panel dimensions and position recovered from C3D exports, and the relocation-tool record stride.
- `patches` records the native instruction bytes and resume address of each hook site.
- `code_guards` and `engine_guards` contain the surrounding code spans needed for runtime compatibility checks. `structure_sha256` fingerprints those spans.

The extractor searches exact instruction shapes in the native function's unwind ranges. It permits displacement changes for PC-relative branches and data accesses, then decodes the targets and compares them with independent evidence. Examples include the stock action identifier, the native branch that skips a toolbar slot, the installed localization import, and the two routes to the same button's draw block. A patch span must end between instructions. A prologue that TesmioLoader copies must be position independent.

The profile covers the main menu, building toolbar, popups and resident relocation in WRSR 1.2.0.9. The catalog indexes calls to UI functions throughout the supplied executable.

## Browse native GUI code

The SQLite catalog includes executable GUI calls and their bytes, all statically identified call edges, grouped functions and unwind fragments, references to native resource filenames, stock action IDs, and the installed translations. The `sites` view brings those names and call locations together. A row with `hookable=1` has an encoding accepted by the library's generic native call hook. Look at the surrounding function to identify the right call and its argument signature before modifying it.

```sh
catalog=research/wrsr-gui.sqlite
python3 tools/index_gui.py --db "$catalog" --find 'Custom game'
python3 tools/index_gui.py --db "$catalog" --find 'building_moveworkers_normal'
python3 tools/index_gui.py --db "$catalog" --symbol 'Collision'
python3 tools/index_gui.py --db "$catalog" --resource 'editor/'
python3 tools/index_gui.py --db "$catalog" --components
python3 tools/index_gui.py --db "$catalog" --function 0x2a6be0
python3 tools/index_gui.py --db "$catalog" --callers 0x2a6be0
python3 tools/index_gui.py --db "$catalog" --site 0x2a6dbb --json
```

`--language Russian --find '…'` searches the corresponding BTF table by recovered label ID. A GUI call can index a label shared by several screens. Use the function and caller relationships to distinguish those occurrences.

Direct imports, recognized import thunks, and the profiled stock layout calls have names. Runtime indirect calls such as virtual dispatch, dynamic text IDs, and resource paths assembled from game state can require further analysis. The catalog records raw references and machine code evidence separately from confirmed high-level GUI components.

## Rebuild after a game update

1. Keep a test copy of the updated game and regenerate the profile.
2. If extraction reports an unexpected shape or multiple matches, generate a catalog for the new executable. The catalog can still build its engine call and resource index when a semantic adapter fails to resolve. It records that state in `meta.profile_status`.
3. Inspect the new function around its stable callers, labels, or stock action IDs. Update the signature in `tools/gui_signatures.py` and its structural checks when necessary. If the native stack or object layout changed, update the affected adapter too.
4. Regenerate and rebuild. Verify the affected menu or panel in the test game before installing.

Set `WRSR_TEST_GAME` to a local game copy. Tests change copies of the executable to check that extraction accepts a moved string and rejects changed stack layouts, wrong branch targets, and ambiguous matches.

```sh
WRSR_TEST_GAME="$game" python3 -m unittest discover -s tools -p 'test_*.py' -v
```

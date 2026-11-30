# The Republic Ledger

Choose **Mods** directly after **Workshop** in the main menu. Select an active plugin on the left. Its **Details**, **Settings** and **Files** appear on the right. Settings can include editable values registered by the plugin, read-only live values, and INI values grouped by section and marked with their source.

The browser reads the current startup records from `tesmioloader.log` and confirms each DLL is still mapped in the process. It excludes disabled plugins, rejected DLLs and plugins whose `TsmPluginStart` failed. This includes plugins discovered from Workshop subscriptions.

The settings viewer reads matching INIs next to the DLL, declared package defaults, and overrides in the loader, `plugins` and `user_config` directories. Each file retains its source. The viewer displays up to 512 read-only settings per plugin and shortens long values. It masks values of common credential keys.

## Build and install

Run these commands from the repository root on Linux with LLVM installed.

```sh
./build.sh
./mods/mod_browser/build.sh
./mods/mod_browser/test.sh
```

Copy `build/wrsr_gui.dll` and `build/wrsr_mod_browser.dll` into the game's `tesmioloader/plugins/` directory. Open the game through TesmioLoader, then select **Mods**. The browser uses the same game and loader builds as the library.

## Provide metadata from a plugin

Include [mod_metadata.h](mod_metadata.h). During `TsmPluginStart`, consume `WRSR_MOD_METADATA_SERVICE` at `WRSR_MOD_METADATA_VERSION`. The browser can be an optional dependency.

```cpp
const wchar_t* batchLimit(void*) { return L"10 people"; }

static const WrsrModSetting settings[]{
    {L"Batch limit", batchLimit, nullptr},
};
static const WrsrModMetadata metadata{
    "example", L"Move intact households into a residence.", nullptr, settings, 1,
};

const auto* browser = static_cast<const WrsrModMetadataApi*>(
    host->consume(WRSR_MOD_METADATA_SERVICE, WRSR_MOD_METADATA_VERSION));
if (browser && browser->size >= offsetof(WrsrModMetadataApi, addInteger)) {
    browser->describe(&metadata);
}
```

Use the plugin's DLL stem as its ID. The strings, setting declarations and callbacks must remain valid for the session. The browser calls value callbacks on the GUI thread when entering Settings.

An editable setting uses `WrsrModIntegerSetting`. Check that `size` covers `addInteger`, then register an integer setting with the plugin ID, a stable setting ID, display name, description, range, step and default. Set `requiresRestart` when the game applies the stored value on its next launch. The read and write callbacks run on the GUI thread. The plugin owns persistence and should leave its setting unchanged if a write fails. Housing Exchange provides a working example. [Setting declaration](mod_metadata.h)

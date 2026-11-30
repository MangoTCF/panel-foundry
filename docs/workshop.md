# Workshop releases

Use a local copy of the game version you plan to support. Install Python Pillow and Fontconfig for the cover renderer.

```sh
./build.sh /path/to/SovietRepublic
python3 tools/package_workshop.py \
  --item-id panel-foundry=3848398706 \
  --item-id republic-ledger=3848399620 \
  --item-id housing-exchange=3848400174
```

Each folder under `build/workshop/items/` has a DLL package, its license and source, a 1280 × 1280 cover, and listing text in English and Russian. Use `description.txt` for English and `description.ru.txt` for Russian.

The generated VDF defaults to private visibility. SteamCMD can apply it with `workshop_build_item <absolute path to workshop.vdf>` in an authenticated session. Use the same item IDs for future updates. To update the Russian description, set the update language to `russian` and submit the Russian text in its own update. Use English for the default description. [Steamworks localization API](https://partner.steamgames.com/doc/api/ISteamUGC#SetItemUpdateLanguage)

## Items

Both mods require Panel Foundry. Panel Foundry requires TesmioLoader.

- [Panel Foundry](https://steamcommunity.com/sharedfiles/filedetails/?id=3848398706)
- [The Republic Ledger](https://steamcommunity.com/sharedfiles/filedetails/?id=3848399620)
- [Housing Exchange](https://steamcommunity.com/sharedfiles/filedetails/?id=3848400174)

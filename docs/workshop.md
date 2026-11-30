# Workshop release

Build against the game version you plan to support, then stage the package from the release commit.

```sh
./build.sh /path/to/SovietRepublic
./package.sh
```

The upload folder is `build/workshop/panel-foundry/content`. It contains the plugin, license, bilingual documentation and a library source archive. The 1280 × 1280 cover and listing text sit next to the upload folder. [Example mods and their source](https://github.com/MangoTCF/panel-foundry/releases) are distributed through GitHub.

Use `description.txt` for the default listing and `description.ru.txt` with Steam's update language set to `russian`. Update Workshop item 3848398706 and keep TesmioLoader item 3773169177 as required. [Steamworks localization API](https://partner.steamgames.com/doc/api/ISteamUGC#SetItemUpdateLanguage)

The Republic Ledger and Housing Exchange each package and publish their own sources. [The Republic Ledger](https://github.com/MangoTCF/republic-ledger), [Housing Exchange](https://github.com/MangoTCF/housing-exchange)

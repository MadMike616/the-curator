# The Curator

A configurable town merchant, Salvage service and persistent barter Market for offline Diablo II: Resurrected mods. By **MadMike**, MIT licensed. Plugin ID: `madmike-town-vendor`.

The Curator appears beside the stash in every town. Mod authors choose its services in one `.curator` file:

- **Trade:** an optional native shop for mod-specific items, with one to four stock tabs and normal gold prices.
- **Salvage:** ordered conversion recipes or a weighted reward lottery, with an independent saved inventory page.
- **Market:** rotating item offers, finished runewords, rune/gem/key packs, and player listings with persistent escrow, sale notifications and payments to collect.

The supplied `base.curator` **omits Shop entirely**. It enables Salvage and Market, includes an example Salvage lottery, and uses the accompanying base-game pricing database. It contains no custom mod item codes or mod-specific named prices. Custom mods should compile a matching Market catalog for their modified named items or affix tables.

## Install and configure

Download the Windows x64 runtime ZIP from [Releases](https://github.com/MadMike616/the-curator/releases), extract it into the selected mod root, then follow the **[complete installation and authoring guide](GUIDE.md)**. The DLL alone is not a complete installation: the Curator needs its merged NPC, localization and town-placement data.

The guide covers extraction, the preserving data installer, Creator, `.curator` sections, Shop stock, Salvage recipes, lottery odds, pricing, custom catalogs, save compatibility and troubleshooting. **[BUILD.md](BUILD.md)** covers building the DLL and Creator, dependencies, tests and packaging.

Requires a Windows x64 D2RLoader host providing SDK **0.5.0 / ABI 5** services, supported offline expansion play and D2RLoader extended saves for persistent custom inventory pages. Native contracts were audited against D2R **3.4.95032 / D2RLoader 1.4.1**; required bytes, layouts and services are checked at runtime. Unsupported contracts fail closed. There is no blanket executable-version gate. See [HOOK_INVENTORY.md](HOOK_INVENTORY.md) for interception sites and compatibility limits.

**Using Market together with Grail On requires [MadMike's Grail On fork, version 1.0.1 or newer](https://github.com/MadMike616/D2R-Tools/tree/main/plugins/grail-on).** Its page-ownership fix keeps Market stock and listed items out of Grail cleanup. Older Grail On builds can interfere with Market escrow. Replace the existing Grail On DLL with the fixed fork; do not install both copies. Market also works without Grail On installed.

Market is a local simulation. It does not connect players, real trading sites or an online economy. Price estimates are configurable examples, not live quotes or promises that an item will sell. Preserve Market state together with the mod's character saves when backing up or moving an installation.

## License and credits

[MIT](LICENSE). Dependency and game-asset notices are in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md). Blizzard assets remain subject to their own rights and require an installed game.

If you redistribute this plugin or a modified version, credit to **MadMike** in your README or release description is appreciated. This credit is optional under the MIT License and is not an additional license condition. MIT's copyright and license notice requirements still apply.

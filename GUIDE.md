# The Curator: installation and mod-author guide

## 1. Services and intended use

The Curator is an independent NPC beside each town stash. Its `.curator` file selects Shop, Salvage and Market separately. Disabling Shop removes the Trade option and its stock tabs; disabling Salvage or Market removes that service. The NPC uses an isolated Dark Wanderer appearance whose own ambient music and vocal events are removed.

**Trade is primarily a place for a mod author to sell mod-specific items without adding them to another NPC's stock.** It uses the game's native gold purchase transaction. Market is a separate barter economy using configured currencies. Salvage converts real items into configured rewards. Supported play is offline expansion play, including the supported expansion banks exposed by the loader. This is not a network trading service.

## 2. Install into a mod

### Before choosing an installation method

Use the complete Windows x64 runtime ZIP and a loader providing SDK 0.5.0 / ABI 5 services. The currently audited native build is D2R 3.4.95032 / D2RLoader 1.4.1. Required bytes, row sizes, revisions, pointers and service fields are checked; a different executable may fail those checks.

**If you use Market and Grail On together, install [MadMike's Grail On fork, version 1.0.1 or newer](https://github.com/MadMike616/D2R-Tools/tree/main/plugins/grail-on).** That fork verifies ownership before Grail cleanup or item transfers, preserving Market stock and escrow on their separate pages. Older builds can mistake another plugin's items for Grail items. Replace your existing Grail On DLL while the game and loader are closed; keep only one active copy and follow the fork's installation/build instructions. Market itself does not require Grail On.

Choose **Method A** when adding Curator to your own existing mod. Choose **Method B** when you are a mod creator preparing a complete download for other players. If a mod already includes Curator, follow that mod's instructions; do not install a second copy.

The runtime ZIP is the download for playing. The separate Creator ZIP is an optional editor for authors. The source ZIP is for building/development. Ordinary installation does not require programming, Python, PowerShell or an installer EXE.

### Method A: add Curator to your own mod

These steps use `MyMod` as an example. Replace it with your mod's actual name.

1. **Close the game and D2RLoader.** Make backup copies of your mod folder, character saves and shared stash. Keep those copies somewhere outside the folders you are about to change.
2. **Find your mod folder in File Explorer.** It is normally `Diablo II Resurrected/mods/MyMod/`. Inside it, `MyMod.mpq` must be a folder containing `data`, rather than a packed MPQ archive. A loose `data` folder directly inside the mod root is also supported. Ask the mod author if your download only provides a packed archive.
3. **Download and extract the runtime ZIP into the mod folder.** Right-click the ZIP, choose **Extract All**, then copy its `d2rloader` folder into `mods/MyMod/`. Allow the folders to merge. Check that the DLL is at `MyMod/d2rloader/plugins/d2rl-town-vendor.dll`; avoid an extra nested ZIP-name folder. When updating, replace only this plugin's files. Keep only one Curator DLL; an older prototype uses the same plugin ID.
4. **Supply any missing original game files.** Use Ladik's Casc Viewer and the [file list below](#original-game-files-for-method-a-step-4). Extract into `MyMod/d2rloader/plugins/basefiles-and-backups/basefiles/`, keeping the `data` folder structure. Do not copy vanilla files over the mod's active `data` folder. Existing loose mod files take priority. If the mod has custom compiled item, NPC or preset tables but no matching TXT sources, obtain those sources from its author; the installer refuses to replace unknown custom definitions with vanilla ones.
5. **Enable extended saves for Salvage and Market.** With the game and loader closed, open `MyMod/d2rloader/config/d2rloader.toml` in Notepad. Find the existing `[d2rcore.save_format]` section and set its `mode` to `"extended"`, as shown below. Leave other settings unchanged and save. If the file does not exist yet, launch D2RLoader with that mod once, close it, then edit the generated file. If I Hate TOMLs manages this configuration, make the same change in its saved copy under the game's `d2rloader/I Hate TOMLs/MyMod/` folder. Extended saves require D2RLoader afterward; removing Curator does not convert them back. Use your earlier save backups when reverting.
6. **Check Grail On if you use it.** Combining Market with Grail On requires MadMike's fixed fork linked above, version 1.0.1 or newer. Replace the old Grail DLL while the game and loader are closed; keep only one active copy. You can use Market without Grail On.
7. **Launch this mod through D2RLoader.** The Curator DLL installs its data and creates the default active `.curator` file automatically if one is missing. When the setup-complete dialog appears, close D2RLoader completely and launch the same mod again before playing. If setup reports a missing file or conflict instead, read the loader log, supply the reported input or ask the mod author, then retry. Do not create a completion marker yourself.
8. **Visit the stash in town.** The Curator should be nearby with Salvage and Market. Shop/Trade is disabled in the default file. Try a disposable Salvage input and an inexpensive Market transaction, then Save and Exit and reload to check persistence. See [the verification checklist](#verify-in-game).

The save-format section should read:

```toml
[d2rcore.save_format]
mode = "extended"
```

#### The default `.curator` is created automatically

You do **not** need to download, rename or copy an example `.curator` to complete Method A. During successful first-run setup, the DLL writes its embedded premade example to:

```text
MyMod/d2rloader/config/custom-town-merchant-salvager/shop-and-salvage.curator
```

This is the active file that determines the services, recipes and Market catalog. It contains:

- **Salvage enabled:** a populated **Unique and set items** recipe with the example reward groups and probabilities. The example has a 30% failure chance; successful rolls select from rune and other-reward groups. Recipes are checked from top to bottom and the first enabled match wins. [Section 3](#3-the-premade-example) describes the supplied odds.
- **Market enabled:** the premade base-game item catalog, currencies, price bands, valuation rules and Market settings. The Market selects eligible offers and determines asking prices from these definitions. The pricing database was used to build this catalog; players do not need to install or run the database. The game does not fetch live prices from websites.
- **Shop disabled:** no Shop section, stock or Trade tabs. A mod creator can enable Shop later and add mod-specific stock.

An existing active `.curator` is preserved byte for byte. If the mod author already supplied one, its definitions are used instead of the default. Custom items and changed named-item/affix tables are not automatically given prices: the author must provide a matching catalog. Creator is only needed when you want to change the supplied definitions.

#### Original game files for Method A, step 4

Open your installed game in **Ladik's Casc Viewer** and extract the following files. The list covers the default Salvage and Market setup. Preserve their paths inside the base-file folder:

| Folder in the game archive | Files to extract |
|---|---|
| `data/global/excel/` | `monstats.txt`, `monstats2.txt`, `npc.txt`, `monpreset.txt`, `objpreset.txt`, `weapons.txt`, `armor.txt`, `misc.txt`, `itemtypes.txt`, `uniqueitems.txt`, `setitems.txt`, `magicprefix.txt`, `magicsuffix.txt`, `itemstatcost.txt`, `properties.txt`, `qualityitems.txt`, `gems.txt`, `runes.txt` |
| `data/hd/character/` | `monsters.json` |
| `data/hd/items/` | `items.json` |
| `data/local/lng/strings/` | All `.json` files in this folder |
| `data/global/tiles/act1/town/` | `townn1.ds1`, `towne1.ds1`, `towns1.ds1`, `townw1.ds1` |
| `data/global/tiles/act2/town/` | `lutn.ds1`, `lutw.ds1` |
| `data/global/tiles/act3/docktown/` | `docktown3.ds1` |
| `data/global/tiles/act4/fort/` | `fortress.ds1` |
| `data/global/tiles/expansion/town/` | `townwest.ds1` |

For example, the extracted `monstats.txt` should be here:

```text
MyMod/d2rloader/plugins/basefiles-and-backups/basefiles/data/global/excel/monstats.txt
```

The DLL copies missing runtime item inputs from this folder without replacing existing mod versions. A Shop-only custom file does not need the full Market item-input set. The originals must come from the installed game: the plugin download does not contain a raw extraction, and SDK 0.5.0 has no supported archive-file reader for retrieving it automatically.

### Method B: distribute a ready-to-play mod

Here the **mod creator performs the extraction and setup**. Players receive the prepared result and should not need Casc Viewer, Creator, Python or PowerShell.

1. **Make a separate working copy of your mod.** Use this copy for integration and keep your usual development copy and saves backed up.
2. **Complete Method A in that copy.** Let setup finish, restart D2RLoader and verify that Curator works. The DLL creates the default `.curator` automatically. If you already have a validated custom file, place it at the active path before first launch; setup preserves it.
3. **Close the game and loader. Install the optional Creator ZIP if you want custom content.** Extract it into the same mod root. Open `d2rloader/tools/town-vendor/Merchant Creator.exe` and select the mod root if prompted. Keep the sibling `_internal` folder with the EXE.
4. **Choose Shop, Salvage and Market independently.** Add your mod-specific Shop stock if wanted. Put specific Salvage recipes above general categories using Move up/down. Configure Market settings and import a catalog built for your mod if its item definitions differ from the premade catalog. [Section 8](#8-pricing-database-and-custom-catalogs) covers that authoring work; the player does not perform it.
5. **Save your active `.curator` without password protection.** The file must be at `d2rloader/config/custom-town-merchant-salvager/shop-and-salvage.curator`. An unprotected file works on every player's Windows account. Do not distribute your account-bound `.key` cache. Creator is optional for players using this supplied file.
6. **Test your final content through D2RLoader.** Check all towns, enabled services, ordinary vendor behavior, configured stock and recipe ordering. Test a low-value Market listing, cancellation/return and collection. Save and Exit, reload, and confirm items and payments persist correctly. Include the fixed Grail On fork if your mod combines Grail On and Market.
7. **Create a clean player-package folder.** Copy the prepared mod data, the Curator runtime files/documentation/licenses, your active `.curator`, and your mod's required portable loader settings into it. Preserve all runtime item TXT/art inputs prepared by setup; the plugin still reads them during play. Include the genuine `d2rloader/config/madmike-town-vendor-install.toml` marker generated by successful setup **with the exact prepared mod data**. This marks an already integrated installation so each player does not run setup again. Never invent the marker or use it to bypass unfinished setup. Generic plugin ZIPs and configuration examples must not contain a completed marker.
8. **Remove personal and development data from the player-package copy.** Leave out character saves, shared stashes, `market-state/`, local `.key` files, backup folders and the raw `basefiles/` extraction. Keep the installed Curator appearance and merged mod data. Creator can remain a separate optional download. Preserve the MIT and third-party notices; MadMike credit is appreciated under the optional README credit note.
9. **Test the actual ZIP as a fresh player installation.** Extract it to a clean mod folder and launch it through D2RLoader without your personal backups, keys or base-file extraction. Use a fresh test character. Verify the Curator and your supplied content, then Save and Exit and reload. The prepared package should not ask the player to extract files or run first-time setup. If it does, fix the package and repeat this check before distributing it.

Your player-facing instructions can then be: **install the required D2RLoader version, extract the mod into `mods`, select the mod in D2RLoader, and play**. Tell players that its Salvage/Market persistence uses extended saves. Keep existing players' saves and Market state when distributing updates; a fresh-download cleanup list is not an instruction to delete their data.

### Installed file locations

Paths below are relative to the selected mod root:

| Location relative to mod root | Purpose |
|---|---|
| `d2rloader/plugins/d2rl-town-vendor.dll` | Release plugin |
| `d2rloader/plugins/madmike-town-vendor/` | Guide, notices and examples |
| `d2rloader/tools/town-vendor/Merchant Creator.exe` | Optional authoring tool from the separate Creator ZIP; keep its sibling `_internal` folder |
| `d2rloader/config/madmike-town-vendor.toml` | Loader metadata and legacy settings; generated when needed |
| `d2rloader/config/custom-town-merchant-salvager/shop-and-salvage.curator` | The single active service-definition file |
| `d2rloader/config/custom-town-merchant-salvager/market-state/` | Runtime ledgers, transactions and sale notices; preserve with saves |

### What automatic setup changes

First-run setup prepares files before gameplay hooks are installed. Its restart request ensures that town data, compiled tables, localization and appearance are loaded together.

The first-run Windows dialog follows the Windows UI language, with English as the fallback. In-game text follows the game language. Both include all 13 supported game languages.

The installer appends five owned NPC identities and pricing rows, adds an owned graphics row and HD aliases, inserts only owned strings in all 13 supported languages, and places a reserved marker beside each stash. It preserves row order, maps TSV columns by exact name and rejects conflicting markers/identities. It disables combined town caches where needed. Only reviewed version-18, tag-free DS1 files are supported; modified towns with an occupied target location need manual placement work.

Setup runs during plugin initialization and holds the shared mod installer lock through planning, backups, writes, rollback and completion. Replaced files are backed up under `d2rloader/plugins/basefiles-and-backups/backups/madmike-town-vendor/`, including a restore manifest. Stale compiled versions of changed owned tables are backed up and removed. Failure rolls completed writes back; missing/unsupported inputs leave setup retryable. The plugin does not install its gameplay hooks in the launch that changes data.

The `madmike-town-vendor-install.toml` completion token is committed last. Completed installations, including those made by the earlier installer, are skipped on subsequent launches. The token is not shipped in release defaults. To deliberately repeat setup, back up the installation and remove only that owned token while the loader is closed. Customized appearance/identity collisions are refused.

Runtime ledgers, characters, other plugins and the loader's save-format settings are not changed by setup. Extended-save selection remains a deliberate loader-level choice because it affects existing characters and save rollback; the DLL initializes only its own settings.

### Verify in game

Launch through D2RLoader yourself. Check the Curator beside each town stash, enabled menus, input and ordinary NPC behavior. Before using valuable items, test a disposable Salvage input and a low-value Market listing, then Save and Exit and reload. Confirm escrow stays out of normal inventory, cancellation returns its original item, and collecting a sold listing adds payment once. Check Ctrl roll ranges against normal tooltips.

## 3. The premade example

`base.curator` omits `town-vendor` and `stock` completely. Shop is off, Salvage and Market are on. No Trade tabs are created.

Its Market catalog contains **9,010 templates and 43 payment currencies** compiled against extracted base-game Reign of the Warlock 3.4 tables. The source database `balance/pricing.sqlite` contains the same researched economy restricted to base-game item codes and vanilla named-item records. Custom mod names, custom codes and mod-specific named valuations are excluded. Entries unsafe to generate remain ineligible for NPC offers even where a valuation is retained.

The Salvage example follows MadMike's reward structure. It appears as a populated **Unique and set items** recipe in the same list as every other recipe. It accepts non-quest Unique/Set inputs that earlier recipes did not handle. It has 30% failure, with the remaining chance divided equally between rune and other-reward groups. Rune rewards select one to three items using amount weights 70/25/5. Other rewards select one to ten using weights 50/25/10/5/3/2/2/1/1/1. Groups contain gems, jewels, jewelry, named equipment and materials; low rune grades are more common. The recipe viewer calculates exact odds from the file. `salvage-example.toml` is its editable source. Mod-only reward codes from the original mod are omitted from this public example.

Loading an example changes the Creator draft. It does not apply until saved. Preserve your custom file before replacing its selected sections.

## 4. Creating a custom `.curator`

Optionally extract the separate Creator ZIP into the mod root, then launch Merchant Creator and select that root. It reads the mod's actual item catalog and active file. Choose **Include Shop / Salvage / Market** independently, edit the relevant pages, then **Save changes** for that mod or **Export** a separate `.curator` for distribution. Use Load preset to start from an example. Saving while the game/loader is running is refused. Creator is for authoring; users of a supplied `.curator` do not need it.

The file contains metadata, feature flags, the selected service sections, an item catalog for Shop/Salvage and a separately compressed Market catalog. It is not plain TOML. Do not edit its bytes or rename TOML to `.curator`; use Creator import/export or the Python source APIs.

The logical feature selection looks like this in authoring form:

```toml
[features]
shop = false
salvage = true
market = true
```

With Shop false, omit `town-vendor` and `stock`; with Salvage false, omit `scrap`; with Market false, omit `market` and `market-catalog`. Creator enforces consistency. Shop/Salvage also carry `recipe-catalog`, built from the intended mod's tables. Use Creator for that catalog rather than inventing widths, ancestry or quest flags.

Optional password protection defaults to off. Protected files must be unlocked on the Windows account running the game. The local `.key` cache is bound to the exact file/account; do not distribute it or expect it to work elsewhere. Unlock updated protected files again. A mod intended to work immediately for every player should normally ship an unprotected file.

Saves preserve unrelated TOML sections and the user's `[iht] exclude` choice. The IHT mirror is synchronized, or removed if exclusion is enabled. IHT metadata is not the plugin's enable switch. Never distribute runtime ledgers, local keys, user saves or installation-complete tokens as generic defaults/examples. A fully prepared mod retains its genuine setup marker only alongside its verified installed data, as described in Method B.

## 5. Optional Shop stock for mod creators

Enable Shop, choose one to four distinct category names, and add codes from the target mod's catalog. Each stock entry selects code, category, copies and quality. Supported qualities are Normal (2), Magic (4), Rare (6) and Unique (7). Limits are 128 entries, 100 copies per entry and 400 copies total; each tab must fit its native grid. A category name uses 1–32 UTF-8 bytes.

Example stock draft:

```toml
[town-vendor]
enabled = true
categories = ["Materials", "Equipment"]

[[stock]]
code = "r01"
category = "Materials"
quantity = 3
quality = 2

[[stock]]
code = "cap"
category = "Equipment"
quantity = 1
quality = 2
```

Replace the example codes with real mod-specific codes. The mod must define those items first; this plugin does not create item table definitions. The native transaction determines gold price and purchase rules. Configured stock remains available through the normal permanent-stock mechanism. There is one stock list, no testing stock switch and no one-gold override. Separate town identities keep stock independent. Other vendors retain their native behavior.

## 6. Salvage recipes

The **Salvage** tab contains one recipe list. Select a recipe to see its accepted items and rewards directly. Add, Copy, Remove, Move up and Move down edit that list. Put specific unique/set/other-item recipes above broader recipes such as all Uniques, all Sets or an item category. For every staged item, the runtime checks from top to bottom and uses the **first enabled matching recipe**. A broad recipe placed first will take priority over a specific recipe below it. An unmatched item stays unchanged.

Use **Specific unique / set items…** for exact named inputs. Same-base items are distinguished by identity; same-name variants such as Rainbow Facets can be selected individually. Base-item codes, inherited item categories and quality checkboxes provide general filters. Leaving the general filters empty means any non-quest item, subject to any named selection. Clear the named selection to turn a copied specific recipe into a general one.

Each recipe chooses its rewards in one of three ways: **Each reward separately** checks every reward's chance; **Choose by weight** draws rewards for the chosen number of draws; **Choose from reward groups** uses nested weighted choices and amount chances. These are reward options within the same recipe list. The grouped rewards are visible and editable inline. A larger weight makes a choice more common among its siblings. Amount chances `70, 25, 5` mean relative chances for one, two or three rewards.

The recipe's Failure % is checked once before its rewards. A failed salvage consumes the input and its socket contents without rewards. A 100% reward chance still applies after that failure check. Choose exact Unique/Set rewards with the named-item picker rather than entering record numbers. Table keys, base codes and variant bindings are checked against the selected mod before saving and again by the runtime. Crafted rewards require fixed crafting properties and are not supported as arbitrary direct outputs.

The following authoring example gives one specific unique a rune, then handles normal caps below it. General Unique/Set recipes can follow both. Creator's list order is the file's order:

```toml
[scrap]
enabled = true

[[scrap.rules]]
id = "The Hand of Broc into a rune"
uniques = ["The Hand of Broc"]
qualities = [7]
output_mode = "independent"

[[scrap.rules.outputs]]
code = "r01"
quality = 2
chance_percent = 100

[[scrap.rules]]
id = "Normal caps into a low rune"
codes = ["cap"]
qualities = [2]
failure_chance_percent = 0
output_mode = "independent"

[[scrap.rules.outputs]]
code = "r01"
quality = 2
quantity_min = 1
quantity_max = 1
chance_percent = 100
item_level = 1
```

Older files with a separate `scrap.lottery` section still load. Creator presents those rewards as the last ordinary recipe, with the same failure chance and probabilities. Explicitly saving from Creator writes the unified recipe form; simply opening a file does not change it. New grouped recipes use `output_mode = "grouped"` and nested `rewards`. Optional `uniques`/`sets` keys select named inputs; Creator includes `unique_records`/`set_records` when an exact same-name variant is selected. Runtime compiled indices are resolved from the active mod's tables rather than trusting a stored physical position.

Stage items on the in-game Salvage page, then use Salvage or Salvage All. Staging does not destroy an item. Quest/protected items remain unchanged. Collect rewards before repeating when the page cannot accommodate more. Technical placement failure preserves the input; prepared rolls are retained for the session so reopening a panel cannot repeatedly reroll an input for free. A successful exchange consumes the real input, including its socket contents. Back up saves before applying new recipes to valuable items.

## 7. Market behavior

### Buying, searching and prices

Search matches names, base types, slots, qualities, sockets, ethereal/runeword and indexed item descriptors. The dropdown includes qualities, Runeword, Runes and Miscellaneous; Miscellaneous includes items that are not equipment. Jewel artwork uses the native graphic retained for purchase. Perfect rolls are labeled in the description. Ctrl displays supported roll ranges; ordinary damage shows the item's actual damage.

Offers can contain packs of eligible currencies/materials. Payment is for the entire listing. Transactions check capacity and exact currency quantities. Check the full payment field for long mixed-currency prices.

Values use configured Ist equivalents. Generated asks use pricing bands, actual roll quality and seller variation, then choose payable denominations. Compact payments are preferred; occasional bulk low-rune asks can still occur. These are models, not a live web feed. The database is not periodically downloaded.

Finished runewords use enabled recipes and eligible bases from active mod tables. Common bases are favored, but other legal bases can occur. Exact base, sockets, component order and native finished result are checked. Offers reconstruct from retained seeds and pass validation again before payment. Unsupported results are excluded rather than sold as blank bases.

### Refresh and offline progression

| Setting | Default | Meaning |
|---|---:|---|
| `listings` | 40 | Target generated offer count |
| `refresh_seconds` | 600 | Rotation check interval |
| `minimum_lifetime_seconds` | 1800 | Minimum generated-offer lifetime |
| `maximum_lifetime_seconds` | 5400 | Maximum generated-offer lifetime |
| `sale_lifetime_seconds` | 86400 | Player listing lifetime |

Stock persists between games. Refresh advances simulated trades/expiry and fills vacancies; changing pages or reopening does not reroll all stock. Timers use persisted wall-clock timestamps. No background process runs while closed: on the next Market update elapsed time is processed, so a player listing may be recognized as sold after an offline interval. It does not sell through any real player network.

### Selling, notices and collection

Sell reads identified eligible inventory. Where the catalog has a reliable match and automatic quoting enabled, it suggests a value. Named identity, base, quality, sockets, ethereal state and supported roll criteria contribute. Some models explicitly disable automatic quotes, and not every combination has a supported quote. An empty recommendation does not mean zero value; eligible items can use a manually entered asking price.

Enter an exact payment such as `2 Ist + 1 Mal`. Listing moves the original into saved escrow, leaving it unavailable for ordinary inventory use. My Listings shows active, sold and expired states. Sold has a green border; expired has a red border. Chat sale notices appear when sales are recognized during play or when elapsed offline time is processed. Open My Listings to collect payment or cancel/return the original item. Payment is not automatically placed in inventory when a simulated sale occurs.

Sale chance depends on the model and asking price; listing does not guarantee a sale. Exact identities and transactions are persisted to prevent repeat payment or returning a different item. Keep ledger, character and shared-stash saves together when restoring backups. Do not delete the ledger to refresh stock or manually copy escrow out of another plugin's storage.

### Excluded items

Eligibility excludes unsafe quest rewards/items, ears, dyes, collectibles/statues, unused/internal rows and unidentified magical equipment. Sunder charms cannot be bought or sold. Annihilus and Hellfire Torch cannot be generated or bought, but identified player-owned ones may be sold. Legitimate quest-flagged trade materials such as keys, organs, essences and tokens have explicit handling. Runtime checks remain authoritative even if a catalog incorrectly marks an entry offerable.

## 8. Pricing database and custom catalogs

`balance/pricing.sqlite` is an MIT-licensed MadMike dataset containing base-game-only researched/model pricing records. Its `items` table uses dataset `baseline`; `record_json` retains pricing bands, confidence and factual source evidence. Provenance is in `provenance`. See `balance/README.md` for scope.

The normal source build uses reviewed `resources/market-catalog.toml` and `presets/base.curator`; compiling does not require game files. To regenerate against separately extracted tables:

```text
python tools/build_market_catalog.py --database balance/pricing.sqlite --dataset baseline --package <folder-containing-data> --output market-catalog.toml
python tools/audit_market_generation.py --package <folder-containing-data> --catalog market-catalog.toml --report generation-audit.json
```

The compiler resolves compiled record positions/affix offsets, uses current names/art/types, checks affix levels/groups/class restrictions, sockets, ethereal eligibility and named identity, and excludes unsupported offers. Runtime independently verifies native results.

For custom items, add reviewed pricing records to a separate database/catalog, compile against the intended mod's full tables, inspect the legality report, then import TOML through Creator's Market tab and export a custom `.curator`. Sharing an item code does not establish that a mod's changed unique/affix record has the vanilla valuation. Do not apply a catalog from another mod with different table order or suffix counts. The plugin does not automatically infer fair prices for every new item.

Use the generated catalog as the exact authoring reference. It contains version, suffix count, currencies and item entries. Entries define identity/code/kind/quality, generation constraints, `offerable`, `automatic_quote`, price bands and supported stat criteria. Market settings are separate from that item catalog. Exporting TOML does not replace the active file until imported and saved.

## 9. Backups and troubleshooting

- **Missing NPC/services:** inspect the loader log for missing data/services or native-contract errors. Check the selected mod, data installation and included sections.
- **Empty Market:** remove search/dropdown restrictions, then check catalog/table/recipe compatibility. Never clear player ledgers to solve generation errors.
- **Creator cannot save:** close game/loader, reopen a concurrently changed file, and check its catalog/password. Saves compare original bytes to prevent stale overwrites.
- **Cannot buy/collect/return:** check payment and inventory space. If exact escrow cannot be found, retain ledger and saves for investigation. Do not create a replacement item or manually collect payment.
- **Other inventory-page plugins:** each must restrict ownership/cleanup to its own page or hosted area. Combining Market with Grail On requires [MadMike's Grail On fork 1.0.1 or newer](https://github.com/MadMike616/D2R-Tools/tree/main/plugins/grail-on); older builds can interfere with escrow. Market works without Grail On. See hook inventory for shared channels.
- **Rollback:** close game/loader and restore matching backed-up data, `.curator`, Market state and saves. Removing this plugin does not return escrow or convert save formats. Collect/cancel listings and empty Salvage first when possible. Preserve other plugins' files/settings.

Support reports should include plugin version, loader/game build, relevant errors, included services and reproducible steps. Keep private saves and local unlock keys out of public issues.

# The Curator: installation and mod-author guide

## 1. Services and intended use

The Curator is an independent NPC beside each town stash. Its `.curator` file selects Shop, Salvage and Market separately. Disabling Shop removes the Trade option and its stock tabs; disabling Salvage or Market removes that service. The NPC uses an isolated Dark Wanderer appearance whose own ambient music and vocal events are removed.

**Trade is primarily a place for a mod author to sell mod-specific items without adding them to another NPC's stock.** It uses the game's native gold purchase transaction. Market is a separate barter economy using configured currencies. Salvage converts real items into configured rewards. Supported play is offline expansion play, including the supported expansion banks exposed by the loader. This is not a network trading service.

## 2. Install into a mod

### Requirements and backup

Use the complete Windows x64 runtime ZIP and a loader providing SDK 0.5.0 / ABI 5 services. The currently audited native build is D2R 3.4.95032 / D2RLoader 1.4.1. Required bytes, row sizes, revisions, pointers and service fields are checked; a different executable may fail those checks.

**If you use Market and Grail On together, install [MadMike's Grail On fork, version 1.0.1 or newer](https://github.com/MadMike616/D2R-Tools/tree/main/plugins/grail-on).** That fork verifies ownership before Grail cleanup or item transfers, preserving Market stock and escrow on their separate pages. Older builds can mistake another plugin's items for Grail items. Replace your existing Grail On DLL while the game and loader are closed; keep only one active copy and follow the fork's installation/build instructions. Market itself does not require Grail On.

Close the game and D2RLoader. Back up the mod, character saves and shared stash before changing its save format or adding inventory-page plugins. Enable D2RLoader's **extended save format** in this mod's loader configuration before using saved Salvage or Market escrow. This is a loader setting, not a `.curator` option. Removing this DLL does not convert an extended character save back to vanilla format. Use matching save backups when reverting.

Extract the runtime ZIP into `mods/<YourMod>/`, preserving its paths:

| Location relative to mod root | Purpose |
|---|---|
| `d2rloader/plugins/d2rl-town-vendor.dll` | Release plugin |
| `d2rloader/plugins/madmike-town-vendor/` | Guide, notices and examples |
| `d2rloader/tools/town-vendor/Merchant Creator.exe` | Creator and data installer; keep its sibling `_internal` folder |
| `d2rloader/config/madmike-town-vendor.toml` | Loader metadata and legacy settings; generated when needed |
| `d2rloader/config/custom-town-merchant-salvager/shop-and-salvage.curator` | The single active service-definition file |
| `d2rloader/config/custom-town-merchant-salvager/market-state/` | Runtime ledgers, transactions and sale notices; preserve with saves |

Do not install both an older prototype DLL and `d2rl-town-vendor.dll`; they use the same plugin ID. Back up and remove only the older copy of this plugin.

### Extract base inputs

Use **Ladik's Casc Viewer** to extract these paths from your legally installed game into a base-file folder. Keep `data/...` relative paths intact. Recommended folder: `mods/<YourMod>/d2rloader/plugins/basefiles-and-backups/basefiles/`.

- `data/global/excel/monstats.txt`, `monstats2.txt`, `npc.txt`, `monpreset.txt`, `objpreset.txt`.
- `data/hd/character/monsters.json` and `data/local/lng/strings/*.json`.
- Nine town presets under `data/global/tiles/`: `act1/town/{townn1,towne1,towns1,townw1}.ds1`, `act2/town/{lutn,lutw}.ds1`, `act3/docktown/docktown3.ds1`, `act4/fort/fortress.ds1` and `expansion/town/townwest.ds1`.

Existing loose mod files take priority over extracted originals. Keep the mod's item tables and localization available for Creator/runtime validation. Creator reads `weapons.txt`, `armor.txt`, `misc.txt`, `itemtypes.txt` and localized names. Market additionally reads active affix, property, stat, unique/set, runeword, quality and item-art definitions. Extract those if your loose-file mod otherwise relies on packed base data. Game table files are not redistributed in the source ZIP.

### Review and apply the merge

From a PowerShell window at the mod root, use the included Creator's installer mode. Replace these paths:

```powershell
& '.\d2rloader\tools\town-vendor\Merchant Creator.exe' --install-data --mod 'D:\Games\D2R\mods\Example' --base 'D:\Games\D2R\mods\Example\d2rloader\plugins\basefiles-and-backups\basefiles' --report '.\curator-install-plan.json'
```

This writes a reviewable report without applying the plan. Run again with **`--apply`** to install. The frozen Windows application may return control before its report is written; wait for the report and check for an `error` field. Source users run `python tools/install_data.py` with the same arguments.

The installer appends five owned NPC identities and pricing rows, adds an owned graphics row and HD aliases, inserts only owned strings in all 13 supported languages, and places a reserved marker beside each stash. It preserves row order, maps TSV columns by exact name and rejects conflicting markers/identities. It disables combined town caches where needed. Only reviewed version-18, tag-free DS1 files are supported; modified towns with an occupied target location need manual placement work.

Writes occur with the game/loader closed and the shared mod installer lock held. Replaced files are backed up under `d2rloader/plugins/basefiles-and-backups/backups/madmike-town-vendor/`. Failure rolls completed writes back. The `madmike-town-vendor-install.toml` completion token is written after the data plan succeeds; completed installations are skipped on subsequent runs. The token is not shipped in release defaults. To deliberately redo installation, back up the existing installation and remove only that owned token while the loader is closed, then review the plan again. Customized appearance collisions are refused.

An existing active `.curator` is preserved. A new install receives the supplied example, unless `--recipe <path>` selects another validated file. The installer does not change save-format settings or characters.

### Verify in game

Launch through D2RLoader yourself. Check the Curator beside each town stash, enabled menus, input and ordinary NPC behavior. Before using valuable items, test a disposable Salvage input and a low-value Market listing, then Save and Exit and reload. Confirm escrow stays out of normal inventory, cancellation returns its original item, and collecting a sold listing adds payment once. Check Ctrl roll ranges against normal tooltips.

## 3. The premade example

`base.curator` omits `town-vendor` and `stock` completely. Shop is off, Salvage and Market are on. No Trade tabs are created.

Its Market catalog contains **9,010 templates and 43 payment currencies** compiled against extracted base-game Reign of the Warlock 3.4 tables. The source database `balance/pricing.sqlite` contains the same researched economy restricted to base-game item codes and vanilla named-item records. Custom mod names, custom codes and mod-specific named valuations are excluded. Entries unsafe to generate remain ineligible for NPC offers even where a valuation is retained.

The Salvage example follows MadMike's lottery structure. The lottery fallback accepts non-quest Unique/Set inputs after any matching ordered rules. It has 30% failure, with the remaining chance divided equally between rune and custom-reward modes. Rune mode selects one to three rewards using count weights 70/25/5. Custom-reward mode selects one to ten using weights 50/25/10/5/3/2/2/1/1/1. Hierarchical pools weight gems, jewels, jewelry, named equipment and materials; low rune grades are more common. The recipe viewer calculates exact odds from the file. `salvage-example.toml` is its editable source. Mod-only reward codes from the original mod are omitted from this public example.

Loading an example changes the Creator draft. It does not apply until saved. Preserve your custom file before replacing its selected sections.

## 4. Creating a custom `.curator`

Launch Merchant Creator and select the mod root. It reads the mod's actual item catalog and active file. Choose **Include Shop / Salvage / Market** independently, edit the relevant pages, then **Save changes** for that mod or **Export** a separate `.curator` for distribution. Use Load preset to start from an example. Saving while the game/loader is running is refused.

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

Saves preserve unrelated TOML sections and the user's `[iht] exclude` choice. The IHT mirror is synchronized, or removed if exclusion is enabled. IHT metadata is not the plugin's enable switch. Never distribute runtime ledgers, local keys, user saves or installation-complete tokens as defaults.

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

## 6. Salvage rules and lotteries

Stage items on the Salvage page through supported native inventory interactions, then use Salvage or Salvage All. Staging does not destroy an item. Quest/protected or unmatched inputs remain unchanged. The first matching ordered rule is used; reorder deliberately.

Filters accept codes, inherited item types and qualities. Empty filters are broad. An output specifies code, quality, count bounds and optional item level. Independent mode checks each output's chance separately; weighted mode chooses rewards by relative weights for the selected number of rolls. Rule failure chance is evaluated before reward selection: a configured failed roll consumes the input without rewards. Crafted rewards need fixed recipe properties and are not supported as arbitrary direct outputs.

```toml
[scrap]
enabled = true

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

Use the supplied lottery for hierarchical randomized rewards. The lottery editor exposes modes, pools, groups, prizes, count weights and failure chance. Weights are relative within their parent, not all percentages of the entire operation. The viewer reports per-draw and per-input probabilities, accounting for failure and multiple draws. Unique/set rewards use the actual table key and compiled record ID. A mod that reorders named tables needs regenerated IDs/catalogs.

Collect rewards before repeating when the page cannot accommodate more. Technical placement failure preserves the input; prepared rolls are retained for the session so reopening a panel cannot repeatedly reroll an input for free. A successful exchange consumes the real input, including its socket contents according to the exchange policy. Back up saves before applying new recipes to valuable items.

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

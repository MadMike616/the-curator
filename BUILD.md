# Build and package

## Requirements

Windows x64; Visual Studio C++ x64 tools including MASM, Windows SDK and resource compiler; CMake 3.29+; Ninja; PowerShell; Python 3.11+ with Tk. Release qualification uses MSVC 19.51.36260.0, CMake 4.3.1-msvc1, Ninja 1.13.2 and CPython 3.13.14. Use the x64 Visual Studio Developer Command Prompt and Ninja. Build/generated files stay outside this source folder.

The official PluginSDK **0.5.0 / ABI 5** headers are vendored under `third_party/PluginSDK`. `PIN.json` records exact input hashes and upstream origin; configuration verifies them. No Git metadata or external SDK checkout is required. toml++ 3.4.0 and nlohmann JSON 3.12.0 are supplied with MIT notices; CMake verifies the JSON header hash. Creator/asset dependencies are pinned in `requirements-build.txt`: Pillow 12.2.0 and PyInstaller 6.19.0. A networked dependency restore uses:

```powershell
python -m pip install -r requirements-build.txt
```

## Release workflow

From an x64 Developer Command Prompt, inside this source folder:

```text
cmake --preset windows-x64-release
cmake --build --preset windows-x64-release
ctest --preset windows-x64-release
cpack --preset windows-x64-release
```

The DLL embeds first-run setup, appearance, localization and the default recipe. The standard runtime is complete without Creator, Python, PowerShell or a setup helper. PowerShell/Python in this document are build prerequisites only. To additionally build the optional mod-authoring tool:

```text
python tools/build_creator.py ../build/curator-creator
cmake --preset windows-x64-release -DTOWN_VENDOR_CREATOR_DIST="../build/curator-creator/dist/Merchant Creator"
cpack --preset windows-x64-release
```

Use an absolute `TOWN_VENDOR_CREATOR_DIST` path if your shell resolves the relative example differently. CPack must receive the complete frozen folder, including `_internal`, and produces a separate `-creator-windows-x64.zip`. Creator uses Windows bcrypt/DPAPI/cabinet APIs; its encryption tests run on Windows. Build definitions, not wrappers, are authoritative. `build-release.cmd` and `test.cmd` only invoke CMake and are source-only conveniences.

The native project declares C++, RC and ASM_MASM. CMake generates version metadata from `VERSION`, gold/amethyst cursor sprites, Salvage background/layouts and the Market panel. Editable artwork, prompts, model definitions and generators are included. Reviewed generated `resources/market-catalog.toml`, `presets/base.curator` and `presets/salvage-example.toml` are normal build inputs: no private game dump is needed to compile.

## Tests and external inputs

The standard CTest suite runs native service/transaction/UI doubles and portable Python checks using shipped fixtures. It does not launch a game. Native setup tests exercise preserving merges, stale edits, path confinement, token-last completion, rollback and retry; recipe tests cover first-match precedence, exact unique/set identity, same-name variants, named output index translation and grouped 64-bit weights. The editor tests verify visible legacy rewards, unchanged odds, reordering and file roundtrips. `tests/test_runeword_bases.py` independently checks inheritance, socket thresholds and table parsing. `python tests/creator_smoke.py --mod <mod> --report <json>` performs a read-only UI/roundtrip/appearance-plan check against a prepared mod; it never commits the plan.

Additional historical native and editor regression suites accept a separately supplied fixture package or explicit `--mod`/`--output` paths. Those table-specific tests require matching extracted game/mod definitions and synthetic test-save locations. They are optional, are not evidence of compatibility with an arbitrary mod, and are not implicit clean-build prerequisites. Private character saves and executable captures are not distributed. Native expected-byte regeneration (`tools/generate_profile.py`) deliberately requires the separately retained audited capture digest; generated profile headers are supplied for normal builds.

To audit the shipped economy against your extracted base data:

```text
python tools/build_market_catalog.py --database balance/pricing.sqlite --dataset baseline --package <folder-containing-data> --output <catalog.toml>
python tools/audit_market_generation.py --package <folder-containing-data> --catalog <catalog.toml> --report <audit.json>
```

To remake the binary example from reviewed authoring inputs:

```text
python tools/build_presets.py --salvage presets/salvage-example.toml --market resources/market-catalog.toml --output <base.curator>
```

## Publication verification

Commit the final source and tag `v<version>` using the value in `VERSION`. CPack's Source component creates the complete `madmike-town-vendor-<version>-source/` export; extract the actual ZIP into a fresh folder and repeat the documented Release build/tests/package steps there. Publish the runtime from that clean build, its source ZIP, optional Creator ZIP, `release-manifest.json` and `SHA256SUMS.txt`. Do not distribute object/PDB/import-library files, caches, personal configs, Market ledgers or installation tokens. Verify x64/Release, loader ABI resource, exports, MadMike author, FileVersion/ProductVersion and package hashes. Clean-build success is not a claim of byte-for-byte reproducibility.

User-run testing through D2RLoader remains necessary for native gameplay, UI placement, purchase/return/collection, save/reload and plugin interactions. Record exact qualification and limits in the manifest.

The standard suite covers setup preservation/rollback, exact item identities and native page/input routes, atomic transactions and recovery, legal jewel affixes and captured charged-skill modifiers, stock/purchase pricing, Main/Alternate switching, refresh restoration and Curator sale refusal. Market cases include same-item payment restrictions, mixed forty-item pack replay/failure, quantity/durability refill verification, Superior Perfect Rolls, gem/Rare scheduling, newest-first pagination and basic-shop recommendation eligibility. Activity tests cover saved-search baselines/accepted alerts, bounded History artwork and settlement-only Sold receipts.

Compaction tests preserve active/unpaid/returnable/unresolved/foreign-owner records, shared pending inputs/outputs and runeword components; reject failed/partial cleanup and repeat 600 forty-offer retirements without payment loss or unbounded growth. Full protected-state capacity remains readable while refill stops. Comparison tests cover current equipment identities/slots, actual compiled native layout/newline behavior, measured native widths/heights, both screenshot shapes, independent main anchoring, right-side/stacked equipment, subpixel outline coverage, Ctrl/Shift interaction and failure/release/closure restoration.

Optional read-only active-mod audits use the mod's own package and recipe:

```text
native_doubles.exe --jewel-pool <mod-data-package> <active.curator>
native_doubles.exe --basic-shop-prices <mod-data-package> <active.curator>
native_doubles.exe --compaction-audit <mod-data-package> <active.curator> <ledger.market> <report.json>
```

The compaction audit simulates removal under an explicit future runtime stock-absence assumption; it never authorizes or performs live cleanup. User-run testing remains required for unsupported mods/builds, all slot/weapon-set combinations and native interactions. The final testing build's comparison appearance was user-confirmed. Long background stability is not certified: an earlier engine entity-pool crash did not prove a plugin cause, and removing repeated unchanged-offer native construction is not claimed as a confirmed crash fix.

Single-endpoint damage regressions reproduce a fixed minimum with ranged maximum and the opposite case, require a matching localized exact header, preserve blue modifier lines and already exact damage, and exercise the real Buy-row renderer through Ctrl off/on/off with exact-preview cache reuse. The user confirmed the affected weapon hover/Ctrl fix in the final testing build; the display correction never chooses a range boundary or changes the item roll.

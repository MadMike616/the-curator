# Changelog

## 1.1.0 — 2026-12-17

- Automatic setup inside the DLL, with preserving data merges, backups and retry after failure. Compiled-only custom tables require their matching TXT sources. Required PowerShell installation and external installer mode removed; Creator is an optional separate authoring download.
- One Salvage recipe list, checked from top to bottom. Existing grouped rewards appear directly in the tab and retain their odds; they can be moved or copied alongside any other recipe.
- Specific unique/set inputs and rewards, including individual same-name variants, with identity validation against the mod's tables. Broader recipes handle items not matched above them.
- Separate step-by-step installation guides for players and mod creators, including the automatically created default `.curator`, its recipes/pricing, and packaging a fully prepared mod.
- Clear cached Market row colors immediately on opening, before the first offers are generated, to prevent a brief red flash.

## 1.0.0 — 2026-12-17

Initial public source and release candidate.

- Curator NPC beside the stash in each town, with independently selectable Trade, Salvage and Market services.
- Custom native shop stock and category names for mod authors; normal gold purchase handling.
- Saved Salvage inventory, ordered recipes and weighted lotteries with editable odds and rewards.
- Persistent Market with item-type search, quality/category dropdown, native tooltips and roll ranges, finished runewords and multi-item currency packs.
- Player listings with saved escrow, offline sale progression, chat sale notices, payment collection, returns and sold/expired border colors.
- Item eligibility and native generation checks, exact seed reconstruction, matching jewel artwork and perfect-roll labels.
- Creator for `.curator` files, optional password protection, preserving backups, and a data merge installer.
- Premade example with no Shop section, base-game-only pricing and an example Salvage lottery. Detailed installation and custom-file guide included.

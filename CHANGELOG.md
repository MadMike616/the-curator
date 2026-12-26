# Changelog

## 1.2.1 — 2026-12-26

- Correct damage headers with a roll range on only the minimum or maximum endpoint, such as a fixed minimum followed by a variable maximum. Without Ctrl, use the native exact-value preview; Ctrl continues to show roll ranges. Keep ordinary minimum-to-maximum damage and modifier text intact.
- Preserve existing item identities, stock, prices, settings, Market records and native interception sites.

## 1.2.0 — 2026-12-25

- Add Saved Searches with per-character persistence and chat alerts for newly available matching offers. Existing stock establishes a baseline; accepted alerts survive restarts.
- Add bounded History with quality colors, item artwork and retained jewel variants. Record a Sold receipt only after payment collection or verified committed recovery, and consolidate older duplicate/premature receipt pairs without changing payments.
- Improve Market tab sizing, selected-row contrast, native input fields, footer hover help, payment labels and action-button placement. Report specific missing-payment, expired-offer, changed-item and delivery/recovery errors.
- Hold Shift over an equippable Market item for current equipment comparisons on its right, including both rings and appropriate off-hand/two-hand/dual-wield slots. Use native-font fitted translucent descriptions, equipped footers and visible thin gray borders. Keep the hovered description independently anchored and fit equipment within the viewport.
- Show native durability and stackable-weapon quantity in their proper tooltip positions. Fully repair generated Buy equipment and fill throwing weapons before preview/delivery while preserving native maximum durability, ethereal rounding and modified stack capacity.
- Correct Perfect Rolls qualification for Superior durability bonuses. Render captured native modifier layers and charged rolls instead of preview-example extras, and enforce the four-affix limit for Rare jewels.
- Generate atomic Random Jewels packs with independently rolled legal Magic/Rare members; persist each exact template and native identity. Their hover shows only the pack label, including with Ctrl. Preserve old invalid templates as non-offerable recovery identities.
- Avoid circular generated asking prices: use other items for the main payment, allowing a matching item only as one small top-up. Requalify affected unpaid generated offers while preserving player-entered asks, escrow and payments awaiting collection.
- Favor 20/30/40 gem packs about 70% of the time and, independently, Perfect grade about 70% of the time. Increase Rare-single frequency and retain its reserved stock slot. Display newest Buy offers first.
- Leave rune recommendations blank for plain normal low-level shop equipment. Keep useful socketed/ethereal/high-quality base recommendations and manual asking prices; stop pending inflated simulated sales of basic shop goods while preserving settled payments.
- Compact obsolete Market records only after safe recovery and verified temporary-stock cleanup. Preserve active listings, uncollected payments, returnable originals, shared/ambiguous journals and unverified other-character records. Retain the latest 200 History receipts, prune stale search references and reserve transaction capacity.
- Reuse bounded immutable visible-offer previews rather than recreating unchanged native items on every poll. Retain old experimental request journals for safe recovery; requests are no longer generated or exposed in the Market UI.
- Support optional Main/Alternate shop inventories with a dedicated switch and optional fixed Alternate gold price. Preserve native Main/other-vendor/sell/repair pricing, keep refresh hitboxes separate, and restore other merchants' refresh controls after leaving Curator.
- Refuse Curator Ctrl-selling and vendor-grid sale drops before native sale processing; other vendors retain ordinary sales.
- Add the optional Transmog dialog entry when a compatible enabled provider is present. Use its existing panel service; Transmog is not required.
- Preserve existing recipes/settings during installation. New Market policies and retained activity fields update during normal runtime use; back up the matching Market state and character saves before downgrading.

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

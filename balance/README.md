# Base-game pricing database

`pricing.sqlite` is MadMike's MIT-licensed researched/model economy, filtered for the shipped base-game example. The `baseline` dataset contains 9,037 records. Compilation produces 9,010 templates and 43 payment currencies; unsupported/disabled records can be omitted. This is a static estimate dataset, not a live feed.

Named Unique, Set and runeword records use the original vanilla dataset. Generic bases, legal affix templates and commodity records use the same pricing research only where codes and affixes exist in extracted base-game Reign of the Warlock 3.4 tables. Custom mod codes and mod-specific named records are excluded. The database `provenance` table records source-dataset digest, author, license and scope. Individual JSON records retain confidence, modeled bands and source evidence where available. A model band is not an observed sale.

Read `items` by `(dataset, entity_id)`. `record_json` is the compiler input. `category`, `name`, `base_code`, `native_id`, `pricing_basis` and `confidence` provide a browsing index. Do not equate SQLite native IDs with compiled game row positions: the compiler resolves those from the supplied tables and preserves blank/Expansion record semantics.

Regenerate with `tools/build_market_catalog.py --database balance/pricing.sqlite --dataset baseline --package <folder-containing-data> --output <catalog.toml>`, then run `tools/audit_market_generation.py` against the same tables. Game files are external inputs, never part of this source distribution. Import the reviewed catalog in Creator to build a new `.curator`.

The checked generation audit covers base identity, named mapping, affix counts/groups/levels/classes/types, ethereal eligibility and socket capacity. Completed runewords have a separate active recipe/base/component validator and remain disabled in the raw catalog until runtime qualifies them. NPC offers additionally pass native creation and exact-result checks. Price criteria cover supported rolls, not every implicit property or staffmod. A custom mod requires its own compatible data and valuation review.

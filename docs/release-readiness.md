# Save patcher 1.2.3 release review

## Upgrading to Polished Crystal 3.3.0

Save upstairs in a Pokémon Center using your previous released ROM and keep a backup of the original battery save. Both the [web patcher](https://fellowship-of-the-roms.github.io/polished-save-patcher/) and the CLI default to v11. Load the converted file in 3.3.0 and go downstairs before interacting with anything.

**Early testers should patch their original pre-3.3.0 save again.** Some development builds changed map IDs while keeping save version 11. A v11 file cannot be converted again. If an earlier migration lost data such as a Portrait Mail species or Gym reward, start with the earliest affected original. Progress made after that save cannot be merged into the result.

## Release check against master

The [27 commits after the previous review](https://github.com/Rangi42/polishedcrystal/compare/1158aa4d9fd4d8b54e83fdc76a5ad7ccc5b9d082...7598938197aaf87d917ea72eca1d1f25265ac6f5) changed 142 files. They included 17 merged PRs and 10 direct commits. None of the PRs carried `version/minor`. The v10 → v11 migration still covers the saved data at [`7598938197`](https://github.com/Rangi42/polishedcrystal/tree/7598938197aaf87d917ea72eca1d1f25265ac6f5).

| Area | Release finding |
| --- | --- |
| [Portrait Mail](https://github.com/Rangi42/polishedcrystal/pull/1738) | New letters store the form and extended species bit in byte 42 (zero-based), previously padding. Each record still occupies 47 bytes. Older letters have no recorded form, so the ROM uses the ordinary species for the stored low byte. The current holder cannot establish the original portrait. |
| [Connected maps](https://github.com/Rangi42/polishedcrystal/pull/1760), palettes and [Dojo rematches](https://github.com/Rangi42/polishedcrystal/pull/1759) | Neighboring objects share existing flags. The new matching routine runs on map connections. Continue still rebuilds the map and NPCs. Palette changes leave saved sprite IDs intact. The Dojo reads sprites selected on entry. No event, scene, map or warp renumbering was introduced. |
| [Battle Tower and Factory](https://github.com/Rangi42/polishedcrystal/pull/1742) | Both records keep their two-byte format. The ROM fixes how it compares and writes them. Older overwritten streaks cannot be reconstructed reliably, so the patcher preserves the stored values. |
| [Fossil revival](https://github.com/Rangi42/polishedcrystal/pull/1739) | The scientist now takes a fossil only after delivery. The [recovery rule](v3.3.0-save-audit.md#fossil-recovery) still applies to losses on earlier ROMs. |
| Other changes | Battle, AI, encounters, link checks, field moves, graphics, text and audio changes leave stored item, move, ability, option and progress encodings intact. The Leppa Berry fix preserves the existing packed PP Up bits. |

## Earlier review through `1158aa4d9f`

The [v3.2.3 to master comparison](https://github.com/Rangi42/polishedcrystal/compare/3fa43192379df5c3e7b09a08e4d5d79af4f02f42...1158aa4d9fd4d8b54e83fdc76a5ad7ccc5b9d082) spans **1,133 commits** and **3,532 files** in the endpoint diff. The history inventory includes 3,623 distinct paths, including names that disappeared. Matching GitHub merge commit IDs against that history gave 19 PRs with `version/minor`, 96 without it, and 1,018 commits without a matched PR merge ID. All three groups entered the review. Labels alone would have missed changes.

The [last 34 commits](https://github.com/Rangi42/polishedcrystal/compare/63c0913792638167fcb4984a5d2c42b81a05718c...1158aa4d9fd4d8b54e83fdc76a5ad7ccc5b9d082) touched 86 files. The seven matching PRs (#1708, #1710, #1712, #1713, #1714, #1719 and #1722) had no minor label. The most important new save changes came from outside those PRs.

| Change | Consequence for a migration |
| --- | --- |
| [Route 2 house palette](https://github.com/Rangi42/polishedcrystal/commit/39575a896b6896e4317045e413540d381a3803e8) | Despite the title, eight map IDs changed since the previous pin. Route 2 North is now 42:1, Route 3 is 14:1 and Pewter City is 14:3. Rebuilt the mapping from v3.2.3, including the Center return, roamers, respawn and swarm references. |
| [Grotto item initialization](https://github.com/Rangi42/polishedcrystal/commit/38cb76a263d7d5ca490c92703f6a10670de989dc) | A stale high byte could survive in existing visible or hidden items. Normalize that byte in all 22 slots while preserving Pokémon data and the low item byte. |
| [Goldenrod Silver Leaf](https://github.com/Rangi42/polishedcrystal/commit/04a28979010c2f4eb66bbe4208a3841579555b44) | Event 2296 is now a pickup. It starts available even when the old unused bits contain garbage. |
| [Safari Zone houses](https://github.com/Rangi42/polishedcrystal/commit/bcb9db6f80e17fd93b1dab2365dadec2a76e99de), [Cynthia’s Journal](https://github.com/Rangi42/polishedcrystal/pull/1719), [Lavender Radio Tower](https://github.com/Rangi42/polishedcrystal/pull/1722) | Checked the map numbers, journal flag and map attributes. The existing saved identities still work. |

The [forced-switch rendering fix](https://github.com/Rangi42/polishedcrystal/pull/1710) is present in this pin. That battle display issue needed a ROM change. The [save-state report](https://github.com/Rangi42/polishedcrystal/issues/1715) concerns emulator state outside the battery-save format. See the [field-by-field migration audit](v3.3.0-save-audit.md) for options, events, story state, map reloads and other conversions.

## Patcher fixes

The three open patcher reports at the start of the review all reproduced. Previous reports on mail, caught flags, Center exits, Navel Rock, the PGO hideout and file extensions also informed the tests.

| Area | Change |
| --- | --- |
| [Recovery copy #47](https://github.com/fellowship-of-the-roms/polished-save-patcher/issues/47) | Finish the primary game data, copy it to the recovery block, then calculate both checksums. The separate option headers remain independent. The shared finalization also covers the one-off repairs. |
| [Classic EVs #48](https://github.com/fellowship-of-the-roms/polished-save-patcher/issues/48) and [backup options #49](https://github.com/fellowship-of-the-roms/polished-save-patcher/issues/49) | v7→8 selects Classic and requests review. v9→10 translates text speed, removes the old No EXP bit and requests review in both headers. Direct v10→11 preserves the supported settings. |
| Historical progress | Correct Gym rewards, the Type Chart, swarm and inventory conversions, Bill’s unclaimed Eevee, three new scenes, journal credits and same-day grotto contents. Preserve the event landmark and translate the discontinued alphabetical Dex setting. |
| Pokémon and mail | Use valid occupied records for catch and form history. Respect the ROM’s PC checksum rule, including padding. Preserve hidden metadata while translating text and the v7 Portrait Mail species byte. Initialize inactive Tower entries within the new record. |
| Locations and sprites | Repair Route 10, Viridian and Shamouti exits. Remap saved trainers, Copycat, impersonators, link avatars and decorations. [Sprite renumbering](https://github.com/Rangi42/polishedcrystal/commit/485754d0dc9d99c4f9f28c685dc20b2e7f2150c8) could leave wrong Fuchsia trainers even after Continue reloaded the map. |
| File handling | Reject invalid targets, inconsistent symbol layouts, interrupted writes and unsafe same-file CLI output. Report write failures. Clear obsolete downloads when switching inputs or targets and ignore late reads from a previous file. |

The four migrations now share checked event ranges, saved-block addressing, record and mail traversal, option and recovery handling, and reusable conversion helpers where the formats agree. Each step retains its own rules for data that changed meaning. The Python checks share save layouts, revision access and map/event parsers. Native and WebAssembly builds use separate object directories.

## ROM follow-ups for maintainers

### ROM release checklist

1. **Warn testers about early v11 builds.** The Route 2 change above changed map IDs without a second version bump. It also moved the first [overcast alias](https://github.com/Rangi42/polishedcrystal/blob/1158aa4d9fd4d8b54e83fdc76a5ad7ccc5b9d082/data/maps/overcast_maps.asm#L10-L12) from 42 to 43, which changes how the [weather lookup](https://github.com/Rangi42/polishedcrystal/blob/1158aa4d9fd4d8b54e83fdc76a5ad7ccc5b9d082/engine/events/overcast.asm#L141-L148) interprets a stored value. The v10 upgrade initializes fresh weather and forces reselection. A previously patched v11 file has no reliable build identifier to distinguish the two meanings. Avoid applying either translation twice.
2. **Align release metadata.** [The Makefile](https://github.com/Rangi42/polishedcrystal/blob/1158aa4d9fd4d8b54e83fdc76a5ad7ccc5b9d082/Makefile#L1-L11) and [CI](https://github.com/Rangi42/polishedcrystal/blob/1158aa4d9fd4d8b54e83fdc76a5ad7ccc5b9d082/.github/workflows/build.yml#L10-L13) still specify 3.2.3. Update both, check the header version (`0x32` currently) against release policy and refresh the release links. [SAVE_VERSION](https://github.com/Rangi42/polishedcrystal/blob/1158aa4d9fd4d8b54e83fdc76a5ad7ccc5b9d082/constants/misc_constants.asm#L19-L20) is already 11. The [map group count](https://github.com/Rangi42/polishedcrystal/blob/1158aa4d9fd4d8b54e83fdc76a5ad7ccc5b9d082/constants/map_constants.asm#L723-L726) assembles to 42. Its comment still says 37.

### ROM issues identified during testing

**Ninth NPC trade overlaps Moomoo’s berry counter.** [Jeeves](https://github.com/Rangi42/polishedcrystal/commit/fd86a90a3445484b068693ec9ca5bf2dfd4aaa98) has [trade index 8](https://github.com/Rangi42/polishedcrystal/blob/1158aa4d9fd4d8b54e83fdc76a5ad7ccc5b9d082/constants/npc_trade_constants.asm#L16-L27). [The flag array](https://github.com/Rangi42/polishedcrystal/blob/1158aa4d9fd4d8b54e83fdc76a5ad7ccc5b9d082/ram/wramx.asm#L1184-L1186) reserves one byte at `$d9e0`, followed by [Moomoo’s counter](https://github.com/Rangi42/polishedcrystal/blob/1158aa4d9fd4d8b54e83fdc76a5ad7ccc5b9d082/maps/Route39Barn.asm#L85-L99) at `$d9e1`. [TradeFlagAction](https://github.com/Rangi42/polishedcrystal/blob/1158aa4d9fd4d8b54e83fdc76a5ad7ccc5b9d082/engine/events/npc_trade.asm#L74-L81) passes that index to [SmallFlagAction](https://github.com/Rangi42/polishedcrystal/blob/1158aa4d9fd4d8b54e83fdc76a5ad7ccc5b9d082/engine/smallflag.asm#L10-L17).

In vibeEmu, start the two bytes at `00 04`. Setting trade 7 gives `80 04`. Checking trade 8 gives false, setting it gives `80 05`, checking gives true and clearing it restores `80 04`. This was a direct routine test. No current map script invokes Jeeves. Before enabling that trade, allocate a separate persistent bit and assert capacity. Growing the array in place would move subsequent saved fields.

**Portrait Mail was fixed upstream.** [Issue #1724](https://github.com/Rangi42/polishedcrystal/issues/1724) showed that changing party selection could change the picture or cause an invalid lookup. [PR #1738](https://github.com/Rangi42/polishedcrystal/pull/1738) makes the reader use the letter itself and bounds-checks the species. An old letter with species byte `$0f` now consistently shows Beedrill even if the original Pokémon was Togekiss.

## Verification for 1.2.3

The assembled Battle Tower sets retain Lightning Rod for Raichu and, in Faithful, Leaf Guard for Meganium. Both abilities moved from the hidden slot to slot 2 in the respective ROM tables. The save stores the set index, so these changes require no additional conversion. Run the binary audit with `--faithful` for Faithful builds.

Both regular and Faithful at `7598938197` retained all 18,399 existing SRAM and saved WRAM symbols compared against the embedded v11 layout. The only new labels in those regions were the form bytes in six party letters and ten mailbox slots, including both copies. In vibeEmu, both builds loaded a newly converted v10 save with valid primary and backup checksums and returned the player to the expected first floor after walking downstairs.

The native suite passed 75 tests and all 12 reference conversions. The WebAssembly checks cover the public v11 default, an already-converted file, historical upgrade choices, all six optional repairs, the testing notice removal and the download lifecycle. Regenerating the map header changed only its source revision. The source audits checked all 25 Pokémon Center returns, 105 scene bindings in 115 maps with scene commands, 432 existing facility sets and 134 trainer indices. All 2,304 stored event bits matched across 14 input patterns at each of the four migration steps.

## Earlier verification for 1.2.2

The [reproducible checks](../README.md#development-and-regression-checks) use the repository’s fixtures, generated boundary cases and the ROM history. Additional local runs used temporary saves and a headless vibeEmu harness. Player files and the emulator harness are excluded from the repository.

| Check | Result |
| --- | --- |
| CLI and web | 12 expected-output comparisons and 68 Python tests passed on Linux and native Windows (UCRT64). The Node suite exercised the optimized WebAssembly build, all six special repairs and the web controls. In an additional matrix of 114 inputs, 279 native and web outputs matched byte for byte and repeated upgrades were rejected. |
| Error paths | The native suite also passed under AddressSanitizer and UndefinedBehaviorSanitizer. A further 256 generated inputs yielded 640 direct versus staged comparisons. Six deliberately inconsistent symbol layouts were rejected. |
| Test controls | The shared CLI runner detected all 16 deliberately damaged outputs across v8–v11, including stale backups with valid checksums. It also detected the original v7→8 recovery bug on a fixture with the previous patcher. |
| Events | All 2,304 stored bits at each of the four steps matched the source-based expectations under 14 patterns, including padding and unassigned slots. The same audit detected an incorrect mapping in the previous patcher. |
| Maps and facilities | Compared 3,021 map declarations across five revisions. Checked 613 maps and 2,089 warps per current ROM variant, 105 scene bindings and scripts in 115 maps. Verified all 432 old facility sets and 134 trainer indices. One Raichu ability differs in the new ROM. |
| vibeEmu movement | 99 saves written through the game across v7–v10. All 690 Center exit checks passed, including normal and forced recovery loads, all later targets and Faithful v11. Another 60 checks covered six Shamouti starting positions. |
| vibeEmu persistence | 96 load, options, in-game save and cold restart checks passed, including a tester’s released save. Bill’s gift and subsequent reload passed in 14 cases. The retired Dex selection passed 28 checks with Unown mode locked and unlocked. |
| vibeEmu graphics | 22 Fuchsia sprite checks passed. All 12 converted Kenya, Bill and Portrait Mail examples rendered like native v11 equivalents. The separate PC portrait issue above also occurs on native v11 data. |

These are targeted tests of saved data and game behavior. Some scenarios use scripted setup or direct routine entry. They do not cover every story branch, a full Factory run, or every third-party emulator and cartridge format. Recheck the final ROM revision if more commits land before release.

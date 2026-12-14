# KH2 field shortcuts

The four shortcuts in this report are KH2's own field commands. Trainer hotkeys use a different system. The native implementation lives in `src/KH2Trainer.Bridge/ShortcutPlanner.inl`.

## Reproduce

From the source root, with Python 3, PowerShell 7 and an unmodified supported Steam installation, run

```powershell
$Game = 'E:\SteamLibrary\steamapps\common\KINGDOM HEARTS -HD 1.5+2.5 ReMIX-'
python -B docs/research/shortcuts-native-20261212/verify.py "$Game"
.\tests\KH2Trainer.Bridge.Tests\run-tests.ps1 -Suite ShortcutPlannerTests,PlayerBridgeTests,TrainerPerformanceTests
```

The optional `--pwsh <executable>` points to PowerShell 7. The verifier checks the original PE by SHA-256, 62 IDA spans and 49 direct calls. It uses the magic planner's reader to compare the original ITEM, MAGC and CMD tables with the supported data and reconstructs 38 native guard hashes and the test fixture. It expects

```text
Verified 62 shortcut spans, 38 native pins, 49 call targets and 30 retail commands.
```

Pass `--candidate <new-directory>` to generate both files in a separate directory for inspection. Existing files are compared by default. The span inventory combines the original 36 shortcut-audit spans with 26 further menu and field-control spans checked in a separate IDA database. All RVAs below are hexadecimal, structure offsets decimal unless prefixed with 0x. The tests operate on synthetic memory. No game session, saves or Twitch redemptions were used for validation.

## Menu and save

* `35C750` asks `34C770` for category 10. `34BC80` selects ITEM types 0 and 18. The first collection uses `3C4720` for stock. `34B9D0` adds previously recorded item IDs from eight WORDs at save offsets 14056 through 14070. `34CAA0` orders the choices with magic first. `35C2A0` selects the matching ID in that list. These are selection rows, separate from the four saved commands.
* `35C6A0` and `359B70` take a six-byte selection row or the remove choice (0). `3C41C0` maps consumables using ITEM +16 and magic using the learned family via `3C5900`. The item IDs 1 through 7 map to 23, 20, 21, 22, 242, 243 and 244 in that order. The alternative command 554 is absent from that mapping. No cross-position uniqueness check occurs on this path. Assigning the same item to several positions shares its stock.
* The menu writes one WORD at `152380() + 0x36F8 + 2*i`, where `304E30(26)` gives the position. `3F2290` and `3F27D0` iterate the four saved WORDs at `9ACFA8` through `9ACFAE` and normalize spell tiers. `3B68B0` resolves a spell through `3C5900`. The bridge waits for normalization if a saved spell disagrees with the verified live rank.
* The range is inside the 0x10FC0-byte normal save/load copy checked in `magic-native-20261212`. Editing the working save buffer survives the game's normal save operation. The trainer does not initiate a save or write a file.

## Field list

`3F29E0`, starting at `3F2F05`, rebuilds list 5 at FIELD_COMMAND +680 unless an alternate list is active at +3032. `3D74C0` decodes status +592. Character +18 is the item slot count. `35B440` and `3F29E0` address separate arrays at +52 and +68, eight WORDs apart. Abilities begin at +84. For the shortcut count only the first array participates. A reserved refill or bag stock cannot supply a missing equipped item. At most eight slots are accepted. Counts 0 through 99 in the seven bag slots are displayed separately. The manual editor offers an item only while at least one copy is equipped. Existing depleted bindings can still be removed or swapped.

For commands outside the item category, including zero, actor +3552 equal to 3 substitutes the appropriate WORD at `5C9678`. The four commands are 698, 701, 704 and 683. Non-items have quantity 1. `3B0F20` and `402130` build four twelve-byte entries at list +20. The count is at +16 and the owner is at +8. Within each entry the command is at +2, quantity at +4, status at +5 and one-based position at +6. Flags and auxiliary data are zero for the 30 verified commands. No command has ID 81 or CMD byte +7 equal to 1, so the alternative binding path does not apply. Status 5 identifies a blank. Depletion gives 6, but group consumables use submenu 11, which can later substitute 1 or 5. `3B21D0` tests status below 4 before further submission checks. A status alone cannot guarantee successful execution.

`3F2470` selects list 5 via `3B1F30`. `3B11E0` reads the four position masks at `5C4EE0`. These are internal masks. No physical controller mapping is inferred.

## Observation and editing contract

| Slot | Encoding, least significant field first |
|---|---|
| 667 | Four saved commands, 10 bits each |
| 668 | Four projected active commands with the Limit Form substitutions, 10 bits each |
| 669 | Seven equipped counts, 4 bits each, then capacity in bits 28–31 |
| 670 | Seven bag counts, 7 bits each |
| 671 | Four observed status bytes, only if list identity, owner, size, commands, quantities and positions agree |
| 673 | A single-use manual ticket, up to 52 bits, only when editing is admitted |

The four basic slots require two matching reads and the validated magic sample from the same publication. The command and item tables are already hashed by the magic planner. A mismatch in the active runtime list suppresses status and the editing ticket. Slot 672 stays unused.

`1572B0` branches to the ordinary field menu only if `3AD540` and `3A0A30` do not redirect or block it. `3ABBB0` checks the party's two target fields per actor, global restrictions, story flags via `39A8A0`, the player's +396 mask 0x4000 and active magic via `3C5BD0`. The trainer additionally requires controllable base Sora, a live actor generation, no summon, no script lock and no temporary shortcut challenge. It conservatively waits for empty party target pointers and an empty active magic list. The game itself can ignore some inactive targets or effects. This may leave editing unavailable for longer, and does not guarantee visibility of every submenu in a story-specific scene.

Command 1673 takes the ticket, an index from 0 to 3, a replacement command (zero removes), and zero for assignment or the one-based second position for swapping. Swapping requires a zero command and distinct positions. Remaining arguments must be zero. After admission the bridge verifies the spell and command tables, current gameplay state, generation, equipment, save selection and live list again. One aligned 64-bit compare-and-exchange commits the four WORDs together without restoring over an intervening edit. No other save field, inventory entry or runtime list is written. Result 42 indicates a stale or malformed request, 43 an ineligible choice and 44 an unconfirmed update. No automatic retry occurs. The next list rebuild remains under the game's control.

The ordinary frame checks only expiry and a few fixed fields while a ticket is live. Table hashing and full validation occur on snapshot publication or an explicit action. `Runtime` only compares the fixed controller and save fields. The test suite checks all 1,024 possible packed commands at all three tiers in both world variants, all Limit Form item masks, every ordered swap, read-only pages, stale state, changes immediately before commit and confirmation loss.

# Magic, MP and individual charge preferences

Steam executable SHA-256 `9002b2de6a1f91a790bd0673de125d1cf833f7942bfec827cdcf6ba64d5849ed`. The bridge observes the spell families and provides one explicit change to the low-MP rule of a learned family. Evidence consists of static IDA analysis, original package data and synthetic memory tests. No live game or Twitch session was used.

## Reproduction

From the source root, use Python 3, PowerShell 7 and OpenKh assemblies in the game's `Modding/openkh` directory. The native harness requires the x64 MSVC toolchain and a Windows SDK.

```powershell
python -B docs/research/magic-native-20261212/verify.py "$Game"
.\tests\KH2Trainer.Bridge.Tests\run-tests.ps1 -Suite MagicPlannerTests,PlayerBridgeTests,TrainerPerformanceTests
```

The Python verifier checks 67 IDA byte ranges against the PE through its section table and validates 18 direct calls. It checks the original item, magic and command tables through the HED/PKG reader, then regenerates the 18 runtime pins and the synthetic fixture for comparison. Add `--candidate <new-directory>` to write the generated files separately. The item lookup pin and the original item fixture are shared with `ability-planner-20261212`. The six save-related observations document persistence. They do not add save callbacks.

## Spell selection

All addresses are hexadecimal RVAs relative to `0x140000000`. Structure offsets below are decimal unless prefixed with `0x`.

* `3C5F10` binds the magic table at `2A23C68`. `3C5DC0` walks six families, finds each first magic row, then obtains its learned stock via `3C4720` from the regular type-18 item. `3C5CE0` uses the same rank and world logic before loading resources. The last applicable row for the learned level is selected. Each retail level has consecutive rows for the default and world 10. Zero stock requires a null active pointer.
* The bridge validates the full retail tables (36 rows in `00battle.bin/magc`, 751 rows in `03system.bin/cmd`, 535 items plus 151 stat rows in `03system.bin/item`). Each pointer at `2A23AC8 + 80 × family` must match the predicted table address. `3C5900` reads its command at +38. `3B68B0` resolves type 2 commands other than the parent through the active family before its second lookup.
* `401D60` case 2 first tests charge state through `3C1D10`. When idle it compares current MP at status +384 against command byte +28. Only a strictly lower value enters the low-MP branch. A positive `3C5940` result then gives status 2, otherwise 5. The map test `3A3AC0` can override the branch with 5. This partial check cannot predict final MP deduction or guarantee an immediately usable action.

| Family | Stock index | Rank 1 / 2 / 3 command | MP field |
| --- | ---: | --- | ---: |
| Fire | 20 | 49 / 119 / 120 | 12 |
| Blizzard | 21 | 51 / 121 / 122 | 15 |
| Thunder | 22 | 50 / 123 / 124 | 18 |
| Cure | 23 | 52 / 125 / 126 | 255 (special) |
| Magnet | 79 | 174 / 175 / 176 | 30 |
| Reflect | 80 | 177 / 178 / 179 | 10 |

## Charge time and persistent rules

`3C20A0` sets both timer fields to the initial duration and current MP to zero. `3C0DE0` changes the remaining field +444, bounded by total duration +448, and finishes the charge when it reaches zero. `3C20E0` computes remaining / duration. `3C1D10` uses positive duration as the charge indicator. `3C2120` stores both after dividing by 60 and truncating to byte seconds. Zero remaining with positive duration can therefore still indicate a charge. An observed countdown alone is insufficient to predict real elapsed time.

`3597E0` toggles the selected item family in the menu. `35C5E0` takes an explicit choice. `3C5C50` looks up the active command and ORs the family bit into the DWORD at `9ACFF4`. `3C5CC0` clears that bit. `3C5940` returns the inverse of the bit, except for cost field 255 where it always returns 2. Thus setting a bit prevents the low-MP exception. The bridge excludes Cure regardless of its saved bit and preserves the other 31 bits on every change.

`152380` returns the save buffer at `9A98B0`. The preference DWORD lies at offset `0x3744`. The call at `2E8BAD` reaches `2ED110`, which copies `0x10FC0` bytes before updating a slot display field and recalculating the checksum. The reverse copy at `2ED0E0` is called from `2E59B1`. The trainer only updates the in-memory preference. Normal game saves include this word, and loading another save replaces it.

## Snapshot and action contract

Two consistent captures must agree with the shared player's MP, remaining timer, form, role, world and room. Raw display can remain available in a menu, as Roxas or during a form. Altered tables, ranked pointers, owners, transitions or invalid MP/time combinations suppress the sample.

| Field | Content |
| --- | --- |
| 662 bits 0–11 | Six two-bit levels, Fire through Reflect in table order |
| 662 bits 12–17 | Low six raw preference bits. A set bit prevents the exception. Ignore Cure |
| 662 bits 18–25 / 26–33 | Current and maximum MP |
| 662 bits 34 / 35–38 / 39 / 40 | Charging, actor form, Roxas and the map restriction |
| 663 / 665 | Total charge duration and remaining time as promoted floats |
| 664 | Optional single-use preference ticket |

Command 1664 accepts that ticket, a family index from 0 to 5 excluding 3, and an explicit allow value 0 or 1. Arguments 3 through 7 must be zero. The bridge checks the current controllable Sora, normal form and gauge, scene, host, character generation, learned family, active commands, map restriction, original tables and writable save. MP and its countdown can advance without retargeting the ticket. A changed rule, rank, owner or scene invalidates it. The compare-and-exchange refuses concurrent preference edits. A failed confirmation consumes the ticket and is never retried automatically.

The isolated test covers all 4,096 rank combinations in both world variants, all low six-bit rule patterns with both settings for each family, timer bounds, menu and role restrictions, post-capture changes, a protected save page and stale acknowledgments.

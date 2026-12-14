# Group level forecasts in Kingdom Hearts II Final Mix

The [summary](summary.json) lists 13 independent save records, two alternate names and the original English and German message labels. All addresses below are RVAs in the x64 Steam executable with image base `0x140000000`. The [IDA comparison](ida-spans.json) records the address, byte length, SHA-256 and purpose of 27 regions read from a separate gameplay database. Every span matched the original executable.

## Calculating the next level

The shared EXP counter at `9ACF90` is capped at 9,999,999. The loop at `3ECF30` visits save indices 1 through 13. At `3ED011` it compares shared EXP with the threshold of the **current** row. It increments the level byte at save offset 15 before evaluating rewards from the **new** row at `3ED073`. One award can cross multiple thresholds. `3A14B0` computes the remaining EXP until the next level and returns zero for level 99. A level 99 preview has no next reward.

The original `00battle.bin/lvup` has 14 offset entries including a sentinel. For save index `i`, the character block begins at four times the little-endian 32-bit word at `8 + 4*i`. It starts with the row count 99. Level `L` starts at `block + 4 + 16*(L-1)`. The first four bytes give cumulative EXP required to leave that level. Zero EXP starts level 1. The final row repeats the threshold for entering level 99.

| Save indices | EXP to reach level 99 |
| --- | ---: |
| 1 | 2,875,578 |
| 2 | 2,868,214 |
| 3 | 2,843,153 |
| 4–13 | 2,818,098 |

The bytes at offsets 4, 5, 6 and 7 hold absolute Strength, Magic, Defense and maximum AP. Use the difference between adjacent rows. `3ED7D0` compares these fields and selects the corresponding messages 35550–35553 for positive changes. The three ability columns at 8, 10 and 12 are populated only in Sora's block. Each of the 1,274 transitions increases at least one base stat.

**Critical Mode / Veteran** uses difficulty 3 at `9ABD48`. For character IDs 1 and 14 only, `3EDA00` and `3ED88A–3ED8C5` apply integer division to each absolute AP value before subtraction. Calculate `floor(3*newAP/2) - floor(3*oldAP/2)`. On the original 33 AP increases, Sora receives 3 AP instead of 2. At level 99 his table contributes 99 AP on Critical and 66 otherwise. For example, reaching level 3 requires 100 total EXP. Strength increases by 2 and maximum AP by 2 or 3. No other character receives an AP multiplier.

## What the forecast can show

`3C1D90` rebuilds status from the current level row. Saved boosts at character offsets 9, 10, 11 and 8 are added to STR, MAG, DEF and adjusted AP respectively. The resulting 16-bit values are placed in status fields 400, 402, 404 and 406 and copied into the effective fields 392, 394, 396 and 398. `3C1190` subsequently adds equipment bonuses to the effective fields. The four boost functions cap each saved boost at 100. Do not clamp a level-table stat to that value. Mickey's level 99 table already gives 104 Defense. These changes forecast the base stat contribution from leveling. They do not predict exact combat damage, menu display limits, equipment changes, bonus rewards or experience from a particular enemy.

`4109B0` and `410AF0` call `3ED110` before regular battle awards. That predicate considers map flag 0x400, the active leader and status offset 476 bit 0x100000 (No Experience / Keine Erfahrung). The shared award loop itself does not repeat those tests. A forecast describes what the next threshold would grant even when normal EXP gain is blocked.

## Character identities and notification limits

- `3A14E0` and `3E60C0` map ID 14 (Roxas) to save block 1 and ID 15 (Ping) to block 6. The character records start at `9ABDA0` with stride 276. For character ID 1 the award loop resolves member index 0. For ID 6 in world 8 only it resolves member index 3. The current member object's ID comes from the word array at `2A25300`. The character ID is the word at offset 76 in the corresponding object entry.
- Original `03system.bin/memt` rows 25 and 26 associate world 8 with object 100 (Ping) or 99 (Mulan). The main member column can also contain object 929, character 6000. This lies outside the 15 recognized identities. Do not present an unknown leader as Sora. Rescue models 91 and 792 point to Mickey, ID 4.
- The save update precedes both the presentation check and actor refresh. `3ED94A` checks the current world's four party entries at `9ACDE4 + 4*world`. Each low-five-bit member index is resolved to a character, with 18 reserved for an empty slot. `3ED0B1` refreshes an actor only if found. A table forecast for a reserve or future companion does not imply that the companion is present, unlocked or will display a notification now.
- `3E6090` reads the word array at `5C8F60`. Masking each message ID with 0x7fff resolves `msg/us/sys.bar` and `msg/gr/sys.bar`. In English IDs 8 and 10 both show “Jack”. In German the labels are “Sparrow” and “Jack”. Expanded English labels such as Jack Sparrow and Jack Skellington are useful editorial distinctions. The original German labels for IDs 4 and 9 are “Micky” and “Das Biest”.

## Reproduce

Use PowerShell 7.4 or newer with the original Steam files and OpenKh assemblies. By default the script looks for the assemblies in the game's `Modding/openkh` directory. Pass `-OpenKh` to choose another folder.

```powershell
pwsh -File .\verify-level-stats.ps1 -Game $Game
```

The check reads the PE and original PKG entries, compares the referenced IDA span hashes, verifies the character names and model aliases, and checks all 1,287 raw level rows against the OpenKh decoder. It compares the computed result with `summary.json`. To produce a separate candidate for review, pass `-Candidate` with a new filename. The `gains` array counts the levels with a positive increase for each stat. All findings are static. No running game or live channel was used.

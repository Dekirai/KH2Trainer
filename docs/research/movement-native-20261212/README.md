# Movement ranks and standard jump selection

The supported Steam executable has SHA-256 `9002b2de6a1f91a790bd0673de125d1cf833f7942bfec827cdcf6ba64d5849ed`. The bridge reads the current actor, status and loaded table during the existing post-update sample. It has no new hook or command and calls no game routines. These results come from static IDA analysis, original files and synthetic tests. No game session or Twitch redemption was used.

## Reproduction

Run from the trainer source directory with Python 3 and PowerShell 7. The PowerShell data reader uses the OpenKh assemblies in the game's `Modding/openkh` directory. The native tests also require the x64 MSVC toolchain and a Windows SDK.

```powershell
pwsh -NoProfile -File docs/research/movement-data-20261212/verify.ps1 -Game $Game
python -B docs/research/movement-native-20261212/verify.py "$Game"
.\tests\KH2Trainer.Bridge.Tests\run-tests.ps1 -Suite MovementRankTests,PlayerBridgeTests,TrainerPerformanceTests
```

The Python verifier compares the 19 IDA ranges in `observed-spans.json` with the original executable through the PE section table, then checks ten direct calls. It checks all 20 ranked items and the reserved flag against 171 original ability rows. It verifies the 364-byte table from the companion data check and regenerates the movement guard and test fixture in memory. Add `--candidate <new-directory>` to save those two generated files separately.

Fourteen ranges are checked in the bridge. Eleven cover the selector, rank lookup, status initialization and rank-bit table. Three more cover ability flag assignment at `401730` and the existing packed pointer decoder at `4AD270` and `4AD3F0`. These last three are cross-checked with the ability-planner and player-health evidence. The other eight IDA spans provide context around setup and other movement consumers. Runtime hashes check for data drift on this build. They do not prove that the player is able to move.

## Traced branches

All addresses below are RVAs, with image base `0x140000000`. Structure offsets are decimal.

* `3C1D90` and `4016B0` build the effects block at status +464 and assign its owner at +504. `4014A0` scans each five-position group from highest to lowest. The array at `5C9F00` holds the bit numbers. The fifth entry of each group is zero and no original ability maps to bit zero. For each group the bridge requires status +496 through +500 to equal the highest set rank from 1 to 4, or zero when absent. Several enabled ranks in the same group are valid.
* `3D7470` follows actor +1472 to status and adds 464. `401680` normally reads byte +32 through +36 of that block. `3ABCD0` changes the answer to 5 in world 18 room 23 or with bit `0x2000` set at `2A11400`. The underlying bytes keep their ordinary values.
* `3B59B0` initializes motion 3 and reads the float at actor +304. If actor +1736 has bit `0x4`, it decodes the packed pointer at actor +12 and reads the DWORD at that object's +12. A set `0x800` keeps the base value. Otherwise a positive effective High Jump rank selects the first float in that rank's row and motion 201. `3B5A40` agrees on height. The call at `422676` uses the selector and the caller passes the resulting motion on.
* `3E92D0` reads the table pointer at `2AE5778`. A positive rank uses index rank minus one, with entry zero as fallback when an index is out of range or its offset is absent. The verified table has five nonzero relative byte offsets 24, 92, 160, 228 and 296. Heights are 235, 310, 385, 585 and 585. The bridge withholds a prediction for changed or incomplete tables. It accepts finite base heights from 0 to 1000, matching the existing trainer control.

The prediction is for this standard selector. Scripted actions, other movement routines and an already-running jump can behave differently. Equal heights do not imply equal motion IDs. A rank of 5 from the special case grants no extra permanent rank.

## Read-only snapshot contract

Slots 597–599 are published together after two consistent captures. The same snapshot must agree on role, character, form, world and room. Slot 347 is checked when available. The read-only display can remain available in a menu while the control to change base height is unavailable. The active-form save byte is checked for Sora. Roxas uses his own actor, object and status identity.

| Slot or bits | Meaning |
| --- | --- |
| 597 bits 0–14 | Five 3-bit stored ranks in order High Jump, Quick Run, Aerial Dodge, Glide, Dodge Roll |
| 597 bits 15, 16 | Special room and special flag respectively. Either changes all effective ranks to 5 |
| 597 bits 17–20, 21 | Actor form and Roxas flag. Sora uses 0–6, Roxas uses 0 or 10 |
| 597 bits 22, 23 | Motion 201 and table height respectively. Both clear means motion 3 with actor height |
| 597 bits 24, 25 | Actor gate enabled, parameter gate blocking. A skipped parameter read leaves bit 25 clear |
| 598 | Base height as a promoted float |
| 599 | Selected height as a promoted float |

The synthetic tests cover all 3,125 ordinary rank combinations, every four-bit subset within each group, both override conditions, both jump gates, role and form changes, immutable simulated player pages, altered code or data, and changes between captures.

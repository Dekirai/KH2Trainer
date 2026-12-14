# First Final Form roll

The ordinary Drive selector reaches the first Final Form roll only after its earlier Anti, party, battle and gauge checks. IDA shows an ownership test for item 29 and a test for story bit `0x4842`. The latter reads bit 2 of the save word at RVA `0x9AB788`. The complete story event sequence was not required for this feature.

On Steam build 1.0.0.2, the original `03system.bin/item` row for item 29 is at zero-based index 156 of 535. It has type 21 and uses ownership bit 4. Its item name is **Final Form** in the English release and **Über-Form** in German. The ownership test and grant resolve the same bit. The selector resets the fifth form record's shared counter at RVA `0x9ACC88` when Final Form is first awarded. That field subsequently serves as its form experience. The trainer reads the loaded item row and checks its ownership again when applying an advance.

The preference loader finds the `sstm` member and follows its internal array offset, 8 bytes in the original. The three float32 values stored at array offsets 152, 156 and 160 are 3, 3 and 75. At RVA `0x421EC8` onward, the game reads the previous counter, raises the growth factor to that counter, multiplies by the base and limits the result to the cap. The unsigned RNG draw is scaled by 2⁻³² and by 100. The game increments the counter before comparing the draw and selects Final Form on a draw strictly below the threshold.

| Saved counter | Threshold for an eligible roll | Gain from one trainer step |
| ---: | ---: | ---: |
| 0 | 3% | 6 percentage points |
| 1 | 9% | 18 percentage points |
| 2 | 27% | 48 percentage points |
| 3 or higher | 75% | 0 |

The saved counter can reflect manual or reward advances. The readouts require the story condition and an unowned Final Form. The one-time reward also requires living, controllable base Sora and a positive gain. An owned form's experience, another save whose story flag is unset and a counter already at the cap do not accept this edit.

Run `verify-final-unlock.ps1 -Game <Steam game directory>` alongside `final-unlock-spans.json` in PowerShell 7. It checks ten IDA spans totalling 980 bytes, the original executable hash, both original RNG constants, the calculation of the story and form-record addresses, and the item and parameter data decoded directly from the retail packages. The MSVC native fixture exercised the conditional read and write paths with 91 successful assertions.

With unchanged gameplay context, the trainer publishes an ordinary snapshot at most once per 100 ms. A synthetic benchmark of the production Final Form read with the original 535-row layout measured a median of 54 µs per call while unowned (95th percentile 61 µs) and 31 µs once owned. Each condition used 101 batches of 100 calls. These figures measure the new read function in isolation. Live gameplay frame time and live Twitch redemptions were not measured.

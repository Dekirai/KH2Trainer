# KH2 Final Mix — what the AP menu counts

Retail Steam build SHA-256 `9002b2de6a1f91a790bd0673de125d1cf833f7942bfec827cdcf6ba64d5849ed`.
These are static IDA observations from a separate analysis database and checks against the original PE and package tables. No game or Twitch session was used.

Run with PowerShell 7 and OpenKh assemblies in the game's `Modding/openkh` directory or add `-OpenKh <directory>`.

```powershell
pwsh -NoProfile -File docs/research/ap-costs-20261212/verify-ap-costs.ps1 -Game $Game
```

The check maps 42 SHA-256 ranges (4,870 bytes) from `ida-spans.json` into the original PE, reads the original HED/PKG assets, compares little-endian fields with OpenKh and requires the results in `summary.json`. To inspect the observations, add image base `0x140000000` to each hexadecimal RVA in IDA and examine the listed range of bytes and callers. Matching hashes verify the bytes, while the interpretations below come from tracing the instructions. Structure offsets below are decimal.

## Menu decisions

* `362397` calls `360920`, then branches to `3623B0`. The current list at the pointer in `BF00F0` holds maximum AP at +2, used AP at +4, count at +7, and eight-byte rows beginning at +12. Row fields include ID, active byte, saved slot, category and cost. The word at status +398 supplies maximum AP.
* `360A2A..360BB5` visits **all 80** words at character +84. Ignore masked ID zero, read bit 15 as active, retain each slot, resolve the masked ID through `3E39A0`. Item byte +7 is AP cost. Summation at `360C02` and `35EDC0` includes each enabled row, including duplicates after gaps. `351560` is the same arithmetic on the saved list. Direct inlined consumers are `3544D3..35454B` and `359200`.
* `362B1F` skips the AP widget on form pages. Otherwise `362BA1` and `363575` pass used, then maximum to the two-number text formatter. Only the bar ratio is clipped at 1. `364720` accepts an already active row or tests cost against max(0, maximum − used). `36409F` repeats that test for display. In mode 16 the normal row path in `361620` also requires a nonzero-cost row outside the form page. The input handler passes that callback at `35FAF7`. After a toggle it resums and redraws at `35FBBB`. `36183C` uses the row's saved index to change bit 15.
* A selected Drive page only includes inherited active entries whose item +6 is zero. `360CB0` appends the form's own 24 slots at form record +8 with zero AP cost. `361200` also appends free equipment grants, including a second equipment row for forms 1, 4 and 5. Runtime effect selection at `4014A0` filters by whether status +596 resolves a form. Neither that filter nor the selected form page reduces the saved base budget. The six shared flag groups in the summary show why an effect bit is insufficient for identifying an individual copy.

## Maximum AP

* `351500 → 3C03F0 → 3C1D90` constructs and rebuilds the menu status. `3A14E0`, `3E60C0` and `3ED2E0` map Roxas (14) to Sora (1) for the 276-byte save record and the 16-byte level row. Read save byte +15 as level. Base at status +406 is save byte +8 plus level byte +7. `3EDA00` applies floor(3 × level AP / 2) only for identities 1 or 14 on difficulty 3. The level term reaches 66, or 99 in Critical Mode. The AP Boost limit of 100 at `3C0950` applies to the saved component.
* Effective AP at +398 starts at the same base. `3C1F34..3C201B` visits two main equipment slots, an optional form slot, armor at save +20 counted by byte +16, and accessories at +36 counted by byte +17. `3C1190` adds unsigned stat byte +7 into the effective 16-bit field. Stat word +2 grants a separate ability. The swap check at `359200` tests whether maximum + new bonus − old bonus − full used AP is negative.
* `3E39E0 → 41E930` sets the stat table after 8 + 535 × 24 item bytes. `3E3EF0` chooses the stat key at item +6 for types 2–13 and +4 for 14–15. `41E8E0 / 41E8F0` search the second table's sorted 16-byte records by ID. Every original weapon and armor contributes zero AP. Of 33 accessories, 30 add AP and ID 599 gives +30. There is no 255 clamp in the traced code. The verifier's 319 AP example is synthetic arithmetic using four +30 entries. It makes no claim that four copies are normally obtainable.
* 171 type-19 rows cost 0 through 5 AP. Zero-cost rows, equipment grants and form grants should never be offered as paid upgrades. ID 162 twice plus 94, with 398 off and free 259 on, gives 4 used AP and a 2 AP inherited subtotal. The original maximum-AP notification is system message 35553.

The planner's positive selection list and refusal on unsupported data are trainer safeguards. Absolute addresses, raw game bytes and an IDA database are unnecessary to run this verifier.

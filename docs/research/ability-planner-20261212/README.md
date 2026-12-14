# Ability slots, AP and support activation

This analysis uses the Steam 1.0.0.2 x64 executable with SHA-256 `9002b2de6a1f91a790bd0673de125d1cf833f7942bfec827cdcf6ba64d5849ed`. The IDA database was a separate copy. The addresses below are RVAs, with image base 0x140000000. Field offsets are decimal. The observations come from static control flow and the original game data. They are separate from synthetic tests and do not establish live behavior.

## Reproduce the inputs

From the source root, with Python 3, PowerShell 7, the original installed files and OpenKh assemblies as described in the level routes verifier, run

```powershell
python -B docs/research/ability-planner-20261212/verify.py "$Game"
pwsh -NoProfile -File docs/research/ap-costs-20261212/verify-ap-costs.ps1 -Game "$Game"
```

The Python verifier reads 15 executable spans from the original PE. It delegates asset extraction and localized text decoding to the existing level-route verifier. It requires the complete 15,272-byte item table including equipment stat rows, its SHA-256 and the original version and count. The first 535 rows have 24 bytes each. Type 19 identifies 171 ability rows. Every name must resolve in both languages. The verifier regenerates the embedded catalog, the native table, synthetic test inputs and span hashes. The default compares them with the current tree. Pass `--candidate <new-directory>` to generate an independent comparison tree instead.

The separate [AP menu evidence](../ap-costs-20261212/README.md) traces the actual UI rows and the decision about affordability. The [accessory evidence](../accessory-20261212/README.md) covers the single-swap calculation.

## How KH2 counts copies

* 0x351560 uses 0x2FC710 to find the menu status, decodes its character link at +592 and scans all 80 words at character +84. An enabled bit in bit 15 charges the cost of the low 15-bit item ID. 0x3E39A0 locates the item and byte +7 is its AP cost. Empty slots do not terminate the scan. Duplicate IDs are charged separately. The counts for costs 0 through 5 are 41, 11, 52, 43, 11 and 13.
* 0x3C1D90 rebuilds the base from the character level, difficulty and permanent AP boost. 0x3C1190 adds equipment bonuses. Status +406 holds base AP and +398 includes equipment. Both values are 16-bit. The planner requires agreement with the observed original tables and computes the spend independently.
* 0x4014A0 filters regular enabled entries by item byte +6 when the form link at status +596 is present. Only class zero carries over. This leaves base AP occupied. Equipment and form grants are separate. 0x401730 dispatches regular effects and sets an ability bit derived from item +4. Different item IDs can share that bit. The trainer checks the actual slot and ID before and after the command as well as the bit.
* 0x3ED7D0 reads the level reward at row +8 plus twice the path number. For a nonzero ID it calls 0x3C3F00 with the enable flag clear and proceeds to prepare the level message. For an ordinary ability the eligibility path at 0x3C4D50 does not reserve a slot. The insertion loop at 0x3A1330 fills the first empty slot or returns 80 without inserting. The caller does not check this return. The planner warns about the first future level award that would lack space if nothing else changed. The warning is a prediction, and a visible message about a missing award has not been reproduced live.

## Data and command contract

Slot 579 stores maximum AP in bits 0–15, base in 16–31, used in 32–40, form code in 41–43, the Roxas flag in 44 and permanent boost in 45–51. Code 7 denotes Roxas form 10. Slots 580 through 595 each hold five 9-bit fields. Codes 1 through 171 identify rows by sorted item ID. Code zero is empty. The ninth bit denotes enabled. A malformed entry or a mismatched AP total invalidates the readout. The decoder requires a recent publication from a supported character.

The 19 support IDs chosen from the effect dispatcher are 390, 391, 392, 396, 397, 398, 399, 400, 405, 406, 407, 408, 409, 410, 411, 412, 413, 414, 542. This list is a trainer design choice. All have a positive cost and carry over. The action considers only learned, inactive, affordable copies. There is no attempt to infer that a particular effect stacks just because multiple copies can be enabled.

Slot 596 authorizes a single selection for a controllable base Sora. Command 1596 takes the ticket, exact zero-based index and item ID. The native side compares the scene and actor generation, status links, equipment, every learned word, active mode, AP, original code and game tables. The command consumes the matching ticket and changes only the chosen word's enabled bit directly. The subsequent ordinary 0x3C2100 refresh calls 0x3C2120 and 0x3C1D90. It can synchronize HP, MP, Drive and recharge values and round timer values down to integer seconds. Disable All does not reverse the change. A missing confirmation must not cause another attempt.

The Twitch draw binds one eligible copy on receipt, requires explicit opt-in and rechecks the reward and snapshot before execution. It does not roll again. The AP and accessory readouts issue no game commands. Automated tests use simulated memory, a substitute refresh callback, offscreen WPF and simulated redemptions.

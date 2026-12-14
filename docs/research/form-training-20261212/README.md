# Drive and summon training tables

Run the following command from this directory. Use Python 3.10 or later, PowerShell 7.4 or later and the OpenKh assemblies in the game's `Modding/openkh` directory.

```powershell
python -B verify-training.py "E:\SteamLibrary\steamapps\common\KINGDOM HEARTS -HD 1.5+2.5 ReMIX-"
```

`--openkh` accepts a different assembly directory. `--pwsh` selects a PowerShell executable. The default PE helper is `../enemy-material-sources-20261208/native/original_pe.py`. Use `--native` to point to its containing directory if running separately.

The default command opens the Steam executable and archives for reading and compares the result with `training.json`. It never starts KH2. A mismatch fails the command. To export the checked values to a separate file for comparison, pass `--candidate fresh.json`. This mode requires a new path and skips comparing the new file with the reference.

## Evidence

- The shared PE reader validates the original executable hash. At RVA `0x5C5D08` the six little-endian words used here contain a leading zero and the five trainable Drive item IDs. At `0x5C9030` five consecutive groups of five words give one zero and four growth IDs in rank order.
- The archive reader resolves the four logical asset paths through the MD5 name keys in `Image/dt/kh2*.hed`, then reads the matching PKG entries with OpenKh and uses their original data. It requires the expected SHA-256 for each complete asset. All listed BAR members are type 2.
- `00battle.bin/fmlv` has an eight-byte header and 45 eight-byte rows. The first byte contains the group in its high nibble and the level or tier in its low nibble. Groups 0 through 5 each have seven rows. Group 0 covers summons. For groups 1 through 5 the second byte indexes the corresponding growth group, the word at +2 is the grant ID and the signed integer at +4 is the level cost. A zero grant means no explicit grant on that row. The three rows in group 6 describe Anti probabilities and point thresholds. The verifier reconstructs the full member from the decoded fields and checks its SHA-256.
- `00battle.bin/sumn` gives the four summon item IDs at `8 + 64 * row + 2`. `03system.bin/item` contains 535 primary rows of 24 bytes after its header. The item ID is at +0, kind at +2, flags at +3, title at +8 and slot at +18. Row numbers are zero-based. Slot zero is valid.
- `03system.bin/cmd` uses a 48-byte stride following its header. The verifier looks up the command IDs in the first word of each record. IDs 686, 700, 703 and 706 occur at rows 650, 655, 658 and 661.
- The title word at +8 in each selected item or command row is masked with `0x7fff` to resolve its message in the `sys` members of `msg/us/sys.bar` and `msg/gr/sys.bar`. The output preserves each language's spelling and spacing.

The reference covers 15 grants across 12 distinct abilities, 20 growth IDs, five Drive and four summon unlock items, and four commands. This check covers original tables and localized titles only. Gameplay behavior and save changes require separate tests.

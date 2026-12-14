# The story gate for the first natural Final Form

In the original Steam game, the first natural Final Form roll becomes eligible during the story sequence after Sora's duel with Roxas in The World That Never Was. The precise trigger is the subsequent EH03 story event 105. Beating the level-99 rematch is a separate journal objective.

## How the story sequence sets the flag

1. EH03 event program 1 starts event 102, sets progress flag `0x4806` and jumps to EH local set 65. The retail local-set table maps 65 to room EH21. Progress record 6 schedules EH21 event program 1 for the later ordinary return.
2. EH21 battle program 65 loads mission `EH21_MS101` (ID 239) and spawn `b_40`. Its corresponding event rule, program 65, schedules an ordinary return to EH21 for its type-16 area setting. The loaded story battle and rematch each contain object 2385, `B_EX390`, alongside the standard player/partner placeholders.
3. EH21 event program 1 sets `0x4807` during event 103a. That progress record schedules EH03 event 2. The ensuing local-set jumps go through TT14 program 214 (event 051), TT08 program 216 (event 053), and EH21 program 121 (event 103b), which returns to EH03.
4. EH03 event program 2 selects event 105 and sets `0x4809`. The native setter `39AFC0` takes world 18 and index 9 from that flag, finds the 16-bit offset `0x14C` in the EH progress table, and executes the record. Its opcode 12 has the single argument `0x4842`. This opcode sets the argument flag recursively if absent. In the native form decision `421D60`, a test of exactly `0x4842` gates the first Final Form branch. The engine still checks party, combat, Drive cost, previous unlock state and the random rolls.

## Identification of the opponent

The mission instruction in English names a man in black. The journal and rematch link identify him by name. Like the story battle, EH21 battle program 99 loads mission 239 and object 2385. Its separate spawn `b_80` contains the same four object IDs. Its matching event program 99 sets `0x484E`. Jiminy's quest with clear condition `0x484E` has title `0x4F43`, “Fight Roxas again” in English and “Roxas erneut herausfordern” in German. The shared mission and actor, plus the rematch-specific identification, connect Roxas to the story fight without relying on the model filename.

[Retail evidence and resource digests](final-story.json) · [Native code fingerprints](final-story-native.json) · [Reproducible original-data verifier](verify-final-story.ps1). The verifier reads 13 original retail members and checks six IDA byte ranges against the Steam executable. This evidence establishes the scripted route. It does not record a live playthrough.

